#include <Arduino.h>
#include <InertiaModel.h>
#include <InertiaDrivers.h>
#include <stdio.h>
#include "ClockChecks.h"
#include "TransportConfig.h"

static constexpr uint32_t MinDurationMillis = 60000UL;
static constexpr uint32_t MaxDurationMillis = 3600000UL;
static constexpr uint32_t ProgressPeriodMillis = 5000UL;
static constexpr size_t CommandCapacity = 80;

Transport Strip;
uint8_t Frame[static_cast<size_t>(LedCount) * ChannelCount]{};
char Command[CommandCapacity];
size_t CommandLength = 0;
bool CommandOverflow = false;
uint8_t FailedChecks = 0;
bool TransportReady = false;

void Report(const __FlashStringHelper* name, bool passed)
{
	Serial.print(passed ? F("PASS: ") : F("FAIL: "));
	Serial.println(name);
	if (!passed) ++FailedChecks;
}

void RunMeasurement(const uint32_t mode, const uint32_t duration, const uint32_t interval,
	const int32_t ppm, const uint32_t offset)
{
	Inertia::Components::DateTime::ArduinoMillisSource source;
	Inertia::Drivers::Light::LedStrip::FrameCompensatedClock<Inertia::Components::DateTime::ArduinoMillisSource> clock(source);
	if (!clock.SetRatePpm(ppm))
	{
		Serial.println(F("ERROR invalid rate"));
		return;
	}
	clock.SetMissedMicrosecondsPerFrame(offset);
	Serial.print(F("BEGIN\n"));
	Serial.flush();
	const uint32_t startRaw = millis();
	const uint32_t startClock = clock.Millis();
	uint32_t lastPush = micros() - interval;
	uint32_t lastProgress = 0;
	bool pushFailed = false;
	uint32_t elapsed;
	while ((elapsed = static_cast<uint32_t>(millis() - startRaw)) < duration)
	{
		if (elapsed - lastProgress >= ProgressPeriodMillis)
		{
			Serial.print(F("TICK "));
			Serial.print(elapsed);
			Serial.print(' ');
			Serial.println(clock.GetFrameCount());
			Serial.flush();
			lastProgress = elapsed;
		}
		if (mode == 1 && TransportIsReady(Strip)
			&& static_cast<uint32_t>(micros() - lastPush) >= interval)
		{
			lastPush = micros();
			if (!Strip.Push(Frame, sizeof(Frame)))
			{
				pushFailed = true;
				break;
			}
			clock.OnFramePushed();
		}
	}
	const uint32_t endRaw = millis();
	const uint32_t endClock = clock.Millis();
	Serial.print(F("END\n"));
	Serial.flush();
	if (pushFailed)
	{
		Serial.println(F("ERROR frame push failed"));
		return;
	}
	Serial.print(F("DATA "));
	Serial.print(mode);
	Serial.print(' ');
	Serial.print(duration);
	Serial.print(' ');
	Serial.print(interval);
	Serial.print(' ');
	Serial.print(ppm);
	Serial.print(' ');
	Serial.print(offset);
	Serial.print(' ');
	Serial.print(static_cast<uint32_t>(endRaw - startRaw));
	Serial.print(' ');
	Serial.print(static_cast<uint32_t>(endClock - startClock));
	Serial.print(' ');
	Serial.println(clock.GetFrameCount());
}

void ProcessCommand()
{
	if (strcmp(Command, "HELLO") == 0)
	{
		Serial.print(F("READY "));
		Serial.print(FailedChecks);
		Serial.print(' ');
		Serial.print(TransportReady ? 1 : 0);
		Serial.print(' ');
		Serial.print(static_cast<uint32_t>(F_CPU));
		Serial.print(' ');
		Serial.print(F(CLOCK_TEST_DRIVER_NAME));
		Serial.print(' ');
		Serial.print(LedCount);
		Serial.print(' ');
#if CLOCK_TEST_DRIVER == 4 || CLOCK_TEST_DRIVER == 5
		Serial.println(MOSI);
#else
		Serial.println(OutputPin);
#endif
		return;
	}
	unsigned long mode, duration, interval, offset;
	long ppm;
	char extra;
	if (sscanf(Command, "RUN %lu %lu %lu %ld %lu %c", &mode, &duration, &interval, &ppm, &offset, &extra) != 5
		|| mode > 1 || duration < MinDurationMillis || duration > MaxDurationMillis
		|| interval < 1000UL || interval > 1000000UL || ppm <= -1000000L || ppm > 1000000L
		|| offset > 1000000UL)
	{
		Serial.println(F("ERROR invalid command or parameters"));
		return;
	}
	if (FailedChecks != 0 || !TransportReady)
	{
		Serial.println(F("ERROR self-test or transport failed"));
		return;
	}
	RunMeasurement(mode, duration, interval, ppm, offset);
}

void setup()
{
	Serial.begin(115200);
	while (!Serial) {}
	Report(F("source and rollover"), CheckSourceAndRollover());
	Report(F("rate and fractional carry"), CheckRateAndRemainders());
	Report(F("rate changes and bounds"), CheckRateChangesAndBounds());
	Report(F("large elapsed interval"), CheckLargeElapsed());
	Report(F("external offsets"), CheckOffsets());
	Report(F("frame compensation"), CheckFrames());
	Report(F("frame transport and rollover"), CheckFrameTransport());
	Report(F("deferred initialization"), CheckDeferredInitialization());
	TransportReady = Strip.Start();
	Serial.println(FailedChecks == 0 ? F("RESULT: PASS") : F("RESULT: FAIL"));
	if (!TransportReady) Serial.println(F("ERROR transport start failed"));
	Serial.println(F("Send HELLO or use the calibration page."));
}

void loop()
{
	while (Serial.available())
	{
		const char input = static_cast<char>(Serial.read());
		if (input == '\r') continue;
		if (input == '\n')
		{
			if (CommandOverflow) Serial.println(F("ERROR command too long"));
			else
			{
				Command[CommandLength] = '\0';
				ProcessCommand();
			}
			CommandLength = 0;
			CommandOverflow = false;
		}
		else if (CommandLength < CommandCapacity - 1) Command[CommandLength++] = input;
		else CommandOverflow = true;
	}
}
