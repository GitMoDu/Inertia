#define _TASK_OO_CALLBACKS

#include <TScheduler.hpp>
#include <InertiaModel.h>
#include <InertiaDrivers.h>
#include "TestStore.h"
#include "OdometryBackend.h"

// 1 runs RAM-only tests; 0 also enables destructive physical EEPROM/flash tests.
#ifndef USE_RAM_EEPROM
#define USE_RAM_EEPROM 1
#endif

#if defined(ODOMETRY_TEST_HAS_AVR_EEPROM)
#include "EepromStoreCompileCheck.h"
#endif

#if USE_RAM_EEPROM != 0 && USE_RAM_EEPROM != 1
#error USE_RAM_EEPROM must be set to 0 or 1.
#endif
#if !USE_RAM_EEPROM && !defined(ODOMETRY_TEST_HAS_AVR_EEPROM) \
	&& !defined(ODOMETRY_TEST_HAS_MAPLE_FLASH)
#error USE_RAM_EEPROM=0 requires a supported AVR EEPROM or STM32F1 Maple flash backend.
#endif
#if defined(ODOMETRY_TEST_HAS_AVR_EEPROM) && defined(ODOMETRY_TEST_HAS_MAPLE_FLASH)
#error Multiple physical persistence backends are available; select one platform per build.
#endif

struct InstallationMetrics
{
	uint64_t ActiveSeconds;
	uint16_t StartCount;
};

struct TestCodec : Inertia::Components::Odometry::Codec::StorageCodec<InstallationMetrics>
{
	static constexpr uint32_t UpdatePeriodMillis = 1000;
};

using RecordType = TestCodec::StorageType;
static constexpr bool UseRamEeprom = USE_RAM_EEPROM;

struct TestInstallationManager : Inertia::Components::Odometry::IOdometryInstallationManager<InstallationMetrics>
{
	uint8_t ErrorCount = 0;
	Inertia::Components::Odometry::OdometryErrorEnum LastError = Inertia::Components::Odometry::OdometryErrorEnum::None;

	void OnBootSuccess(InstallationMetrics&) override {}
	void OnOdometryUpdate(InstallationMetrics& installationOdometry) override
	{
		installationOdometry.ActiveSeconds++;
	}
	void OnDataReset(InstallationMetrics& installationOdometry) override
	{
		installationOdometry.ActiveSeconds = 42;
	}
	Inertia::Components::DateTime::TextDateStruct GetOdometryStartDate() const override
	{
		return Inertia::Components::DateTime::TextDateStruct::Get(2025, 4, 3);
	}
	void OnError(Inertia::Components::Odometry::OdometryErrorEnum error) override
	{
		ErrorCount++;
		LastError = error;
	}
};

using BackendType = OdometryTests::Backend<TestCodec, UseRamEeprom>;
using ManagerType = BackendType::Manager;
#if defined(ODOMETRY_TEST_HAS_AVR_EEPROM)
using EepromCompileCheck = OdometryTests::EepromStoreCompileCheck<TestCodec, TestCodec::RecordSize>;

bool CompileRealEepromBackend(TS::Scheduler& scheduler,
	EepromCompileCheck::Store& store, RecordType& record)
{
	return EepromCompileCheck::ExerciseApi(scheduler, store, record);
}
#endif

uint8_t FailedChecks = 0;
uint8_t PassedChecks = 0;

void Report(const char* name, const bool passed, const uint32_t durationMillis)
{
	Serial.print(passed ? F("PASS: ") : F("FAIL: "));
	Serial.println(name);
	Serial.print(F("  duration: "));
	Serial.print(durationMillis);
	Serial.println(F(" ms"));
	if (passed) { PassedChecks++; }
	else { FailedChecks++; }
}

void RunTest(const char* name, bool (*test)())
{
	Serial.print(F("RUN: "));
	Serial.println(name);
	Serial.flush();
	const uint32_t startMillis = millis();
	const bool passed = test();
	Report(name, passed, static_cast<uint32_t>(millis() - startMillis));
}

void PrintTestMetadata()
{
	Serial.println(F("Inertia odometry persistence tests"));
	Serial.println(F("======================================"));
	Serial.print(F("Manager-test backend: "));
#if USE_RAM_EEPROM
	Serial.println(F("RAM fake; no hardware persistence"));
#elif defined(ARDUINO_ARCH_AVR)
	Serial.println(F("Physical AVR EEPROM (nonvolatile EEPROM, not program flash)"));
#elif defined(ODOMETRY_TEST_HAS_MAPLE_FLASH)
	Serial.println(F("Physical STM32F1 Maple internal flash"));
#else
	Serial.println(F("Unsupported backend selection"));
#endif
#if !USE_RAM_EEPROM && defined(ODOMETRY_TEST_HAS_AVR_EEPROM)
	Serial.print(F("EEPROM journal first address: "));
	Serial.println(OdometryTests::Backend<TestCodec, false>::BaseAddress);
	Serial.print(F("Journal slots: "));
	Serial.println(OdometryTests::Backend<TestCodec, false>::SlotCount);
	Serial.print(F("Bytes per journal slot: "));
	Serial.println(OdometryTests::Backend<TestCodec, false>::Journal::SlotSizeBytes);
	Serial.print(F("Reserved EEPROM bytes: "));
	Serial.println(OdometryTests::Backend<TestCodec, false>::Journal::UsedSize);
	Serial.print(F("EEPROM journal last address: "));
	Serial.println(OdometryTests::Backend<TestCodec, false>::BaseAddress
		+ OdometryTests::Backend<TestCodec, false>::Journal::UsedSize - 1);
#endif
#if !USE_RAM_EEPROM && defined(ODOMETRY_TEST_HAS_AVR_EEPROM)
	Serial.println(F("WARNING: physical tests erase and overwrite reserved storage"));
	Serial.println(F("Direct physical EEPROM journal tests: enabled"));
#elif USE_RAM_EEPROM
	Serial.println(F("Direct physical EEPROM journal tests: disabled (RAM-only mode)"));
#else
	Serial.println(F("Direct physical EEPROM journal tests: unavailable on this target"));
#endif
#if !USE_RAM_EEPROM && defined(ODOMETRY_TEST_HAS_MAPLE_FLASH)
	Serial.println(F("WARNING: physical tests erase and overwrite reserved storage"));
	Serial.println(F("Maple STM32 internal flash journal tests: enabled"));
	Serial.print(F("Flash journal start address: 0x"));
	Serial.println(OdometryTests::MapleFlashBackend<TestCodec>::GetStartAddress(), HEX);
	Serial.print(F("Flash journal end address: 0x"));
	Serial.println(OdometryTests::MapleFlashBackend<TestCodec>::GetEndAddress(), HEX);
	Serial.print(F("Flash journal reserved bytes: "));
	Serial.println(OdometryTests::MapleFlashBackend<TestCodec>::GetJournalSize());
	Serial.print(F("Flash journal pages: "));
	Serial.println(OdometryTests::MapleFlashBackend<TestCodec>::JournalPageCount);
	Serial.print(F("Flash region currently available: "));
	Serial.println(OdometryTests::MapleFlashBackend<TestCodec>().IsRegionAvailable() ? F("yes") : F("no"));
#elif USE_RAM_EEPROM
	Serial.println(F("Maple STM32 internal flash journal tests: disabled (RAM-only mode)"));
#else
	Serial.println(F("Maple STM32 internal flash journal tests: unavailable on this target"));
#endif
	Serial.print(F("USE_RAM_EEPROM: "));
	Serial.println(UseRamEeprom ? 1 : 0);
	Serial.print(F("Platform: "));
#if defined(ARDUINO_ARCH_AVR)
	Serial.println(F("AVR"));
#if !defined(ODOMETRY_TEST_HAS_AVR_EEPROM)
	Serial.println(F("AVR EEPROM backend unavailable for this MCU; RAM fake selected"));
#endif
#elif defined(ARDUINO_ARCH_STM32)
	Serial.println(F("STM32"));
#else
	Serial.println(F("other Arduino platform"));
#endif
	Serial.print(F("Serial baud: "));
	Serial.println(115200);
	Serial.print(F("Odometry update period: "));
	Serial.print(TestCodec::UpdatePeriodMillis);
	Serial.println(F(" ms"));
	Serial.print(F("Encoded record size: "));
	Serial.print(TestCodec::RecordSize);
	Serial.println(F(" bytes"));
	Serial.print(F("Storage record object size: "));
	Serial.print(sizeof(RecordType));
	Serial.println(F(" bytes"));
#if USE_RAM_EEPROM
	Serial.println(F("Failure injection: enabled"));
#else
	Serial.println(F("Failure injection: enabled (test-only adapter; injected cases do not write physical storage)"));
#endif
	Serial.println();
}

bool TestMillisecondRemainderCarry()
{
	Inertia::Components::DateTime::MillisecondAccumulator accumulator;
	accumulator.Accumulate(999);
	if (accumulator.ConsumeSeconds() != 0 || accumulator.GetAccumulatedMillis() != 999) { return false; }
	accumulator.Accumulate(1);
	if (accumulator.ConsumeSeconds() != 1 || accumulator.GetAccumulatedMillis() != 0) { return false; }
	accumulator.Accumulate(1250);
	if (accumulator.ConsumeSeconds() != 1 || accumulator.GetAccumulatedMillis() != 250) { return false; }
	accumulator.Accumulate(1750);
	if (accumulator.ConsumeSeconds() != 2 || accumulator.GetAccumulatedMillis() != 0) { return false; }

	accumulator.Accumulate(2ULL * 24ULL * 60ULL * 60ULL * 1000ULL
		+ 3ULL * 60ULL * 60ULL * 1000ULL + 42567ULL);
	return accumulator.ConsumeDays() == 2
		&& accumulator.GetAccumulatedMillis() == 3ULL * 60ULL * 60ULL * 1000ULL + 42567ULL
		&& accumulator.ConsumeHours() == 3
		&& accumulator.GetAccumulatedMillis() == 42567
		&& accumulator.ConsumeSeconds() == 42
		&& accumulator.GetAccumulatedMillis() == 567
		&& accumulator.ConsumeMilliseconds() == 567
		&& accumulator.GetAccumulatedMillis() == 0;
}

template<typename T>
bool TestUnsignedAccumulatorInput(const T elapsedMillis, const uint64_t expectedMillis)
{
	Inertia::Components::DateTime::MillisecondAccumulator accumulator;
	accumulator.Accumulate(elapsedMillis);
	return accumulator.GetAccumulatedMillis() == expectedMillis;
}

template<typename T>
bool TestSignedAccumulatorInput(const T elapsedMillis, const uint64_t expectedMillis)
{
	Inertia::Components::DateTime::MillisecondAccumulator accumulator;
	accumulator.Accumulate(static_cast<T>(-1));
	if (accumulator.GetAccumulatedMillis() != 0) { return false; }
	accumulator.Accumulate(elapsedMillis);
	return accumulator.GetAccumulatedMillis() == expectedMillis;
}

bool TestMillisecondAccumulatorPrimitiveWidths()
{
	return TestUnsignedAccumulatorInput(static_cast<uint8_t>(UINT8_MAX), UINT8_MAX)
		&& TestUnsignedAccumulatorInput(static_cast<uint16_t>(UINT16_MAX), UINT16_MAX)
		&& TestUnsignedAccumulatorInput(static_cast<uint32_t>(UINT32_MAX), UINT32_MAX)
		&& TestUnsignedAccumulatorInput(static_cast<uint64_t>(UINT64_MAX), UINT64_MAX)
		&& TestSignedAccumulatorInput(static_cast<int8_t>(INT8_MAX), INT8_MAX)
		&& TestSignedAccumulatorInput(static_cast<int16_t>(INT16_MAX), INT16_MAX)
		&& TestSignedAccumulatorInput(static_cast<int32_t>(INT32_MAX), INT32_MAX)
		&& TestSignedAccumulatorInput(static_cast<int64_t>(INT64_MAX), INT64_MAX);
}

bool TestManagerInitializesTypedRecord()
{
	BackendType backend;
	backend.Reset();
	TestInstallationManager installationManager;
	TS::Scheduler scheduler;
	ManagerType manager(scheduler, installationManager, backend.Storage);
	if (!manager.OnBoot()) { return false; }

	for (uint32_t attempt = 0; attempt < ManagerType::InternalUpdatePeriodMillis * 2 && !manager.IsActive(); attempt++)
	{
		delay(1);
		scheduler.execute();
	}

	RecordType record{};
	return backend.Load(record)
		&& installationManager.ErrorCount == 0
		&& record.Base.BootCounter == 1
		&& record.Base.OdometryStartDate.Year == 2025
		&& record.Base.OdometryStartDate.Month == 4
		&& record.Base.OdometryStartDate.Day == 3
		&& record.Installation.ActiveSeconds == 42;
}

bool TestManagerLoadsAndIncrementsBootCount()
{
	BackendType backend;
	backend.Reset();
	RecordType record{};
	record.Base.BootCounter = 7;
	record.Base.OdometryStartDate = Inertia::Components::DateTime::TextDateStruct::Get(2024, 1, 2);
	record.Installation.StartCount = 5;
	if (!backend.Seed(record)) { return false; }

	TestInstallationManager installationManager;
	TS::Scheduler scheduler;
	ManagerType manager(scheduler, installationManager, backend.Storage);
	if (!manager.OnBoot()) { return false; }
	for (uint32_t attempt = 0; attempt < ManagerType::InternalUpdatePeriodMillis * 2 && !manager.IsActive(); attempt++)
	{
		delay(1);
		scheduler.execute();
	}

	if (!backend.Load(record)) { return false; }
	return record.Base.BootCounter == 8
		&& record.Installation.StartCount == 5
		&& installationManager.ErrorCount == 0;
}

bool TestManagerPersistsPeriodicUptimeAndMetrics()
{
	BackendType backend;
	backend.Reset();
	TestInstallationManager installationManager;
	TS::Scheduler scheduler;
	ManagerType manager(scheduler, installationManager, backend.Storage);
	if (!manager.OnBoot()) { return false; }

	const uint32_t timeoutMillis = ManagerType::WritePeriodMillis * 3UL;
	const uint32_t startMillis = millis();
	RecordType record{};
	while (static_cast<uint32_t>(millis() - startMillis) < timeoutMillis)
	{
		delay(1);
		scheduler.execute();
		if (manager.IsActive() && backend.Load(record)
			&& record.Base.UpTimeSeconds >= 1
			&& record.Installation.ActiveSeconds >= 43) {
			break;
		}
	}

	return backend.Load(record)
		&& installationManager.ErrorCount == 0
		&& record.Base.UpTimeSeconds >= 1
		&& record.Installation.ActiveSeconds >= 43;
}

#if defined(ODOMETRY_TEST_HAS_MAPLE_FLASH)
bool TestMapleFlashJournalStartsEmpty()
{
	typedef OdometryTests::MapleFlashBackend<TestCodec> FlashBackend;
	FlashBackend backend;
	if (!backend.Reset()) { return false; }
	return !backend.HasRecord() && backend.GetSequence() == 0;
}

bool TestMapleFlashJournalLoadsTypedSnapshot()
{
	typedef OdometryTests::MapleFlashBackend<TestCodec> FlashBackend;
	FlashBackend backend;
	if (!backend.Reset()) { return false; }
	RecordType expected{};
	expected.Base.BootCounter = 17;
	expected.Base.OdometryStartDate = Inertia::Components::DateTime::TextDateStruct::Get(2023, 9, 14);
	expected.Base.UpTimeSeconds = 123456;
	expected.Installation.ActiveSeconds = 7654;
	expected.Installation.StartCount = 29;
	if (!backend.Save(expected)) { return false; }

	RecordType actual{};
	return backend.Load(actual)
		&& backend.GetSequence() == 1
		&& actual.Base.BootCounter == expected.Base.BootCounter
		&& actual.Base.OdometryStartDate.Year == expected.Base.OdometryStartDate.Year
		&& actual.Base.OdometryStartDate.Month == expected.Base.OdometryStartDate.Month
		&& actual.Base.OdometryStartDate.Day == expected.Base.OdometryStartDate.Day
		&& actual.Base.UpTimeSeconds == expected.Base.UpTimeSeconds
		&& actual.Installation.ActiveSeconds == expected.Installation.ActiveSeconds
		&& actual.Installation.StartCount == expected.Installation.StartCount;
}

bool TestMapleFlashJournalRecoversPreviousSnapshot()
{
	typedef OdometryTests::MapleFlashBackend<TestCodec> FlashBackend;
	FlashBackend backend;
	if (!backend.Reset()) { return false; }
	RecordType previous{};
	previous.Base.BootCounter = 4;
	previous.Base.OdometryStartDate = Inertia::Components::DateTime::TextDateStruct::Get(2024, 2, 8);
	RecordType latest = previous;
	latest.Base.BootCounter = 5;
	if (!backend.Save(previous) || !backend.Save(latest) || !backend.CorruptSecondSnapshotPayload()) { return false; }

	RecordType recovered{};
	return backend.Load(recovered)
		&& backend.GetSequence() == 1
		&& recovered.Base.BootCounter == previous.Base.BootCounter
		&& recovered.Base.OdometryStartDate.Year == previous.Base.OdometryStartDate.Year
		&& recovered.Base.OdometryStartDate.Month == previous.Base.OdometryStartDate.Month
		&& recovered.Base.OdometryStartDate.Day == previous.Base.OdometryStartDate.Day;
}

bool TestMapleFlashJournalRotatesAcrossPages()
{
	typedef OdometryTests::MapleFlashBackend<TestCodec> FlashBackend;
	FlashBackend backend;
	if (!backend.Reset()) { return false; }
	RecordType latest{};
	latest.Base.OdometryStartDate = Inertia::Components::DateTime::TextDateStruct::Get(2025, 6, 12);
	const uint32_t saveCount = FlashBackend::JournalPageCount * FlashBackend::Journal::GetSlotsPerPage() + 2;
	for (uint32_t index = 1; index <= saveCount; ++index)
	{
		latest.Base.BootCounter = index;
		latest.Base.UpTimeSeconds = index * 100;
		latest.Installation.ActiveSeconds = uint64_t(index) * 10;
		if (!backend.Save(latest)) { return false; }
	}

	RecordType recovered{};
	return backend.Load(recovered)
		&& backend.GetSequence() == saveCount
		&& recovered.Base.BootCounter == latest.Base.BootCounter
		&& recovered.Base.UpTimeSeconds == latest.Base.UpTimeSeconds
		&& recovered.Installation.ActiveSeconds == latest.Installation.ActiveSeconds;
}
#endif

#if defined(ODOMETRY_TEST_HAS_AVR_EEPROM)
bool TestEepromJournalStartsEmpty()
{
	typedef OdometryTests::Backend<TestCodec, false> EepromBackend;
	EepromBackend backend;
	backend.Reset();
	return !backend.HasRecord() && backend.GetSequence() == 0;
}

bool TestEepromJournalLoadsTypedSnapshot()
{
	typedef OdometryTests::Backend<TestCodec, false> EepromBackend;
	EepromBackend backend;
	backend.Reset();
	RecordType expected{};
	expected.Base.BootCounter = 17;
	expected.Base.OdometryStartDate = Inertia::Components::DateTime::TextDateStruct::Get(2023, 9, 14);
	expected.Base.UpTimeSeconds = 123456;
	expected.Installation.ActiveSeconds = 7654;
	expected.Installation.StartCount = 29;
	if (!backend.Save(expected)) { return false; }

	RecordType actual{};
	return backend.Load(actual)
		&& backend.GetSequence() == 1
		&& actual.Base.BootCounter == expected.Base.BootCounter
		&& actual.Base.OdometryStartDate.Year == expected.Base.OdometryStartDate.Year
		&& actual.Base.OdometryStartDate.Month == expected.Base.OdometryStartDate.Month
		&& actual.Base.OdometryStartDate.Day == expected.Base.OdometryStartDate.Day
		&& actual.Base.UpTimeSeconds == expected.Base.UpTimeSeconds
		&& actual.Installation.ActiveSeconds == expected.Installation.ActiveSeconds
		&& actual.Installation.StartCount == expected.Installation.StartCount;
}

bool TestEepromJournalRecoversPreviousCommittedSnapshot()
{
	typedef OdometryTests::Backend<TestCodec, false> EepromBackend;
	EepromBackend backend;
	backend.Reset();
	RecordType previous{};
	previous.Base.BootCounter = 4;
	previous.Base.OdometryStartDate = Inertia::Components::DateTime::TextDateStruct::Get(2024, 2, 8);
	RecordType latest = previous;
	latest.Base.BootCounter = 5;
	if (!backend.Save(previous) || !backend.Save(latest)) { return false; }
	if (!backend.CorruptSlotEntryByte(static_cast<uint16_t>((backend.GetSequence() - 1) % EepromBackend::SlotCount)))
	{
		return false;
	}

	RecordType recovered{};
	return backend.Load(recovered)
		&& backend.GetSequence() == 1
		&& recovered.Base.BootCounter == previous.Base.BootCounter
		&& recovered.Base.OdometryStartDate.Year == previous.Base.OdometryStartDate.Year
		&& recovered.Base.OdometryStartDate.Month == previous.Base.OdometryStartDate.Month
		&& recovered.Base.OdometryStartDate.Day == previous.Base.OdometryStartDate.Day;
}

bool TestEepromJournalRotatesSnapshotsAcrossSlots()
{
	typedef OdometryTests::Backend<TestCodec, false> EepromBackend;
	EepromBackend backend;
	backend.Reset();
	RecordType latest{};
	latest.Base.OdometryStartDate = Inertia::Components::DateTime::TextDateStruct::Get(2025, 6, 12);
	for (uint8_t index = 1; index <= EepromBackend::SlotCount + 2; ++index)
	{
		latest.Base.BootCounter = index;
		latest.Base.UpTimeSeconds = uint32_t(index) * 100;
		latest.Installation.ActiveSeconds = uint64_t(index) * 10;
		if (!backend.Save(latest)) { return false; }
	}

	RecordType recovered{};
	return backend.Load(recovered)
		&& backend.GetSequence() == EepromBackend::SlotCount + 2
		&& recovered.Base.BootCounter == latest.Base.BootCounter
		&& recovered.Base.UpTimeSeconds == latest.Base.UpTimeSeconds
		&& recovered.Installation.ActiveSeconds == latest.Installation.ActiveSeconds;
}
#endif

bool TestManagerReportsWriteFailure()
{
	typedef OdometryTests::FailureBackend<TestCodec, UseRamEeprom> FailureBackendType;
	FailureBackendType backend;
	backend.FailBeginSave();
	TestInstallationManager installationManager;
	TS::Scheduler scheduler;
	FailureBackendType::Manager manager(scheduler, installationManager, backend.Storage);
	return !manager.OnBoot()
		&& installationManager.ErrorCount == 1
		&& installationManager.LastError == Inertia::Components::Odometry::OdometryErrorEnum::SaveRequestFailed;
}

bool TestManagerReportsAsyncWriteFailure()
{
	typedef OdometryTests::FailureBackend<TestCodec, UseRamEeprom> FailureBackendType;
	FailureBackendType backend;
	backend.FailPoll();
	TestInstallationManager installationManager;
	TS::Scheduler scheduler;
	FailureBackendType::Manager manager(scheduler, installationManager, backend.Storage);
	if (!manager.OnBoot()) { return false; }
	for (uint32_t attempt = 0; attempt < FailureBackendType::Manager::InternalUpdatePeriodMillis * 2
		&& installationManager.ErrorCount == 0; attempt++)
	{
		delay(1);
		scheduler.execute();
	}
	return installationManager.ErrorCount == 1
		&& installationManager.LastError == Inertia::Components::Odometry::OdometryErrorEnum::SaveFailed;
}

void setup()
{
	delay(2000);
	Serial.begin(115200);
	delay(2000);
	PrintTestMetadata();
	delay(100);
	const uint32_t suiteStartMillis = millis();
	RunTest("millisecond remainder carries across consume passes", TestMillisecondRemainderCarry);
	RunTest("millisecond accumulator accepts all primitive integer widths", TestMillisecondAccumulatorPrimitiveWidths);
	RunTest("manager initializes and persists a typed record", TestManagerInitializesTypedRecord);
	RunTest("manager increments boot count on an existing record", TestManagerLoadsAndIncrementsBootCount);
	RunTest("manager persists periodic uptime and installation metrics", TestManagerPersistsPeriodicUptimeAndMetrics);
#if !USE_RAM_EEPROM && defined(ODOMETRY_TEST_HAS_AVR_EEPROM)
	RunTest("EEPROM journal starts empty", TestEepromJournalStartsEmpty);
	RunTest("EEPROM journal saves and loads typed snapshot", TestEepromJournalLoadsTypedSnapshot);
	RunTest("EEPROM journal recovers previous committed snapshot", TestEepromJournalRecoversPreviousCommittedSnapshot);
	RunTest("EEPROM journal rotates snapshots across slots", TestEepromJournalRotatesSnapshotsAcrossSlots);
#endif
#if !USE_RAM_EEPROM && defined(ODOMETRY_TEST_HAS_MAPLE_FLASH)
	RunTest("Maple flash journal starts empty", TestMapleFlashJournalStartsEmpty);
	RunTest("Maple flash journal saves and loads typed snapshot", TestMapleFlashJournalLoadsTypedSnapshot);
	RunTest("Maple flash journal recovers previous committed snapshot", TestMapleFlashJournalRecoversPreviousSnapshot);
	RunTest("Maple flash journal rotates across pages", TestMapleFlashJournalRotatesAcrossPages);
#endif
	RunTest("manager reports failed typed writes", TestManagerReportsWriteFailure);
	RunTest("manager reports async write failures", TestManagerReportsAsyncWriteFailure);

	if (FailedChecks == 0)
	{
		Serial.println(F("RESULT: PASS"));
	}
	else
	{
		Serial.println(F("RESULT: FAIL"));
	}
	Serial.print(F("Checks passed: "));
	Serial.println(PassedChecks);
	Serial.print(F("Checks failed: "));
	Serial.println(FailedChecks);
	Serial.print(F("Total elapsed: "));
	Serial.print(static_cast<uint32_t>(millis() - suiteStartMillis));
	Serial.println(F(" ms"));
	Serial.flush();
}

void loop()
{}
