#ifndef _INERTIA_COMPONENTS_STORAGE_EEPROM_JOURNAL_h
#define _INERTIA_COMPONENTS_STORAGE_EEPROM_JOURNAL_h

#include "../../Core/Checksum/Fletcher.h"
#include <stdint.h>
#include <string.h>

namespace Inertia
{
	namespace Components
	{
		namespace Storage
		{
			namespace EepromJournal
			{
				enum class LoadStatusEnum : uint8_t
				{
					Loaded,
					NoValidSnapshot,
					Empty,
					EnumCount
				};

				enum class SaveStatusEnum : uint8_t
				{
					Idle,
					Pending,
					Completed,
					Failed
				};

				/// <summary>Stores the latest valid snapshot across rotating byte-addressable storage slots.</summary>
				/// <typeparam name="Entry">Trivially copyable snapshot type stored in each slot.</typeparam>
				/// <typeparam name="ByteStore">Policy providing CapacityBytes, ReadByte(address), WriteByte(address, value), and IsWriteAvailable().</typeparam>
				/// <typeparam name="BaseAddress">First byte address reserved for the journal.</typeparam>
				/// <typeparam name="SlotCount">Number of slots reserved for rotating snapshots.</typeparam>
				/// <typeparam name="Key">Checksum seed used to distinguish this journal's records.</typeparam>
				/// <remarks>Each slot stores a sequence, entry, Fletcher32 checksum, and commit marker. Save invalidates
				/// the target slot first and writes the commit marker last. Load scans the slots and returns the newest
				/// valid sequence.</remarks>
				template<typename Entry, typename ByteStore, uint32_t BaseAddress, uint16_t SlotCount,
					uint32_t Key = sizeof(Entry)>
				class Journal
				{
				private:
					static constexpr uint32_t SequenceSize = sizeof(uint32_t);
					static constexpr uint32_t ChecksumSize = sizeof(uint32_t);
					static constexpr uint32_t CommitSize = sizeof(uint8_t);
					static constexpr uint32_t SlotSize = SequenceSize + sizeof(Entry) + ChecksumSize + CommitSize;
					static constexpr uint8_t CommitMarker = 0xA5;
					static constexpr uint8_t BitsPerByte = 8;

					static_assert(__is_trivially_copyable(Entry), "Journal entries must be trivially copyable.");
					static_assert(SlotCount >= 2, "Journal requires at least two slots.");
					static_assert(SlotSize <= UINT16_MAX, "Journal slot size must fit the address calculations.");
					static_assert(BaseAddress + SlotSize * SlotCount <= ByteStore::CapacityBytes,
						"Journal exceeds the byte store capacity.");

					static uint32_t Address(const uint16_t slot, const uint16_t offset = 0)
					{
						return BaseAddress + uint32_t(slot) * SlotSize + offset;
					}

					static uint32_t ReadSequence(const uint16_t slot)
					{
						uint32_t sequence = 0;
						for (uint8_t index = 0; index < SequenceSize; ++index)
						{
							sequence |= uint32_t(ByteStore::ReadByte(Address(slot, index))) << (index * BitsPerByte);
						}
						return sequence;
					}

					static uint32_t ComputeChecksum(const uint32_t sequence, const Entry& entry)
					{
						Core::Checksum::Fletcher32 checksum;
						checksum.BeginSeed(Key);
						checksum.AddUint32(sequence);
						checksum.AddBytes(reinterpret_cast<const uint8_t*>(&entry), sizeof(Entry));
						return checksum.Get();
					}

					static uint32_t ReadChecksum(const uint16_t slot)
					{
						const uint16_t offset = static_cast<uint16_t>(SequenceSize + sizeof(Entry));
						uint32_t checksum = 0;
						for (uint8_t index = 0; index < ChecksumSize; ++index)
						{
							checksum |= uint32_t(ByteStore::ReadByte(Address(slot, offset + index)))
								<< (index * BitsPerByte);
						}
						return checksum;
					}

					static bool IsNewer(const uint32_t candidate, const uint32_t current)
					{
						return candidate != current && uint32_t(candidate - current) < 0x80000000UL;
					}

					static bool ReadSlot(const uint16_t slot, Entry& entry, uint32_t& sequence)
					{
						if (ByteStore::ReadByte(Address(slot, SlotSize - 1)) != CommitMarker) { return false; }
						sequence = ReadSequence(slot);
						for (size_t index = 0; index < sizeof(Entry); ++index)
						{
							reinterpret_cast<uint8_t*>(&entry)[index]
								= ByteStore::ReadByte(Address(slot, SequenceSize + index));
						}
						return ReadChecksum(slot) == ComputeChecksum(sequence, entry);
					}

					static bool IsErased()
					{
						for (uint32_t offset = 0; offset < SlotSize * SlotCount; ++offset)
							if (ByteStore::ReadByte(BaseAddress + offset) != UINT8_MAX) { return false; }
						return true;
					}

					bool FindLatest(uint16_t& slot, Entry& entry, uint32_t& sequence) const
					{
						bool found = false;
						Entry candidate{};
						uint32_t candidateSequence = 0;
						for (uint16_t index = 0; index < SlotCount; ++index)
						{
							if (ReadSlot(index, candidate, candidateSequence)
								&& (!found || IsNewer(candidateSequence, sequence)))
							{
								found = true;
								slot = index;
								sequence = candidateSequence;
								entry = candidate;
							}
						}
						return found;
					}

				public:
					using EntryType = Entry;
					using LoadStatus = LoadStatusEnum;
					using SaveStatus = SaveStatusEnum;

					class SaveOperation
					{
						friend class Journal;

					private:
						Entry Value{};
						SaveStatus CurrentStatus = SaveStatus::Idle;
						uint32_t Sequence = 0;
						uint16_t TargetSlot = 0;
						uint32_t WriteIndex = 0;
						bool BytePending = false;
						bool SessionActive = false;

						void Finish(const SaveStatus status)
						{
							if (SessionActive)
							{
								if (BytePending || ByteStore::IsAsyncWriteBusy()) { return; }
								BytePending = false;
								ByteStore::EndAsyncWrite();
								SessionActive = false;
							}
							CurrentStatus = status;
						}

						typename ByteStore::AsyncByteWriteResult TryWriteByte(const uint32_t address, const uint8_t value)
						{
							return ByteStore::TryStartAsyncWriteByte(address, value);
						}

					public:
						SaveStatus Status() const { return CurrentStatus; }

						SaveStatus Step()
						{
							if (CurrentStatus != SaveStatus::Pending) { return CurrentStatus; }
							if (BytePending)
							{
								if (ByteStore::IsAsyncWriteBusy()) { return CurrentStatus; }
								BytePending = false;
							}

							const uint32_t payloadSize = SlotSize - CommitSize;
							if (WriteIndex == payloadSize + 2)
							{
								Entry verification{};
								uint32_t verifiedSequence = 0;
								if (!ReadSlot(TargetSlot, verification, verifiedSequence)
									|| verifiedSequence != Sequence
									|| memcmp(&verification, &Value, sizeof(Entry)) != 0)
								{
									Finish(SaveStatus::Failed);
									return CurrentStatus;
								}
								Finish(SaveStatus::Completed);
								return CurrentStatus;
							}

							uint32_t address = 0;
							uint8_t value = 0;
							if (WriteIndex == 0)
							{
								address = Journal::Address(TargetSlot, SlotSize - CommitSize);
								value = 0;
							}
							else if (WriteIndex <= payloadSize)
							{
								const uint16_t offset = static_cast<uint16_t>(WriteIndex - 1);
								address = Journal::Address(TargetSlot, offset);
								if (offset < SequenceSize)
								{
									value = static_cast<uint8_t>(Sequence >> (offset * BitsPerByte));
								}
								else if (offset < SequenceSize + sizeof(Entry))
								{
									value = reinterpret_cast<const uint8_t*>(&Value)[offset - SequenceSize];
								}
								else
								{
									const uint32_t checksum = Journal::ComputeChecksum(Sequence, Value);
									const uint16_t checksumOffset = static_cast<uint16_t>(offset - SequenceSize - sizeof(Entry));
									value = static_cast<uint8_t>(checksum >> (checksumOffset * BitsPerByte));
								}
							}
							else
							{
								address = Journal::Address(TargetSlot, SlotSize - CommitSize);
								value = CommitMarker;
							}

							const auto result = this->TryWriteByte(address, value);
							if (result == ByteStore::AsyncByteWriteResult::Busy)
							{
								return CurrentStatus;
							}
							if (result == ByteStore::AsyncByteWriteResult::Failed)
							{
								Finish(SaveStatus::Failed);
								return CurrentStatus;
							}
							BytePending = result == ByteStore::AsyncByteWriteResult::Started;
							++WriteIndex;
							return CurrentStatus;
						}
					};

					struct LoadResult
					{
						LoadStatus Status;
						Entry Value{};
						uint32_t Sequence = 0;

						bool HasSnapshot() const { return Status == LoadStatus::Loaded; }
					};

					static constexpr uint32_t Base = BaseAddress;
					static constexpr uint16_t Capacity = SlotCount;
					static constexpr uint16_t EntrySize = sizeof(Entry);
					static constexpr uint16_t SlotSizeBytes = SlotSize;
					static constexpr uint32_t UsedSize = SlotSize * SlotCount;

					LoadResult Load() const
					{
						LoadResult result{};
						uint16_t slot = 0;
						if (FindLatest(slot, result.Value, result.Sequence))
						{
							result.Status = LoadStatus::Loaded;
						}
						else
						{
							result.Status = IsErased() ? LoadStatus::Empty : LoadStatus::NoValidSnapshot;
						}
						return result;
					}

					bool Save(const Entry& entry)
					{
						if (!ByteStore::IsWriteAvailable()) { return false; }

						uint16_t latestSlot = 0;
						Entry latest{};
						uint32_t latestSequence = 0;
						const bool hasLatest = FindLatest(latestSlot, latest, latestSequence);
						if (!hasLatest && !IsErased()) { return false; }
						const uint16_t targetSlot = hasLatest ? static_cast<uint16_t>((latestSlot + 1) % SlotCount) : 0;
						const uint32_t nextSequence = hasLatest ? latestSequence + 1 : 1;
						const uint16_t checksumOffset = static_cast<uint16_t>(SequenceSize + sizeof(Entry));

						if (!ByteStore::WriteByte(Address(targetSlot, SlotSize - 1), 0)) { return false; }
						for (uint8_t index = 0; index < SequenceSize; ++index)
						{
							if (!ByteStore::WriteByte(Address(targetSlot, index),
								static_cast<uint8_t>(nextSequence >> (index * BitsPerByte)))) {
								return false;
							}
						}
						const uint8_t* bytes = reinterpret_cast<const uint8_t*>(&entry);
						for (size_t index = 0; index < sizeof(Entry); ++index)
						{
							if (!ByteStore::WriteByte(Address(targetSlot, SequenceSize + index), bytes[index])) { return false; }
						}
						const uint32_t checksum = ComputeChecksum(nextSequence, entry);
						for (uint8_t index = 0; index < ChecksumSize; ++index)
						{
							if (!ByteStore::WriteByte(Address(targetSlot, checksumOffset + index),
								static_cast<uint8_t>(checksum >> (index * BitsPerByte)))) {
								return false;
							}
						}
						if (!ByteStore::WriteByte(Address(targetSlot, SlotSize - 1), CommitMarker)) { return false; }

						Entry verification{};
						uint32_t verifiedSequence = 0;
						return ReadSlot(targetSlot, verification, verifiedSequence)
							&& verifiedSequence == nextSequence
							&& memcmp(&verification, &entry, sizeof(Entry)) == 0;
					}

					bool BeginSave(const Entry& entry, SaveOperation& operation)
					{
						if (operation.CurrentStatus == SaveStatus::Pending || !ByteStore::TryBeginAsyncWrite())
						{
							return false;
						}

						uint16_t latestSlot = 0;
						Entry latest{};
						uint32_t latestSequence = 0;
						const bool hasLatest = FindLatest(latestSlot, latest, latestSequence);
						if (!hasLatest && !IsErased())
						{
							ByteStore::EndAsyncWrite();
							return false;
						}

						operation.Value = entry;
						operation.TargetSlot = hasLatest
							? static_cast<uint16_t>((latestSlot + 1) % SlotCount) : 0;
						operation.Sequence = hasLatest ? latestSequence + 1 : 1;
						operation.WriteIndex = 0;
						operation.BytePending = false;
						operation.SessionActive = true;
						operation.CurrentStatus = SaveStatus::Pending;
						return true;
					}
				};
			}
		}
	}
}

#endif