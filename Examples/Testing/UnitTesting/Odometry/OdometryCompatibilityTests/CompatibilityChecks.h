#ifndef _INERTIA_ODOMETRY_COMPATIBILITY_CHECKS_h_
#define _INERTIA_ODOMETRY_COMPATIBILITY_CHECKS_h_

#include <TScheduler.hpp>
#include <Components/Odometry/StorageCodec.h>
#include <Components/Odometry/OdometryManager.h>
#include <Components/Storage/EepromJournal/VersionedRecordJournal.h>
#include <Components/Storage/EepromJournal/AsyncVersionedRecordJournalTask.h>
#include "RamByteStore.h"

namespace OdometryCompatibilityTests
{
	namespace Versioned = Inertia::Components::Storage::VersionedRecord;
	namespace Eeprom = Inertia::Components::Storage::EepromJournal;
	using Error = Inertia::Components::Odometry::OdometryErrorEnum;
	using CodecResult = Versioned::CodecResultEnum;

	struct MetricsV1 { uint32_t ActiveSeconds; };
	struct MetricsV2 { uint64_t ActiveSeconds; };
	struct MetricsV3 { uint64_t ActiveSeconds; uint32_t PresenceCount; };
	using CurrentCodec = Inertia::Components::Odometry::Codec::StorageCodec<MetricsV3, 3>;

	struct CodecV2 : Inertia::Components::Odometry::Codec::StorageCodec<MetricsV2, 2>
	{
		using NextCodec = CurrentCodec;
		static bool MigrateToNext(const StorageType& source, NextCodec::StorageType& destination)
		{
			destination.Base = source.Base;
			destination.Installation.ActiveSeconds = source.Installation.ActiveSeconds;
			destination.Installation.PresenceCount = 0;
			return true;
		}
	};

	struct CodecV1 : Inertia::Components::Odometry::Codec::StorageCodec<MetricsV1, 1>
	{
		using NextCodec = CodecV2;
		static bool RejectMigration;
		static bool MigrateToNext(const StorageType& source, NextCodec::StorageType& destination)
		{
			if (RejectMigration) { return false; }
			destination.Base = source.Base;
			destination.Installation.ActiveSeconds = source.Installation.ActiveSeconds;
			return true;
		}
	};
	bool CodecV1::RejectMigration = false;

	static constexpr size_t Capacity = 64;
	static constexpr uint16_t BaseAddress = 7;
	static constexpr uint16_t SlotCount = 3;
	static constexpr uint32_t Key = 0x4F444F31UL;
	using Envelope = Versioned::Envelope<Capacity>;
	using Journal = Eeprom::Journal<Envelope, RamByteStore, BaseAddress, SlotCount, Key>;
	using Registry = Versioned::CodecRegistry<CurrentCodec, CodecV1, CodecV2>;
	using Store = Eeprom::VersionedRecordJournal<Journal, CurrentCodec, Registry, Capacity>;
	using SaveTask = Eeprom::AsyncVersionedRecordJournalTask<Store>;
	using Manager = Inertia::Components::Odometry::OdometryManagerTask<CurrentCodec, Store, SaveTask, 10, 1000>;
	using Record = CurrentCodec::StorageType;

	static_assert(Registry::MaximumRecordSize <= Capacity, "Test schemas must fit one fixed envelope.");
	static_assert(Journal::SlotSizeBytes == sizeof(Envelope) + 9, "Unexpected physical slot geometry.");
	using OldStore = Eeprom::VersionedRecordJournal<Journal, CodecV1, Versioned::CodecRegistry<CodecV1>, Capacity>;
	static_assert(OldStore::RecordCapacity == Store::RecordCapacity, "Schema changes must not resize envelopes.");

	struct Installation : Inertia::Components::Odometry::IOdometryInstallationManager<MetricsV3>
	{
		uint8_t BootCallbacks = 0;
		uint8_t ResetCallbacks = 0;
		uint8_t Errors = 0;
		Error LastError = Error::None;
		void OnBootSuccess(MetricsV3&) override { ++BootCallbacks; }
		void OnOdometryUpdate(MetricsV3&) override {}
		void OnDataReset(MetricsV3& metrics) override { ++ResetCallbacks; metrics.ActiveSeconds = 42; }
		Inertia::Components::DateTime::TextDateStruct GetOdometryStartDate() const override
		{
			return Inertia::Components::DateTime::TextDateStruct::Get(2026, 12, 1);
		}
		void OnError(const Error error) override { ++Errors; LastError = error; }
	};

	CodecV1::StorageType OldRecord()
	{
		CodecV1::StorageType record{};
		record.Base.OdometryStartDate = Inertia::Components::DateTime::TextDateStruct::Get(2024, 2, 29);
		record.Base.BootCounter = 0x100000007ULL;
		record.Base.UpTimeSeconds = 0x200000009ULL;
		record.Installation.ActiveSeconds = 123456;
		return record;
	}

	template<typename Codec>
	bool Encode(const typename Codec::StorageType& record, Envelope& envelope)
	{
		envelope = {};
		envelope.Size = Codec::RecordSize;
		return Codec::Encode(record, envelope.Bytes, Capacity) == CodecResult::Success;
	}

	bool SeedOld(Journal& journal)
	{
		Envelope envelope{};
		return Encode<CodecV1>(OldRecord(), envelope) && journal.Save(envelope);
	}

	bool Preserved(const Record& actual, const uint64_t expectedBootCount)
	{
		const auto expected = OldRecord();
		return actual.Base.OdometryStartDate.Year == 2024
			&& actual.Base.OdometryStartDate.Month == 2
			&& actual.Base.OdometryStartDate.Day == 29
			&& actual.Base.BootCounter == expectedBootCount
			&& actual.Base.UpTimeSeconds == expected.Base.UpTimeSeconds
			&& actual.Installation.ActiveSeconds == expected.Installation.ActiveSeconds
			&& actual.Installation.PresenceCount == 0;
	}

	bool WaitForBoot(TS::Scheduler& scheduler, Manager& manager)
	{
		for (uint16_t attempt = 0; attempt < 1000 && !manager.IsActive(); ++attempt)
		{
			delay(1);
			scheduler.execute();
		}
		return manager.IsActive();
	}

	bool EmptyAndDamagedAreDifferent()
	{
		RamByteStore::Reset();
		Journal journal;
		Store storage(journal);
		RamByteStore::Bytes[0] = 0;
		RamByteStore::Bytes[RamByteStore::CapacityBytes - 1] = 0;
		if (!storage.Load().IsEmpty()) { return false; }
		RamByteStore::Bytes[BaseAddress + Journal::UsedSize - 1] = 0;
		const auto loaded = storage.Load();
		return !loaded.IsEmpty() && !loaded.HasRecord()
			&& loaded.JournalStatus == Journal::LoadStatus::NoValidSnapshot
			&& RamByteStore::WriteAttempts == 0;
	}

	bool FreshBootAndReboot()
	{
		RamByteStore::Reset();
		Journal journal;
		Store storage(journal);
		for (uint8_t boot = 1; boot <= 2; ++boot)
		{
			TS::Scheduler scheduler;
			Installation installation;
			Manager manager(scheduler, installation, storage);
			if (!manager.OnBoot() || !WaitForBoot(scheduler, manager)) { return false; }
			const auto result = storage.Load();
			if (!result.HasRecord() || result.Sequence != boot
				|| result.Record.Header.Version != 3 || result.Record.Base.BootCounter != boot
				|| result.Record.Installation.ActiveSeconds != 42 || installation.Errors != 0
				|| installation.ResetCallbacks != (boot == 1 ? 1 : 0)
				|| installation.BootCallbacks != (boot == 1 ? 0 : 1)) { return false; }
		}
		return true;
	}

	bool MigrationAndReboot()
	{
		RamByteStore::Reset();
		Journal journal;
		if (!SeedOld(journal)) { return false; }
		Store storage(journal);
		const uint16_t writes = RamByteStore::WriteAttempts;
		const auto migrated = storage.Load();
		if (!migrated.HasRecord() || !Preserved(migrated.Record, OldRecord().Base.BootCounter)
			|| RamByteStore::WriteAttempts != writes || migrated.Sequence != 1) { return false; }
		for (uint8_t boot = 1; boot <= 2; ++boot)
		{
			TS::Scheduler scheduler;
			Installation installation;
			Manager manager(scheduler, installation, storage);
			if (!manager.OnBoot() || !WaitForBoot(scheduler, manager)) { return false; }
			const auto saved = storage.Load();
			if (!saved.HasRecord() || saved.Record.Header.Version != 3 || saved.Sequence != boot + 1
				|| !Preserved(saved.Record, OldRecord().Base.BootCounter + boot)
				|| installation.ResetCallbacks != 0 || installation.BootCallbacks != 1
				|| installation.Errors != 0) { return false; }
		}
		return true;
	}

	template<typename StoreType>
	bool RejectWithoutWriting(StoreType& storage, const Error expected)
	{
		using TestSaveTask = Eeprom::AsyncVersionedRecordJournalTask<StoreType>;
		using TestManager = Inertia::Components::Odometry::OdometryManagerTask<CurrentCodec, StoreType, TestSaveTask, 10, 1000>;
		const uint16_t writes = RamByteStore::WriteAttempts;
		uint8_t before[RamByteStore::CapacityBytes];
		memcpy(before, RamByteStore::Bytes, sizeof(before));
		TS::Scheduler scheduler;
		Installation installation;
		TestManager manager(scheduler, installation, storage);
		if (manager.OnBoot()) { return false; }
		for (uint8_t step = 0; step < 5; ++step) { delay(1); scheduler.execute(); }
		return !manager.IsActive() && installation.Errors == 1 && installation.LastError == expected
			&& installation.ResetCallbacks == 0 && installation.BootCallbacks == 0
			&& RamByteStore::WriteAttempts == writes
			&& memcmp(before, RamByteStore::Bytes, sizeof(before)) == 0;
	}

	bool UnsupportedVersionDoesNotFallBack()
	{
		RamByteStore::Reset();
		Journal journal;
		Store storage(journal);
		if (!SeedOld(journal)) { return false; }
		using FutureCodec = Inertia::Components::Odometry::Codec::StorageCodec<MetricsV3, 99>;
		FutureCodec::StorageType future{};
		future.Base.BootCounter = 999;
		Envelope envelope{};
		if (!Encode<FutureCodec>(future, envelope) || !journal.Save(envelope)) { return false; }
		return storage.Load().CodecStatus == CodecResult::UnsupportedVersion
			&& RejectWithoutWriting(storage, Error::UnsupportedVersion)
			&& journal.Load().Sequence == 2;
	}

	bool UnregisteredHistoryStopsBoot()
	{
		RamByteStore::Reset();
		Journal journal;
		if (!SeedOld(journal)) { return false; }
		using CurrentOnlyStore = Eeprom::VersionedRecordJournal<Journal, CurrentCodec,
			Versioned::CodecRegistry<CurrentCodec>, Capacity>;
		CurrentOnlyStore storage(journal);
		return RejectWithoutWriting(storage, Error::UnsupportedVersion);
	}

	struct UnavailableStore : Store
	{
		using Store::Store;
		struct LoadResult
		{
			enum class Status : uint8_t { Loaded, StorageUnavailable };
			Status JournalStatus = Status::StorageUnavailable;
			CodecResult CodecStatus = CodecResult::InvalidSize;
			CurrentCodec::StorageType Record{};
			bool HasRecord() const { return false; }
			bool IsEmpty() const { return false; }
		};
		LoadResult Load() const { return {}; }
	};

	bool UnavailableReadStopsBoot()
	{
		RamByteStore::Reset();
		Journal journal;
		if (!SeedOld(journal)) { return false; }
		UnavailableStore storage(journal);
		return RejectWithoutWriting(storage, Error::LoadFailed);
	}

	bool InvalidEnvelopesAndChecksums()
	{
		for (uint8_t fault = 0; fault < 5; ++fault)
		{
			RamByteStore::Reset();
			Journal journal;
			Store storage(journal);
			Record record{};
			Envelope envelope{};
			if (!Encode<CurrentCodec>(record, envelope)) { return false; }
			if (fault == 0) { envelope.Size = 0; }
			else if (fault == 1) { envelope.Size = Capacity + 1; }
			else if (fault == 2) { --envelope.Size; }
			else if (fault == 3) { envelope.Bytes[sizeof(Inertia::Components::Odometry::OdometryHeader)] ^= 1; }
			else { envelope.Bytes[offsetof(Inertia::Components::Odometry::OdometryHeader, Size)] ^= 1; }
			if (!journal.Save(envelope) || !RejectWithoutWriting(storage, Error::InvalidRecord)) { return false; }
		}
		return true;
	}

	bool DamagedJournalStopsBoot()
	{
		RamByteStore::Reset();
		Journal journal;
		Store storage(journal);
		if (!SeedOld(journal)) { return false; }
		RamByteStore::Bytes[BaseAddress + sizeof(uint32_t)] ^= 1;
		return RejectWithoutWriting(storage, Error::LoadFailed);
	}

	bool MigrationFailureStopsBoot()
	{
		RamByteStore::Reset();
		Journal journal;
		Store storage(journal);
		if (!SeedOld(journal)) { return false; }
		CodecV1::RejectMigration = true;
		const bool passed = storage.Load().CodecStatus == CodecResult::MigrationFailed
			&& RejectWithoutWriting(storage, Error::MigrationFailed);
		CodecV1::RejectMigration = false;
		return passed;
	}

	bool CorruptNewestRecoversPrevious()
	{
		RamByteStore::Reset();
		Journal journal;
		Store storage(journal);
		if (!SeedOld(journal)) { return false; }
		const auto previous = storage.Load();
		if (!previous.HasRecord()) { return false; }
		Record next = previous.Record;
		next.Base.BootCounter++;
		if (!storage.Save(next)) { return false; }
		RamByteStore::Bytes[BaseAddress + Journal::SlotSizeBytes + sizeof(uint32_t)] ^= 1;
		const auto loaded = storage.Load();
		return loaded.HasRecord() && loaded.Sequence == 1
			&& Preserved(loaded.Record, OldRecord().Base.BootCounter);
	}

	bool CorruptionAcrossJournalSlots()
	{
		for (uint8_t damagedSlot = 0; damagedSlot < 2; ++damagedSlot)
		{
			for (uint16_t offset = 0; offset < Journal::SlotSizeBytes; ++offset)
			{
				for (uint8_t bit = 0; bit < 8; ++bit)
				{
					RamByteStore::Reset();
					Journal journal;
					Store storage(journal);
					if (!SeedOld(journal)) { return false; }
					const auto previous = storage.Load();
					if (!previous.HasRecord()) { return false; }
					Record next = previous.Record;
					++next.Base.BootCounter;
					if (!storage.Save(next)) { return false; }
					RamByteStore::Bytes[BaseAddress + damagedSlot * Journal::SlotSizeBytes + offset] ^= uint8_t(1U << bit);
					const uint16_t writes = RamByteStore::WriteAttempts;
					Journal rebootedJournal;
					Store rebooted(rebootedJournal);
					const auto loaded = rebooted.Load();
					const uint64_t boot = OldRecord().Base.BootCounter + (damagedSlot == 0 ? 1 : 0);
					if (!loaded.HasRecord() || loaded.Sequence != (damagedSlot == 0 ? 2UL : 1UL)
						|| !Preserved(loaded.Record, boot) || RamByteStore::WriteAttempts != writes) { return false; }
				}
			}
		}
		RamByteStore::Reset();
		Journal journal;
		Store storage(journal);
		if (!SeedOld(journal) || !SeedOld(journal)) { return false; }
		RamByteStore::Bytes[BaseAddress + Journal::SlotSizeBytes - 1] ^= 1;
		RamByteStore::Bytes[BaseAddress + 2 * Journal::SlotSizeBytes - 1] ^= 1;
		const uint16_t writes = RamByteStore::WriteAttempts;
		Record record{};
		Journal::SaveOperation operation;
		if (storage.Load().JournalStatus != Journal::LoadStatus::NoValidSnapshot
			|| storage.Save(record) || storage.BeginSave(record, operation)
			|| RamByteStore::Active || RamByteStore::WriteAttempts != writes
			|| !RejectWithoutWriting(storage, Error::LoadFailed)) { return false; }
		RamByteStore::Reset();
		if (!storage.BeginSave(record, operation)) { return false; }
		while (operation.Status() == Journal::SaveStatus::Pending) { operation.Step(); }
		return operation.Status() == Journal::SaveStatus::Completed && !RamByteStore::Active;
	}

	bool InterruptedMigrationAtEveryByte()
	{
		for (uint16_t cutoff = 0; cutoff <= Journal::SlotSizeBytes + 1; ++cutoff)
		{
			RamByteStore::Reset();
			{
				Journal journal;
				Store storage(journal);
				// Fill and wrap so the migration also overwrites a previously committed target slot.
				for (uint8_t seed = 0; seed < SlotCount; ++seed)
				{
					if (!SeedOld(journal)) { return false; }
				}
				const auto loaded = storage.Load();
				if (!loaded.HasRecord()) { return false; }
				Record next = loaded.Record;
				++next.Base.BootCounter;
				Store::SaveOperation operation;
				if (!storage.BeginSave(next, operation)) { return false; }
				for (uint16_t step = 0; step < cutoff; ++step)
				{
					if (operation.Step() != Store::SaveStatus::Pending) { return false; }
				}
			}
			// A power cut discards the operation and hardware session, but retains all written bytes.
			RamByteStore::Active = false;
			Journal rebootedJournal;
			Store rebooted(rebootedJournal);
			const auto recovered = rebooted.Load();
			const bool committed = cutoff == Journal::SlotSizeBytes + 1;
			if (!recovered.HasRecord() || recovered.Sequence != SlotCount + (committed ? 1 : 0)
				|| !Preserved(recovered.Record, OldRecord().Base.BootCounter + (committed ? 1 : 0))) { return false; }
			if (!rebooted.Save(recovered.Record)) { return false; }
			const auto retried = rebooted.Load();
			if (!retried.HasRecord() || retried.Record.Header.Version != 3
				|| retried.Sequence != recovered.Sequence + 1) { return false; }
		}
		return true;
	}

	bool TornMigrationWritesRecover()
	{
		const uint8_t masks[] = { 0x00, 0x55, 0xA5, 0xAA, 0xFF };
		for (uint8_t occupied = 1; occupied <= SlotCount; occupied += 2)
		{
			for (uint16_t cutoff = 0; cutoff <= Journal::SlotSizeBytes; ++cutoff)
			{
				for (uint8_t mask : masks)
				{
					RamByteStore::Reset();
					Journal journal;
					for (uint8_t seed = 0; seed < occupied; ++seed)
						if (!SeedOld(journal)) { return false; }
					Store storage(journal);
					const auto old = storage.Load();
					if (!old.HasRecord()) { return false; }
					Record next = old.Record;
					++next.Base.BootCounter;
					RamByteStore::WritesRemaining = cutoff;
					RamByteStore::TearOnFailure = true;
					RamByteStore::TearMask = mask;
					if (storage.Save(next)) { return false; }
					RamByteStore::WritesRemaining = -1;
					Journal rebootedJournal;
					Store rebooted(rebootedJournal);
					const auto result = rebooted.Load();
					const bool committed = cutoff == Journal::SlotSizeBytes && (mask & 0xA5) == 0xA5;
					if (!result.HasRecord() || result.Sequence != occupied + (committed ? 1 : 0)
						|| !Preserved(result.Record, OldRecord().Base.BootCounter + (committed ? 1 : 0))) { return false; }
				}
			}
		}
		for (uint16_t cutoff = 0; cutoff <= Journal::SlotSizeBytes; ++cutoff)
		{
			for (uint8_t mask : masks)
			{
				RamByteStore::Reset();
				Journal journal;
				Store storage(journal);
				Record record{};
				record.Base.BootCounter = 17;
				RamByteStore::WritesRemaining = cutoff;
				RamByteStore::TearOnFailure = true;
				RamByteStore::TearMask = mask;
				if (storage.Save(record)) { return false; }
				RamByteStore::WritesRemaining = -1;
				Journal rebootedJournal;
				Store rebooted(rebootedJournal);
				const auto result = rebooted.Load();
				const bool committed = cutoff == Journal::SlotSizeBytes && (mask & 0xA5) == 0xA5;
				if (committed)
				{
					if (!result.HasRecord() || result.Record.Base.BootCounter != 17) { return false; }
				}
				else if (cutoff == 0 && mask == 0)
				{
					if (!result.IsEmpty()) { return false; }
				}
				else if (result.JournalStatus != Journal::LoadStatus::NoValidSnapshot) { return false; }
			}
		}
		return true;
	}

	bool InterruptedFirstSaveIsNotEmpty()
	{
		for (uint16_t cutoff = 1; cutoff < Journal::SlotSizeBytes + 1; ++cutoff)
		{
			RamByteStore::Reset();
			{
				Journal journal;
				Store storage(journal);
				Record record{};
				Store::SaveOperation operation;
				if (!storage.BeginSave(record, operation)) { return false; }
				for (uint16_t step = 0; step < cutoff; ++step) { operation.Step(); }
			}
			RamByteStore::Active = false;
			Journal journal;
			Store storage(journal);
			if (!RejectWithoutWriting(storage, Error::LoadFailed)) { return false; }
		}
		return true;
	}

	bool FailedAsyncMigrationKeepsOldRecord()
	{
		RamByteStore::Reset();
		Journal journal;
		Store storage(journal);
		if (!SeedOld(journal)) { return false; }
		TS::Scheduler scheduler;
		Installation installation;
		Manager manager(scheduler, installation, storage);
		RamByteStore::WritesRemaining = 5;
		if (!manager.OnBoot()) { return false; }
		for (uint16_t step = 0; step < 1000 && installation.Errors == 0; ++step)
		{
			delay(1);
			scheduler.execute();
		}
		const auto loaded = storage.Load();
		return installation.Errors == 1 && installation.LastError == Error::SaveFailed
			&& !manager.IsActive() && installation.ResetCallbacks == 0
			&& loaded.HasRecord() && loaded.Sequence == 1
			&& Preserved(loaded.Record, OldRecord().Base.BootCounter);
	}
}

#endif
