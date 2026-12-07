#include <Arduino.h>
#include <InertiaOpticalOutput.h>

// Minimal standalone 1-lane OpticalOutput v1 transmitter using a single LED pin
// (defaults to LED_BUILTIN) with zero IntegerRay or LED-strip library dependencies.

#ifndef OPTICAL_LED_PIN
#define OPTICAL_LED_PIN LED_BUILTIN
#endif

// Set to 1 if the indicator LED is wired active-low (e.g. some ESP/STM32 boards).
#ifndef OPTICAL_LED_ACTIVE_LOW
#define OPTICAL_LED_ACTIVE_LOW 0
#endif

// Set to 1 to drive a PWM-capable pin with distinct nonzero LOW / HIGH brightness levels;
// 0 uses digitalWrite (OFF for LOW, ON for HIGH) which works on LED_BUILTIN on every board.
#ifndef OPTICAL_LED_USE_PWM
#define OPTICAL_LED_USE_PWM 0
#endif

static constexpr uint8_t PwmLowLevel = 20;
static constexpr uint8_t PwmHighLevel = 220;
static constexpr uint32_t BootWaitMillis = 500UL;
static constexpr uint32_t RepeatPauseMillis = 1000UL;

using namespace Inertia::Components::OpticalOutput;

static MonochromeTransmitter<16> Transmitter;
static bool RepeatEnabled = true;
static bool BootPending = true;
static uint32_t WaitStartMillis = 0;

static void DriveLed(const bool active, const bool high)
{
#if OPTICAL_LED_USE_PWM
	const uint8_t level = active ? (high ? PwmHighLevel : PwmLowLevel) : 0;
	analogWrite(OPTICAL_LED_PIN, OPTICAL_LED_ACTIVE_LOW ? static_cast<uint8_t>(255 - level) : level);
#else
	const bool lit = active && high;
	digitalWrite(OPTICAL_LED_PIN, (lit ^ (OPTICAL_LED_ACTIVE_LOW != 0)) ? HIGH : LOW);
#endif
}

static void PrintHelp()
{
	Serial.println(F("Commands: s=start repeating, c=steady alignment, x=stop/off, ?=help"));
}

static bool RunOneBurst()
{
	static const uint8_t payload[] = { 'I', 'n', 'e', 'r', 't', 'i', 'a', ' ', 'v', '1' };
	const ErrorEnum err = Transmitter.Start(payload, sizeof(payload));
	if (err != ErrorEnum::None)
	{
		Serial.print(F("ERROR start failed: "));
		Serial.println(static_cast<uint8_t>(err));
		DriveLed(false, false);
		return false;
	}

	Serial.print(F("Burst start (v1 mono-1, nominal ms="));
	Serial.print(static_cast<uint32_t>(Transmitter.GetNominalDurationMicros() / 1000UL));
	Serial.println(F(")"));

	while (Transmitter.IsActive())
	{
		if (Serial.available() > 0)
		{
			const int ch = Serial.read();
			if (ch == 'x' || ch == 'c')
			{
				Transmitter.Cancel();
				RepeatEnabled = false;
				DriveLed(ch == 'c', ch == 'c');
				Serial.println(ch == 'c' ? F("Cancelled -> steady alignment") : F("Cancelled -> off"));
				return false;
			}
		}
		Transmitter.Step(micros());
		if (Transmitter.IsActive())
		{
			DriveLed(true, Transmitter.IsHigh());
		}
	}

	DriveLed(false, false);
	if (Transmitter.IsComplete())
	{
		Serial.println(F("Burst complete."));
		return true;
	}
	Serial.print(F("ERROR burst aborted: "));
	Serial.println(static_cast<uint8_t>(Transmitter.GetLastError()));
	RepeatEnabled = false;
	return false;
}

void setup()
{
	pinMode(OPTICAL_LED_PIN, OUTPUT);
	DriveLed(false, false);
	Serial.begin(115200);
	Serial.println(F("Inertia standalone 1-lane OpticalOutput v1 LED transmitter"));
	PrintHelp();
	WaitStartMillis = millis();
}

void loop()
{
	while (Serial.available() > 0)
	{
		const int ch = Serial.read();
		if (ch == 's')
		{
			BootPending = false;
			RepeatEnabled = true;
			RunOneBurst();
			WaitStartMillis = millis();
		}
		else if (ch == 'c')
		{
			BootPending = false;
			RepeatEnabled = false;
			DriveLed(true, true);
			Serial.println(F("Alignment steady; send s when ready."));
		}
		else if (ch == 'x')
		{
			BootPending = false;
			RepeatEnabled = false;
			DriveLed(false, false);
			Serial.println(F("Stopped; LED off."));
		}
		else if (ch == '?')
		{
			PrintHelp();
		}
	}

	if (RepeatEnabled)
	{
		const uint32_t delayMs = BootPending ? BootWaitMillis : RepeatPauseMillis;
		if (static_cast<uint32_t>(millis() - WaitStartMillis) >= delayMs)
		{
			BootPending = false;
			RunOneBurst();
			WaitStartMillis = millis();
		}
	}
}
