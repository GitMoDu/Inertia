#include <Arduino.h>
#include "CompactFieldStreamTests.h"
#include "CompactFieldStreamScenarios.h"
#include "CompactFieldStreamDemo.h"
#include "CompactFieldStreamSchemaTests.h"
#include "CompactFieldStreamErrorReportTests.h"

#ifndef CFS_TEST_PROFILE
#define CFS_TEST_PROFILE 3
#endif

#if CFS_TEST_PROFILE < 1 || CFS_TEST_PROFILE > 4
#error CFS_TEST_PROFILE must be 1 (codec), 2 (layouts), 3 (scenarios), or 4 (documents).
#endif

static bool PrintTestGroup(const __FlashStringHelper* name, bool (*run)()) {
	Serial.print(name);
	Serial.print(F(": "));
	Serial.flush();
	const bool passed = run();
	Serial.println(passed ? F("PASSED") : F("FAILED"));
	return passed;
}

void setup() {
	Serial.begin(115200);
	bool passed = true;
#if CFS_TEST_PROFILE == 1
	Serial.println(F("CompactFieldStream profile 1: codec"));
	passed &= PrintTestGroup(F("Codec semantics and exact bytes"), CompactFieldStreamTests::CodecSemantics);
	passed &= PrintTestGroup(F("Full-width identifiers and values"), CompactFieldStreamTests::FullWidthValues);
	passed &= PrintTestGroup(F("ULEB/SLEB boundaries"), CompactFieldStreamTests::NumericBoundaries);
	passed &= PrintTestGroup(F("Structure separators and siblings"), CompactFieldStreamTests::StructureTransitions);
	passed &= PrintTestGroup(F("Unknown numeric codes"), CompactFieldStreamTests::UnknownNumericCodes);
	passed &= PrintTestGroup(F("Non-minimal payloads and retry"), CompactFieldStreamTests::NonMinimalAndRetry);
	passed &= PrintTestGroup(F("Truncation, overflow, and structure errors"), CompactFieldStreamTests::DecoderErrors);
	passed &= PrintTestGroup(F("Atomic writes and state"), CompactFieldStreamTests::AtomicWritesAndState);
	passed &= PrintTestGroup(F("Fixed buffers"), CompactFieldStreamTests::FixedBuffers);
#elif CFS_TEST_PROFILE == 2
	Serial.println(F("CompactFieldStream profile 2: layouts and schema"));
	passed &= PrintTestGroup(F("Fixed numeric layouts"), CompactFieldStreamTests::FixedLayouts);
	passed &= PrintTestGroup(F("Text and byte arrays"), CompactFieldStreamTests::VariablePayloads);
	passed &= PrintTestGroup(F("Typed schema"), CompactFieldStreamSchemaTests::Run);
#elif CFS_TEST_PROFILE == 3
	Serial.println(F("CompactFieldStream profile 3: scenarios"));
	passed &= PrintTestGroup(F("Battery and flow scenario"), CompactFieldStreamScenarios::BatteryAndFlow);
	passed &= PrintTestGroup(F("Lamp snapshot scenario"), CompactFieldStreamScenarios::LampSnapshot);
	passed &= PrintTestGroup(F("Lamp odometry scenario"), CompactFieldStreamScenarios::LampOdometry);
	passed &= PrintTestGroup(F("Drone odometry scenario"), CompactFieldStreamScenarios::DroneOdometry);
	passed &= PrintTestGroup(F("Lamp boot error scenario"), CompactFieldStreamScenarios::LampBootError);
	passed &= PrintTestGroup(F("Drone boot errors scenario"), CompactFieldStreamScenarios::DroneBootErrors);
	passed &= PrintTestGroup(F("Configuration update scenario"), CompactFieldStreamScenarios::ConfigurationUpdate);
	passed &= PrintTestGroup(F("Vehicle log scenario"), CompactFieldStreamScenarios::VehicleLog);
	if (!CompactFieldStreamDemo::Run(Serial)) passed = false;
#elif CFS_TEST_PROFILE == 4
	Serial.println(F("CompactFieldStream profile 4: documents"));
	passed &= PrintTestGroup(F("LogEntries and ErrorReport"), CompactFieldStreamErrorReportTests::Run);
#endif
	Serial.println(passed ? F("Selected tests PASSED") : F("Selected tests FAILED"));
}

void loop() {}
