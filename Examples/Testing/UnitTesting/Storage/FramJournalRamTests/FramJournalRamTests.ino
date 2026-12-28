#include <Arduino.h>
#include <InertiaModel.h>
#include <Drivers/Storage/Fram/AsyncVersionedRecordJournalTask.h>
#include <Components/Odometry/StorageCodec.h>
#include <Components/Odometry/OdometryManager.h>

namespace Fram = Inertia::Drivers::Storage::Fram;
namespace Odometry = Inertia::Components::Odometry;

struct RamFram : Inertia::Components::Storage::Fram::IFramDriver
{
	uint8_t Bytes[256];
	bool Start() override { return true; }
	void Stop() override {}
	bool IsStarted() const override { return true; }
	bool Read(uint16_t address, uint8_t* data, size_t count) override
	{
		if (uint32_t(address) + count > sizeof(Bytes)) return false;
		memcpy(data, Bytes + address, count);
		return true;
	}
	bool Write(uint16_t address, const uint8_t* data, size_t count) override
	{
		if (uint32_t(address) + count > sizeof(Bytes)) return false;
		memcpy(Bytes + address, data, count);
		return true;
	}
	void Clear() { memset(Bytes, 0xFF, sizeof(Bytes)); }
};

struct OldMetrics { uint32_t Events; };
struct NewMetrics { uint32_t Events; uint32_t ActiveSeconds; };
using NewCodec = Odometry::Codec::StorageCodec<NewMetrics, 2>;
struct OldCodec : Odometry::Codec::StorageCodec<OldMetrics, 1>
{
	using NextCodec = NewCodec;
	static bool MigrateToNext(const StorageType& oldRecord, NewCodec::StorageType& newRecord)
	{
		newRecord.Base = oldRecord.Base;
		newRecord.Installation.Events = oldRecord.Installation.Events;
		newRecord.Installation.ActiveSeconds = 0;
		return true;
	}
};

constexpr size_t Capacity = 48;
using Envelope = Inertia::Components::Storage::VersionedRecord::Envelope<Capacity>;
using Raw = Fram::Journal<Envelope, 256, 0, 3, 0x1234>;
using OldStore = Fram::VersionedRecordJournalStore<OldCodec, Capacity, 256, 0, 3, 0x1234>;
using NewStore = Fram::VersionedRecordJournalStore<NewCodec, Capacity, 256, 0, 3, 0x1234, OldCodec>;

RamFram Device;
Raw Journal(Device);
OldStore Previous(Journal);
NewStore Current(Journal);

struct Installation : Odometry::IOdometryInstallationManager<NewMetrics>
{
	Odometry::OdometryErrorEnum Error = Odometry::OdometryErrorEnum::None;
	void OnBootSuccess(NewMetrics&) override {}
	void OnOdometryUpdate(NewMetrics&) override {}
	void OnDataReset(NewMetrics&) override {}
	Inertia::Components::DateTime::TextDateStruct GetOdometryStartDate() const override
	{
		return Inertia::Components::DateTime::TextDateStruct::Get(2026, 1, 1);
	}
	void OnError(Odometry::OdometryErrorEnum error) override { Error = error; }
};

bool TestManagerMigration()
{
	Device.Clear();
	OldCodec::StorageType oldRecord{};
	oldRecord.Base.BootCounter = 123;
	oldRecord.Installation.Events = 17;
	if (!Previous.Save(oldRecord)) return false;
	TS::Scheduler scheduler;
	Installation installation;
	using SaveTask = Fram::AsyncVersionedRecordJournalSaveTask<NewStore>;
	using Manager = Odometry::OdometryManagerTask<NewCodec, NewStore, SaveTask, 10, 1000>;
	Manager manager(scheduler, installation, Current);
	if (!manager.OnBoot()) return false;
	for (uint16_t i = 0; i < 1000 && !manager.IsActive(); ++i)
	{
		delay(1);
		scheduler.execute();
	}
	const auto result = Current.Load();
	return manager.IsActive() && installation.Error == Odometry::OdometryErrorEnum::None
		&& result.HasRecord() && result.Record.Base.BootCounter == 124
		&& result.Record.Installation.Events == 17 && result.Record.Installation.ActiveSeconds == 0;
}

bool RunTests()
{
	OldCodec::StorageType oldRecord{};
	oldRecord.Base.BootCounter = 123;
	oldRecord.Installation.Events = 17;
	NewCodec::StorageType newRecord{};
	newRecord.Base.BootCounter = 123;
	newRecord.Installation.Events = 18;
	newRecord.Installation.ActiveSeconds = 99;
	for (uint8_t occupied = 1; occupied <= 3; occupied += 2)
	{
		for (uint16_t cut = 0; cut <= Raw::SlotSizeBytes + 1; ++cut)
		{
			Device.Clear();
			if (!Current.Load().IsEmpty()) return false;
			for (uint8_t i = 0; i < occupied; ++i) if (!Previous.Save(oldRecord)) return false;
			{
				Raw::SaveOperation operation;
				if (!Current.BeginSave(newRecord, operation)) return false;
				for (uint16_t i = 0; i < cut; ++i) operation.Step();
			}
			const auto result = Current.Load();
			if (!result.HasRecord() || result.Record.Base.BootCounter != 123) return false;
			if (result.Record.Installation.Events != (cut <= Raw::SlotSizeBytes ? 17UL : 18UL)) return false;
			if (result.Record.Installation.ActiveSeconds != (cut <= Raw::SlotSizeBytes ? 0UL : 99UL)) return false;
			if (!Current.Save(newRecord) || Current.Load().Record.Installation.Events != 18) return false;
		}
	}
	Device.Clear();
	Device.Bytes[0] = 0;
	if (Current.Load().JournalStatus != Fram::JournalLoadStatus::NoValidSnapshot || Current.Save(newRecord)) return false;
	return TestManagerMigration();
}

void setup()
{
	Serial.begin(115200);
	delay(500);
	Serial.println(RunTests() ? F("RESULT: PASS") : F("RESULT: FAIL"));
	Serial.flush();
}

void loop() {}
