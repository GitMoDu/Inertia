#include <Arduino.h>
#include <InertiaSmokeSignals.h>
#include <Components/SmokeSignals/OutputTask.h>

#ifndef SMOKE_SIGNALS_LED_PIN
#define SMOKE_SIGNALS_LED_PIN LED_BUILTIN
#endif

#ifndef SMOKE_SIGNALS_LED_ACTIVE_LOW
#define SMOKE_SIGNALS_LED_ACTIVE_LOW 0
#endif

using namespace Inertia::Components::SmokeSignals;

struct LedOutputDriver : Optical::IMonochromeDriver
{
	bool BeginOpticalOutput() override { return true; }

	bool WriteOpticalLevel(const bool high) override
	{
		digitalWrite(SMOKE_SIGNALS_LED_PIN, (high != (SMOKE_SIGNALS_LED_ACTIVE_LOW != 0)) ? HIGH : LOW);
		return true;
	}

	bool EndOpticalOutput() override { return WriteOpticalLevel(false); }
};

static TS::Scheduler Scheduler;
static LedOutputDriver Led;
static Optical::MonochromeOutput<16> Output(Led);
static OutputTask<decltype(Output)> Task(Scheduler, Output);
static const uint8_t Payload[] = { 'I', 'n', 'e', 'r', 't', 'i', 'a' };
static constexpr uint32_t PauseMillis = 3000UL;
static uint32_t LastCompletionMillis = 0;
static bool Enabled = true;

void setup()
{
	pinMode(SMOKE_SIGNALS_LED_PIN, OUTPUT);
	Led.EndOpticalOutput();
	Serial.begin(115200);
	LastCompletionMillis = millis();
	Serial.println(F("Repeating optical output begins in 3 seconds."));
}

void loop()
{
	const StateEnum previous = Task.GetState();
	Scheduler.execute();
	const StateEnum current = Task.GetState();
	if (previous != current && current == StateEnum::Completed)
	{
		LastCompletionMillis = millis();
	}
	else if (previous != current && current == StateEnum::Failed)
	{
		Serial.print(F("Output failed: "));
		Serial.println(static_cast<uint8_t>(Output.GetLastError()));
		Enabled = false;
	}
	if (Enabled && current != StateEnum::Active && current != StateEnum::Cancelling
		&& static_cast<uint32_t>(millis() - LastCompletionMillis) >= PauseMillis)
	{
		if (Task.Start(Payload, sizeof(Payload)) != StartResultEnum::Accepted)
		{
			Serial.print(F("Start failed: "));
			Serial.println(static_cast<uint8_t>(Task.GetLastError()));
			Enabled = false;
		}
	}
}
