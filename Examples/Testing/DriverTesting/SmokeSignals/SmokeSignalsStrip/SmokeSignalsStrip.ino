#include <Arduino.h>
#include <InertiaSmokeSignals.h>
#include <Components/SmokeSignals/OutputTask.h>
#include <Drivers/Light/LedStrip/Sk6812/Avr/BitBangDriver.h>
#include <Components/SmokeSignals/Optical/ParallelStripAdapter.h>
#include "IdleDriver.h"

#if !defined(ARDUINO_AVR_UNO)
#error This example targets the Arduino Uno.
#endif

#ifndef SMOKE_SIGNALS_STRIP_PIN
#define SMOKE_SIGNALS_STRIP_PIN 12
#endif
#ifndef SMOKE_SIGNALS_STRIP_LED_COUNT
#define SMOKE_SIGNALS_STRIP_LED_COUNT 15
#endif
#ifndef SMOKE_SIGNALS_STRIP_RGBW
#define SMOKE_SIGNALS_STRIP_RGBW 1
#endif
#if SMOKE_SIGNALS_STRIP_RGBW != 0 && SMOKE_SIGNALS_STRIP_RGBW != 1
#error SMOKE_SIGNALS_STRIP_RGBW must be 0 or 1.
#endif
#ifndef SMOKE_SIGNALS_LANES
#define SMOKE_SIGNALS_LANES 4
#endif
#ifndef SMOKE_SIGNALS_COLOR_LANES
#define SMOKE_SIGNALS_COLOR_LANES 1
#endif
#if SMOKE_SIGNALS_COLOR_LANES != 0 && SMOKE_SIGNALS_COLOR_LANES != 1
#error SMOKE_SIGNALS_COLOR_LANES must be 0 or 1.
#endif
#ifndef SMOKE_SIGNALS_REGION_LEDS
#if SMOKE_SIGNALS_LANES == 1
#define SMOKE_SIGNALS_REGION_LEDS SMOKE_SIGNALS_STRIP_LED_COUNT
#else
#define SMOKE_SIGNALS_REGION_LEDS 2
#endif
#endif
#ifndef SMOKE_SIGNALS_GAP_LEDS
#define SMOKE_SIGNALS_GAP_LEDS 2
#endif

using namespace Inertia::Components::SmokeSignals;
namespace Strip = Inertia::Drivers::Light::LedStrip::Sk6812::Avr;
#if SMOKE_SIGNALS_STRIP_RGBW
using Transport = Strip::BitBangRgbwDriver<SMOKE_SIGNALS_STRIP_PIN, SMOKE_SIGNALS_STRIP_LED_COUNT>;
static constexpr uint8_t Channels = 4;
#else
using Transport = Strip::BitBangRgbDriver<SMOKE_SIGNALS_STRIP_PIN, SMOKE_SIGNALS_STRIP_LED_COUNT>;
static constexpr uint8_t Channels = 3;
#endif

static TS::Scheduler Scheduler;
static Transport LedTransport;
using AdapterType = Optical::ParallelStripAdapter<Transport, SMOKE_SIGNALS_STRIP_LED_COUNT,
	SMOKE_SIGNALS_REGION_LEDS, SMOKE_SIGNALS_GAP_LEDS, SMOKE_SIGNALS_LANES, Channels, 8, 35>;
static AdapterType Adapter(LedTransport);
static constexpr IdleLevelEnum IdleLevel = IdleLevelEnum::High;
static IdleDriver<AdapterType, SMOKE_SIGNALS_LANES, IdleLevel> Driver(Adapter);
static constexpr Optical::LaneModeEnum LaneMode = SMOKE_SIGNALS_COLOR_LANES
? Optical::LaneModeEnum::Rgb : Optical::LaneModeEnum::Monochrome;
static Optical::ParallelOutput<SMOKE_SIGNALS_LANES, 16, LaneMode> Output(Driver);
static OutputTask<decltype(Output)> Task(Scheduler, Output);
static const uint8_t Payload[] = { 'S', 'm', 'o', 'k', 'e', 'S', 'i', 'g', 'n', 'a', 'l', 's' };
static constexpr uint32_t PauseMillis = 500UL;
static uint32_t LastCompletionMillis = 0;
static bool Enabled = false;
static bool Ready = false;

void setup()
{
	Serial.begin(115200);
	if (!LedTransport.Start())
	{
		Serial.println(F("Strip initialization failed; reset after checking configuration."));
		return;
	}
	if (!Driver.StartSession())
	{
		Serial.println(F("Initial idle frame failed; reset after checking the strip."));
		if (Driver.HasSession() && !Driver.StopSession()) Serial.println(F("Black frame cleanup failed."));
		return;
	}
	Serial.println(F("SmokeSignals strip: starting in 3 seconds, then repeating."));
	Serial.println(IdleLevel == IdleLevelEnum::High ? F("Idle level: high") : F("Idle level: low"));
	Serial.print(F("Regions: "));
	Serial.print(SMOKE_SIGNALS_LANES);
	Serial.println(SMOKE_SIGNALS_COLOR_LANES ? F(" RGB") : F(" mono"));
	Serial.println(F("Expected payload: SmokeSignals; send x to stop, s to restart."));
	Ready = true;
	Enabled = true;
	LastCompletionMillis = millis();
}

void loop()
{
	while (Serial.available() > 0)
	{
		const int command = Serial.read();
		if (command == 'x')
		{
			Enabled = false;
			Task.Cancel();
		}
		else if (command == 's' && Output.GetState() != StateEnum::Active
			&& Output.GetState() != StateEnum::Cancelling)
		{
			if (Ready && !Output.HasCleanupFailed() && (Driver.HasSession() || Driver.StartSession()))
			{
				Enabled = true;
				LastCompletionMillis = millis() - PauseMillis;
			}
			else
			{
				Ready = false;
				Serial.println(F("Strip not ready; reset after checking configuration."));
			}
		}
	}

	const StateEnum previous = Task.GetState();
	Scheduler.execute();
	const StateEnum current = Task.GetState();
	if (current != previous && (current == StateEnum::Completed || current == StateEnum::Cancelled || current == StateEnum::Failed))
	{
		if (current == StateEnum::Failed)
		{
			Enabled = false;
			Serial.print(F("Output failed: "));
			Serial.print(static_cast<uint8_t>(Output.GetLastError()));
			Serial.print(F("; cleanup failed: "));
			Serial.println(Output.HasCleanupFailed() ? F("yes") : F("no"));
		}
		else if (current == StateEnum::Cancelled) Serial.println(F("Cancelled."));
		LastCompletionMillis = millis();
	}
	if (!Enabled && current != StateEnum::Active && current != StateEnum::Cancelling && Driver.HasSession())
	{
		if (!Driver.StopSession())
		{
			Ready = false;
			Serial.println(F("Black frame cleanup failed; reset after checking the strip."));
		}
		else Serial.println(F("Strip off."));
	}
	if (Enabled && current != StateEnum::Active && current != StateEnum::Cancelling
		&& static_cast<uint32_t>(millis() - LastCompletionMillis) >= PauseMillis)
	{
		const StartResultEnum result = Task.Start(Payload, sizeof(Payload));
		if (result != StartResultEnum::Accepted)
		{
			Enabled = false;
			Serial.print(F("Start failed: "));
			Serial.println(static_cast<uint8_t>(Output.GetLastError()));
		}
	}
}
