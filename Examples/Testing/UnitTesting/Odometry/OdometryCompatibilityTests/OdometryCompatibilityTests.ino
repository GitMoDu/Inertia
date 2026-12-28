#define _TASK_OO_CALLBACKS
#include <TScheduler.hpp>
#include <InertiaModel.h>
#include <InertiaDrivers.h>
#include "CompatibilityChecks.h"
#include "AvrCompileChecks.h"

using namespace OdometryCompatibilityTests;

uint8_t FailedChecks = 0;
uint8_t PassedChecks = 0;

void Report(const __FlashStringHelper* name, const bool passed)
{
	Serial.print(passed ? F("PASS: ") : F("FAIL: "));
	Serial.println(name);
	if (passed) { ++PassedChecks; }
	else { ++FailedChecks; }
}

void RunTest(const __FlashStringHelper* name, bool (*test)())
{
	Serial.print(F("RUN: "));
	Serial.println(name);
	Serial.flush();
	const uint32_t started = millis();
	const bool passed = test();
	Report(name, passed);
	Serial.print(F("  duration: "));
	Serial.print(static_cast<uint32_t>(millis() - started));
	Serial.println(F(" ms"));
}

void setup()
{
	Serial.begin(115200);
	delay(2000);
	Serial.println(F("Odometry compatibility tests - RAM only; no device EEPROM writes"));
	RunTest(F("erased and damaged journals differ"), EmptyAndDamagedAreDifferent);
	RunTest(F("fresh boot initializes once; reboot preserves metrics"), FreshBootAndReboot);
	RunTest(F("v1 -> v2 -> v3 migration, boot save and reboot"), MigrationAndReboot);
	RunTest(F("future version stops boot; no fallback or writes"), UnsupportedVersionDoesNotFallBack);
	RunTest(F("unregistered history stops boot without writes"), UnregisteredHistoryStopsBoot);
	RunTest(F("unavailable read stops boot without writes"), UnavailableReadStopsBoot);
	RunTest(F("invalid envelopes and checksums stop boot"), InvalidEnvelopesAndChecksums);
	RunTest(F("unrecoverable journal damage stops boot"), DamagedJournalStopsBoot);
	RunTest(F("failed migration stops boot without writes"), MigrationFailureStopsBoot);
	RunTest(F("damaged newest slot recovers previous snapshot"), CorruptNewestRecoversPrevious);
	RunTest(F("single-bit journal corruption and damaged history"), CorruptionAcrossJournalSlots);
	RunTest(F("migration power cut at every byte, including rotated slots"), InterruptedMigrationAtEveryByte);
	RunTest(F("torn EEPROM writes recover old or committed snapshot"), TornMigrationWritesRecover);
	RunTest(F("interrupted first save is not fresh storage"), InterruptedFirstSaveIsNotEmpty);
	RunTest(F("async migration write failure preserves old record"), FailedAsyncMigrationKeepsOldRecord);
	Serial.print(F("Checks passed: "));
	Serial.println(PassedChecks);
	Serial.print(F("Checks failed: "));
	Serial.println(FailedChecks);
	Serial.println(FailedChecks == 0 ? F("RESULT: PASS") : F("RESULT: FAIL"));
	Serial.flush();
}

void loop() {}
