#include <Arduino.h>
#include <InertiaModel.h>
#include "ClockChecks.h"

#if defined(ARDUINO_ARCH_AVR)
static_assert(sizeof(Inertia::Components::Clock::ClockSnapshot) == 10, "AVR snapshot must remain compact");
static_assert(sizeof(Inertia::Components::Clock::ClockAccumulator) == 18, "AVR accumulator must remain compact");
#endif

void Report(const __FlashStringHelper* name, bool success)
{
	Serial.print(success ? F("PASS ") : F("FAIL "));
	Serial.println(name);
}

void setup()
{
	Serial.begin(115200);
	Report(F("snapshots"), ElapsedClockChecks::CheckSnapshots());
	Report(F("tick conversion"), ElapsedClockChecks::CheckConversion());
	Report(F("scalar reads"), ElapsedClockChecks::CheckScalarReads());
	Report(F("fine correction"), ElapsedClockChecks::CheckCorrection());
}

void loop() {}
