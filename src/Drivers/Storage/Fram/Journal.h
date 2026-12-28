#ifndef _INERTIA_DRIVERS_STORAGE_FRAM_JOURNAL_h_
#define _INERTIA_DRIVERS_STORAGE_FRAM_JOURNAL_h_

#include "../../../Components/Storage/Fram/Model.h"
#include "../../../Components/Storage/EepromJournal/VersionedRecordJournal.h"
#include <string.h>

namespace Inertia
{
	namespace Drivers
	{
		namespace Storage
		{
			namespace Fram
			{
				enum class JournalLoadStatus : uint8_t { Loaded, NoValidSnapshot, Empty, StorageUnavailable };
				using JournalSaveStatus = Inertia::Components::Storage::EepromJournal::SaveStatusEnum;

				// The driver and journal must outlive any pending save operation. Separate journal
				// instances using the same physical region require external coordination.
				template<typename Entry, uint32_t CapacityBytes, uint16_t BaseAddress, uint16_t SlotCount, uint32_t Key>
				class Journal
				{
					static_assert(__is_trivially_copyable(Entry), "Journal entries must be trivially copyable.");
					static_assert(SlotCount >= 2, "FRAM journal requires at least two slots.");
					static constexpr uint32_t SlotSize = sizeof(Entry) + 9UL;
					static_assert(CapacityBytes <= 65536UL && uint32_t(BaseAddress) < CapacityBytes,
						"FRAM journal base or capacity exceeds the address range.");
					static_assert(SlotCount <= (CapacityBytes - uint32_t(BaseAddress)) / SlotSize,
						"FRAM journal exceeds the configured address range.");
					static constexpr uint8_t Marker = 0xA5;
					using Driver = Inertia::Components::Storage::Fram::IFramDriver;
					using Checksum = Inertia::Components::Core::Checksum::Fletcher32;
					Driver& Device;
					bool Busy = false;

					static uint16_t Address(uint16_t slot, uint32_t offset = 0)
					{
						return static_cast<uint16_t>(uint32_t(BaseAddress) + uint32_t(slot) * SlotSize + offset);
					}
					static uint32_t Read32(const uint8_t* bytes)
					{
						return uint32_t(bytes[0]) | (uint32_t(bytes[1]) << 8) | (uint32_t(bytes[2]) << 16) | (uint32_t(bytes[3]) << 24);
					}
					static uint32_t Calculate(uint32_t sequence, const Entry& entry)
					{
						Checksum sum{};
						sum.BeginSeed(Key);
						sum.AddUint32(sequence);
						sum.AddBytes(reinterpret_cast<const uint8_t*>(&entry), sizeof(entry));
						return sum.Get();
					}
					static bool Newer(uint32_t candidate, uint32_t current)
					{
						return candidate != current && uint32_t(candidate - current) < 0x80000000UL;
					}
					bool ReadSlot(uint16_t slot, Entry& entry, uint32_t& sequence, bool& valid) const
					{
						uint8_t marker = 0;
						valid = false;
						if (!Device.Read(Address(slot, SlotSize - 1), &marker, 1)) return false;
						if (marker != Marker) return true;
						uint8_t sequenceBytes[4]{};
						uint8_t checksumBytes[4]{};
						if (!Device.Read(Address(slot), sequenceBytes, sizeof(sequenceBytes))
							|| !Device.Read(Address(slot, 4), reinterpret_cast<uint8_t*>(&entry), sizeof(entry))
							|| !Device.Read(Address(slot, 4 + sizeof(entry)), checksumBytes, sizeof(checksumBytes))) return false;
						sequence = Read32(sequenceBytes);
						valid = Read32(checksumBytes) == Calculate(sequence, entry);
						return true;
					}

				public:
					using EntryType = Entry;
					using LoadStatus = JournalLoadStatus;
					using SaveStatus = JournalSaveStatus;
					static constexpr uint32_t Base = BaseAddress;
					static constexpr uint32_t SlotSizeBytes = SlotSize;
					static constexpr uint32_t UsedSize = SlotSize * SlotCount;

					struct LoadResult
					{
						LoadStatus Status = LoadStatus::StorageUnavailable;
						Entry Value{};
						uint32_t Sequence = 0;
						uint16_t Slot = 0;
						bool HasSnapshot() const { return Status == LoadStatus::Loaded; }
					};

					class SaveOperation
					{
						friend class Journal;
						Journal* Owner = nullptr;
						Entry Value{};
						uint32_t Sequence = 0;
						uint32_t ChecksumValue = 0;
						uint32_t Index = 0;
						uint16_t Slot = 0;
						SaveStatus CurrentStatus = SaveStatus::Idle;
						void Finish(SaveStatus status)
						{
							CurrentStatus = status;
							Owner->Busy = false;
							Owner = nullptr;
						}
					public:
						SaveOperation() = default;
						SaveOperation(const SaveOperation&) = delete;
						SaveOperation& operator=(const SaveOperation&) = delete;
						~SaveOperation() { if (Owner) Owner->Busy = false; }
						SaveStatus Status() const { return CurrentStatus; }
						SaveStatus Step()
						{
							if (CurrentStatus != SaveStatus::Pending) return CurrentStatus;
							if (Index == SlotSize + 1)
							{
								Entry verify{}; uint32_t sequence = 0; bool valid = false;
								const bool ok = Owner->ReadSlot(Slot, verify, sequence, valid) && valid
									&& sequence == Sequence && memcmp(&verify, &Value, sizeof(Value)) == 0;
								Finish(ok ? SaveStatus::Completed : SaveStatus::Failed);
								return CurrentStatus;
							}
							uint32_t offset = 0; uint8_t byte = 0;
							if (Index == 0) { offset = SlotSize - 1; }
							else if (Index == SlotSize) { offset = SlotSize - 1; byte = Marker; }
							else
							{
								offset = Index - 1;
								if (offset < 4) byte = static_cast<uint8_t>(Sequence >> (offset * 8));
								else if (offset < 4 + sizeof(Entry)) byte = reinterpret_cast<const uint8_t*>(&Value)[offset - 4];
								else byte = static_cast<uint8_t>(ChecksumValue >> ((offset - 4 - sizeof(Entry)) * 8));
							}
							if (!Owner->Device.Write(Address(Slot, offset), &byte, 1)) { Finish(SaveStatus::Failed); return CurrentStatus; }
							++Index;
							return CurrentStatus;
						}
					};

					explicit Journal(Driver& driver) : Device(driver) {}
					Journal(const Journal&) = delete;
					Journal& operator=(const Journal&) = delete;
					LoadResult Load() const
					{
						LoadResult result{};
						if (!Device.IsStarted()) return result;
						bool found = false;
						for (uint16_t slot = 0; slot < SlotCount; ++slot)
						{
							Entry entry{}; uint32_t sequence = 0; bool valid = false;
							if (!ReadSlot(slot, entry, sequence, valid)) return LoadResult{};
							if (valid && (!found || Newer(sequence, result.Sequence)))
							{
								found = true; result.Value = entry; result.Sequence = sequence; result.Slot = slot;
							}
						}
						if (found) { result.Status = LoadStatus::Loaded; return result; }
						uint8_t bytes[16];
						for (uint32_t offset = 0; offset < UsedSize; offset += sizeof(bytes))
						{
							const size_t count = UsedSize - offset < sizeof(bytes) ? static_cast<size_t>(UsedSize - offset) : sizeof(bytes);
							if (!Device.Read(static_cast<uint16_t>(uint32_t(BaseAddress) + offset), bytes, count)) return LoadResult{};
							for (size_t i = 0; i < count; ++i)
								if (bytes[i] != 0xFF) { result.Status = LoadStatus::NoValidSnapshot; return result; }
						}
						result.Status = LoadStatus::Empty;
						return result;
					}
					bool BeginSave(const Entry& entry, SaveOperation& operation)
					{
						if (Busy || operation.Status() == SaveStatus::Pending) return false;
						const LoadResult latest = Load();
						if (latest.Status != LoadStatus::Loaded && latest.Status != LoadStatus::Empty) return false;
						Busy = true; operation.Owner = this; operation.Value = entry;
						operation.Slot = latest.HasSnapshot() ? static_cast<uint16_t>((uint32_t(latest.Slot) + 1) % SlotCount) : 0;
						operation.Sequence = latest.HasSnapshot() ? latest.Sequence + 1 : 1;
						operation.ChecksumValue = Calculate(operation.Sequence, entry);
						operation.Index = 0; operation.CurrentStatus = SaveStatus::Pending;
						return true;
					}
					bool Save(const Entry& entry)
					{
						SaveOperation operation{};
						if (!BeginSave(entry, operation)) return false;
						while (operation.Status() == SaveStatus::Pending) operation.Step();
						return operation.Status() == SaveStatus::Completed;
					}
				};

				template<typename CurrentCodec, size_t Capacity, uint32_t CapacityBytes, uint16_t BaseAddress,
					uint16_t SlotCount, uint32_t Key, typename... LegacyCodecs>
				class VersionedRecordJournalStore : public Inertia::Components::Storage::EepromJournal::VersionedRecordJournal<
					Journal<Inertia::Components::Storage::VersionedRecord::Envelope<Capacity>, CapacityBytes, BaseAddress, SlotCount, Key>,
					CurrentCodec, Inertia::Components::Storage::VersionedRecord::CodecRegistry<CurrentCodec, LegacyCodecs...>, Capacity>
				{
					using Registry = Inertia::Components::Storage::VersionedRecord::CodecRegistry<CurrentCodec, LegacyCodecs...>;
					using Raw = Inertia::Drivers::Storage::Fram::Journal<Inertia::Components::Storage::VersionedRecord::Envelope<Capacity>, CapacityBytes, BaseAddress, SlotCount, Key>;
					using BaseStore = Inertia::Components::Storage::EepromJournal::VersionedRecordJournal<Raw, CurrentCodec, Registry, Capacity>;
					static_assert(Registry::MaximumRecordSize <= Capacity, "All registered records must fit the fixed FRAM envelope.");
					bool CanSave() const
					{
						const auto loaded = BaseStore::Load();
						return loaded.HasRecord() || loaded.IsEmpty();
					}
				public:
					explicit VersionedRecordJournalStore(Raw& journal) : BaseStore(journal) {}
					bool Save(const typename CurrentCodec::StorageType& record)
					{
						return CanSave() && BaseStore::Save(record);
					}
					bool BeginSave(const typename CurrentCodec::StorageType& record, typename Raw::SaveOperation& operation)
					{
						return CanSave() && BaseStore::BeginSave(record, operation);
					}
				};
			}
		}
	}
}
#endif
