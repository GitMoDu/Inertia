#ifndef _INERTIA_ODOMETRY_TEST_BACKEND_h_
#define _INERTIA_ODOMETRY_TEST_BACKEND_h_

#include <InertiaModel.h>
#include "TestStore.h"
#include <TSchedulerDeclarations.hpp>

#if defined(ARDUINO_ARCH_AVR) \
	&& (defined(__AVR_ATmega328P__) || defined(__AVR_ATmega328p__) \
		|| defined(__AVR_atmega328p__) || defined(__AVR_ATtiny85__))
#define ODOMETRY_TEST_HAS_AVR_EEPROM 1
#include <Drivers/Storage/Eeprom/VersionedRecordJournalStore.h>
#include <EmbeddedStorageBase/EmbeddedEEPROM.h>
#endif

#if defined(ARDUINO_ARCH_STM32F1) && defined(__STM32F1__) && !defined(STM32_CORE_VERSION)
#define ODOMETRY_TEST_HAS_MAPLE_FLASH 1
#include <Drivers/Storage/Flash/Stm32/Maple/InternalFlash.h>
#include <Components/Storage/FlashJournal/Journal.h>
#include <Components/Storage/FlashJournal/VersionedRecordJournal.h>
#include <Components/Storage/FlashJournal/AsyncVersionedRecordJournalTask.h>
#include <Components/Storage/VersionedRecord/Codec.h>
#endif

namespace OdometryTests
{
	template<typename StoreType>
	class StoreSaveTask : public TS::Task
	{
	private:
		using SaveStatusEnum = typename StoreType::SaveStatusEnum;
		using SaveOperation = typename StoreType::SaveOperation;

		StoreType& Storage;
		SaveOperation Operation{};
		SaveStatusEnum LastCompletedStatus = SaveStatusEnum::Idle;

	public:
		StoreSaveTask(TS::Scheduler& scheduler, StoreType& storage)
			: TS::Task(1, TASK_FOREVER, &scheduler, false)
			, Storage(storage)
		{}

		bool RequestSave(const typename StoreType::RecordType& record)
		{
			if (Operation.Status() == SaveStatusEnum::Pending || !Storage.BeginSave(record, Operation)) { return false; }
			TS::Task::enableDelayed(0);
			return true;
		}

		bool IsSaveActive() const { return Operation.Status() == SaveStatusEnum::Pending; }
		SaveStatusEnum GetLastCompletedStatus() const { return LastCompletedStatus; }

		bool Callback() final
		{
			const SaveStatusEnum status = Operation.Step();
			if (status == SaveStatusEnum::Completed || status == SaveStatusEnum::Failed)
			{
				LastCompletedStatus = status;
				TS::Task::disable();
			}
			return true;
		}
	};

	template<typename StoreType>
	class FailureInjectedStore
	{
	public:
		using RecordType = typename StoreType::RecordType;
		enum class SaveStatusEnum : uint8_t { Idle, Pending, Completed, Failed, EnumCount };
		using SaveStatus = SaveStatusEnum;

		struct SaveOperation
		{
			RecordType Record{};
			SaveStatusEnum CurrentStatus = SaveStatusEnum::Idle;
			bool FailPoll = false;
		};

	private:
		StoreType& Storage;
		bool FailBegin = false;
		bool FailAsyncPoll = false;

	public:
		explicit FailureInjectedStore(StoreType& storage)
			: Storage(storage)
		{}

		auto Load() const -> typename StoreType::LoadResult { return Storage.Load(); }
		void FailBeginSave() { FailBegin = true; }
		void FailPoll() { FailAsyncPoll = true; }

		bool BeginSave(const RecordType& record, SaveOperation& operation)
		{
			if (FailBegin || operation.CurrentStatus == SaveStatusEnum::Pending) { return false; }
			operation.Record = record;
			operation.FailPoll = FailAsyncPoll;
			operation.CurrentStatus = SaveStatusEnum::Pending;
			return true;
		}

		SaveStatusEnum Step(SaveOperation& operation)
		{
			if (operation.CurrentStatus != SaveStatusEnum::Pending) { return operation.CurrentStatus; }
			operation.CurrentStatus = operation.FailPoll
				? SaveStatusEnum::Failed
				: (Storage.Save(operation.Record) ? SaveStatusEnum::Completed : SaveStatusEnum::Failed);
			return operation.CurrentStatus;
		}
	};

	template<typename StoreType>
	class FailureInjectedSaveTask : public TS::Task
	{
	private:
		using SaveStatusEnum = typename StoreType::SaveStatus;
		using SaveOperation = typename StoreType::SaveOperation;

		StoreType& Storage;
		SaveOperation Operation{};
		SaveStatusEnum LastCompletedStatus = SaveStatusEnum::Idle;

	public:
		FailureInjectedSaveTask(TS::Scheduler& scheduler, StoreType& storage)
			: TS::Task(1, TASK_FOREVER, &scheduler, false)
			, Storage(storage)
		{}

		bool RequestSave(const typename StoreType::RecordType& record)
		{
			if (Operation.CurrentStatus == SaveStatusEnum::Pending || !Storage.BeginSave(record, Operation)) { return false; }
			TS::Task::enableDelayed(0);
			return true;
		}

		bool IsSaveActive() const { return Operation.CurrentStatus == SaveStatusEnum::Pending; }
		SaveStatusEnum GetLastCompletedStatus() const { return LastCompletedStatus; }

		bool Callback() final
		{
			const SaveStatusEnum status = Storage.Step(Operation);
			if (status == SaveStatusEnum::Completed || status == SaveStatusEnum::Failed)
			{
				LastCompletedStatus = status;
				TS::Task::disable();
			}
			return true;
		}
	};

	template<typename Codec, bool UseRam>
	struct Backend;

	template<typename Codec>
	struct Backend<Codec, true>
	{
		using Record = typename Codec::StorageType;
		using Store = TestStore<Record, Codec>;
		using SaveTask = StoreSaveTask<Store>;
		using Manager = Inertia::Components::Odometry::OdometryManagerTask<Codec, Store, SaveTask,
			Codec::UpdatePeriodMillis, Codec::UpdatePeriodMillis * 2UL>;

		Store Storage;

		bool Seed(const Record& record)
		{
			Storage.Data = record;
			if (Codec::EncodeInPlace(Storage.Data)
				!= Inertia::Components::Storage::VersionedRecord::CodecResultEnum::Success) {
				return false;
			}
			Storage.HasRecord = true;
			return true;
		}

		bool Load(Record& record) const
		{
			const auto result = Storage.Load();
			if (!result.HasRecord()) { return false; }
			record = result.Record;
			return true;
		}

		uint32_t GetWriteCount() const { return Storage.WriteCount; }
		void FailBeginSave() { Storage.FailBeginSave = true; }
		void FailPoll() { Storage.FailPoll = true; }
		void Reset() { Storage = Store{}; }
		static constexpr bool SupportsFailureInjection = true;
	};

#if defined(ODOMETRY_TEST_HAS_MAPLE_FLASH)
	template<typename Codec>
	struct MapleFlashBackend
	{
		using Record = typename Codec::StorageType;
		using Flash = Inertia::Drivers::Storage::Flash::Stm32::Maple::InternalFlash;
		static constexpr uint16_t JournalPageCount = 4;
		static constexpr uint32_t TargetFlashSizeBytes = Flash::PhysicalFlashSizeBytes;
		static constexpr uint32_t JournalSeed = sizeof(Record);
		using JournalEntry = Inertia::Components::Storage::VersionedRecord::Envelope<Codec::RecordSize>;
		using Journal = Inertia::Components::Storage::FlashJournal::Journal<
			Flash, TargetFlashSizeBytes, JournalPageCount, JournalEntry>;
		using TypedJournal = Inertia::Components::Storage::FlashJournal::VersionedRecordJournal<
			Journal, Codec,
			Inertia::Components::Storage::VersionedRecord::Internal::CodecDispatcher<Codec>,
			Codec::RecordSize>;
		using Store = TypedJournal;
		using SaveTask = Inertia::Components::Storage::FlashJournal::AsyncVersionedRecordJournalTask<TypedJournal>;

		Journal JournalStorage;
		TypedJournal TypedStorage;
		Store& Storage;

		MapleFlashBackend()
			: JournalStorage(JournalSeed)
			, TypedStorage(JournalStorage)
			, Storage(TypedStorage)
		{}

		static uint32_t GetStartAddress() { return Journal::GetJournalStartAddress(); }
		static uint32_t GetEndAddress() { return Journal::GetJournalEndAddress(); }
		static uint32_t GetJournalSize() { return uint32_t(JournalPageCount) * Flash::PageSizeBytes; }

		bool IsRegionAvailable() const
		{
			return Flash::IsStorageRegionAvailable(GetStartAddress(), GetEndAddress());
		}

		bool Reset()
		{
			if (!IsRegionAvailable()) { return false; }
			for (uint16_t page = 0; page < JournalPageCount; ++page)
			{
				if (!Flash::ErasePage(GetStartAddress() + uint32_t(page) * Flash::PageSizeBytes)) { return false; }
			}
			return true;
		}

		bool HasRecord() const
		{
			return IsRegionAvailable() && Storage.Load().HasRecord();
		}

		bool Save(const Record& record)
		{
			return IsRegionAvailable() && TypedStorage.Save(record);
		}

		uint32_t GetSequence() const
		{
			const auto result = Storage.Load();
			return (result.HasRecord() ? result.Sequence : 0);
		}

		bool Load(Record& record) const
		{
			if (!IsRegionAvailable()) { return false; }
			const auto result = Storage.Load();
			if (!result.HasRecord()) { return false; }
			record = result.Record;
			return true;
		}

		bool CorruptSecondSnapshotPayload()
		{
			if (!IsRegionAvailable()) { return false; }
			const uint32_t payloadAddress = GetStartAddress() + Journal::GetRecordSize() + sizeof(uint32_t);
			const uint32_t payloadEndAddress = payloadAddress + Codec::RecordSize;
			for (uint32_t address = payloadAddress; address < payloadEndAddress; address += sizeof(uint16_t))
			{
				const uint16_t value = Flash::ReadHalfWord(address);
				if (value != UINT16_MAX)
				{
					const uint16_t corruptedValue = static_cast<uint16_t>(value & static_cast<uint16_t>(value - 1));
					if (corruptedValue != value && Flash::ProgramHalfWord(address, corruptedValue)) { return true; }
				}
			}
			return false;
		}
	};

	template<typename Codec>
	struct Backend<Codec, false>
	{
		using Record = typename Codec::StorageType;
		using Store = typename MapleFlashBackend<Codec>::Store;
		using SaveTask = typename MapleFlashBackend<Codec>::SaveTask;
		using Manager = Inertia::Components::Odometry::OdometryManagerTask<Codec, Store, SaveTask,
			Codec::UpdatePeriodMillis, Codec::UpdatePeriodMillis * 2UL>;

		MapleFlashBackend<Codec> BackendStorage;
		Store& Storage = BackendStorage.Storage;

		bool Seed(const Record& record) { return BackendStorage.Save(record); }
		bool Load(Record& record) const { return BackendStorage.Load(record); }
		uint32_t GetWriteCount() const { return BackendStorage.GetSequence(); }
		void FailBeginSave() {}
		void FailPoll() {}
		bool Reset() { return BackendStorage.Reset(); }
		static constexpr bool SupportsFailureInjection = false;
	};
#endif

#if defined(ODOMETRY_TEST_HAS_AVR_EEPROM)
	template<typename Codec>
	struct Backend<Codec, false>
	{
		using Record = typename Codec::StorageType;
		static constexpr uint16_t BaseAddress = 0;
		static constexpr uint16_t SlotCount = 4;
		static constexpr uint32_t JournalKey = sizeof(Record);
		using JournalEntry = Inertia::Components::Storage::VersionedRecord::Envelope<Codec::RecordSize>;
		using Journal = Inertia::Drivers::Storage::Eeprom::Journal<
			JournalEntry, BaseAddress, SlotCount, JournalKey>;
		using Store = Inertia::Drivers::Storage::Eeprom::VersionedRecordJournalStore<
			Codec, Codec::RecordSize, BaseAddress, SlotCount, JournalKey>;
		using SaveTask = Inertia::Drivers::Storage::Eeprom::AsyncVersionedRecordJournalSaveTask<Store>;
		using Manager = Inertia::Components::Odometry::OdometryManagerTask<Codec, Store, SaveTask,
			Codec::UpdatePeriodMillis, Codec::UpdatePeriodMillis * 2UL>;

		Journal JournalStorage;
		Store Storage;

		Backend()
			: JournalStorage()
			, Storage(JournalStorage)
		{}

		bool Seed(const Record& record)
		{
			return Storage.Save(record);
		}

		bool HasRecord() const { return Storage.Load().HasRecord(); }
		uint32_t GetSequence() const { return Storage.Load().Sequence; }
		bool Save(const Record& record) { return Storage.Save(record); }

		bool CorruptSlotEntryByte(const uint16_t slot)
		{
			if (slot >= SlotCount) { return false; }
			const uint32_t address = BaseAddress + uint32_t(slot) * Journal::SlotSizeBytes + sizeof(uint32_t);
			const uint8_t value = EmbeddedEEPROM::ReadBlock(static_cast<uint16_t>(address));
			EmbeddedEEPROM::WriteBlock(static_cast<uint16_t>(address), static_cast<uint8_t>(value ^ 1));
			return EmbeddedEEPROM::ReadBlock(static_cast<uint16_t>(address)) != value;
		}

		bool Load(Record& record) const
		{
			const auto result = Storage.Load();
			if (!result.HasRecord()) { return false; }
			record = result.Record;
			return true;
		}

		uint32_t GetWriteCount() const { return 0; }
		void FailBeginSave() {}
		void FailPoll() {}
		void Reset()
		{
			for (uint32_t offset = 0; offset < Journal::UsedSize; ++offset)
			{
				EmbeddedEEPROM::WriteBlock(static_cast<uint16_t>(BaseAddress + offset), UINT8_MAX);
			}
		}
		static constexpr bool SupportsFailureInjection = false;
	};
#endif

	template<typename Codec, bool UseRam>
	struct FailureBackend;

	template<typename Codec>
	struct FailureBackend<Codec, true>
	{
		using BackendType = Backend<Codec, true>;
		using Store = typename BackendType::Store;
		using Manager = typename BackendType::Manager;

		BackendType BackendStorage;
		Store& Storage;

		FailureBackend()
			: BackendStorage()
			, Storage(BackendStorage.Storage)
		{}

		void FailBeginSave() { BackendStorage.FailBeginSave(); }
		void FailPoll() { BackendStorage.FailPoll(); }
	};

#if defined(ODOMETRY_TEST_HAS_AVR_EEPROM) || defined(ODOMETRY_TEST_HAS_MAPLE_FLASH)
	template<typename Codec>
	struct FailureBackend<Codec, false>
	{
		using BackendType = Backend<Codec, false>;
		using Store = FailureInjectedStore<typename BackendType::Store>;
		using SaveTask = FailureInjectedSaveTask<Store>;
		using Manager = Inertia::Components::Odometry::OdometryManagerTask<Codec, Store, SaveTask,
			Codec::UpdatePeriodMillis, Codec::UpdatePeriodMillis * 2UL>;

		BackendType BackendStorage;
		Store Storage;

		FailureBackend()
			: BackendStorage()
			, Storage(BackendStorage.Storage)
		{}

		void FailBeginSave() { Storage.FailBeginSave(); }
		void FailPoll() { Storage.FailPoll(); }
	};
#endif
}

#endif
