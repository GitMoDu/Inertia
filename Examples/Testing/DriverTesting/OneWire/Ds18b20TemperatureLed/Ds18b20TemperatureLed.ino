#include <InertiaDrivers.h>

// Set to 0 to test bitbang OneWire instead of UART OneWire.
#ifndef DS18B20_USE_UART
#define DS18B20_USE_UART 1
#endif

// Default UART port: Serial1 when available, otherwise Serial (e.g. Uno/Nano/Pro Mini).
#ifndef DS18B20_UART_SERIAL
#if defined(HAVE_HWSERIAL1) || !defined(ARDUINO_ARCH_AVR)
#define DS18B20_UART_SERIAL Serial1
#else
#define DS18B20_UART_SERIAL Serial
#endif
#endif

#ifndef DS18B20_DATA_PIN
#if defined(ARDUINO_ARCH_AVR)
#define DS18B20_DATA_PIN 3
#else
#define DS18B20_DATA_PIN 27
#endif
#endif

#ifndef DS18B20_LED_PIN
#define DS18B20_LED_PIN LED_BUILTIN
#endif

#ifndef DS18B20_LED_ACTIVE_LOW
#define DS18B20_LED_ACTIVE_LOW 0
#endif

static constexpr uint32_t SamplingPeriodMillis = 3000;
static constexpr uint16_t BlinkPeriodMillis = 3000;
static constexpr uint16_t BlinkSlotMillis = 400;
static constexpr uint16_t BlinkOnMillis = 150;

using Status = Inertia::Components::HardwareInterface::OneWire::Status;
using SensorError = Inertia::Drivers::Temperature::Ds18b20::Error;

#if DS18B20_USE_UART
using TransportType = Inertia::Drivers::HardwareInterface::OneWire::UartDriver<decltype(DS18B20_UART_SERIAL)>;
TransportType Bus(DS18B20_UART_SERIAL);
TransportType& Transport = Bus;
#else
using BusType = Inertia::Drivers::HardwareInterface::OneWire::BitBangDriver<DS18B20_DATA_PIN>;
using TransportType = Inertia::Components::HardwareInterface::OneWire::SynchronousAdapter<BusType>;
BusType Bus;
TransportType Transport(Bus);
#endif

using SensorType = Inertia::Drivers::Temperature::Ds18b20::Driver<TransportType>;
static_assert(SamplingPeriodMillis >= SensorType::ConversionMillis, "Sampling period must allow a full conversion.");

SensorType TemperatureSensor(Transport);

bool BusStarted = false;
bool Started = false;
bool Pending = false;
uint32_t LastAttemptMillis = 0;

// Blink code reported every BlinkPeriodMillis:
// 0 = waiting for first result
// 1 = valid temperature reading
// 2 = no sensor presence
// 3 = bus transport error (wiring, pull-up, diode, or echo failure)
// 4 = scratchpad CRC or invalid reading
// 5 = conversion timeout, not ready, or bus start failure
uint8_t StatusBlinks = 0;

void WriteLed(const bool on)
{
	digitalWrite(DS18B20_LED_PIN, (on != (DS18B20_LED_ACTIVE_LOW != 0)) ? HIGH : LOW);
}

uint8_t ErrorToBlinkCode(const SensorError error)
{
	switch (error)
	{
	case SensorError::NoPresence:
		return 2;
	case SensorError::Transport:
		return 3;
	case SensorError::Checksum:
	case SensorError::InvalidReading:
		return 4;
	default:
		return 5;
	}
}

void UpdateLed(const uint32_t nowMillis)
{
	if (StatusBlinks == 0)
	{
		WriteLed(false);
		return;
	}

	const uint16_t phase = static_cast<uint16_t>(nowMillis % BlinkPeriodMillis);
	const uint16_t activeWindow = static_cast<uint16_t>(StatusBlinks * BlinkSlotMillis);
	const bool on = phase < activeWindow && static_cast<uint16_t>(phase % BlinkSlotMillis) < BlinkOnMillis;
	WriteLed(on);
}

void setup()
{
	pinMode(DS18B20_LED_PIN, OUTPUT);
	WriteLed(false);

	BusStarted = Bus.Start();
	if (!BusStarted)
	{
		StatusBlinks = 5;
	}
}

void loop()
{
	const uint32_t nowMillis = millis();
	UpdateLed(nowMillis);

	if (!BusStarted)
	{
		if (static_cast<uint32_t>(nowMillis - LastAttemptMillis) < SamplingPeriodMillis) return;
		LastAttemptMillis = nowMillis;
		BusStarted = Bus.Start();
		if (!BusStarted)
		{
			StatusBlinks = 5;
			return;
		}
	}

	if (Pending)
	{
		TemperatureSensor.Step(nowMillis, micros());
		if (TemperatureSensor.GetStatus() != Status::Pending)
		{
			int16_t rawSixteenths = 0;
			if (TemperatureSensor.Read(rawSixteenths))
			{
				StatusBlinks = 1;
			}
			else
			{
				StatusBlinks = ErrorToBlinkCode(TemperatureSensor.GetError());
			}
			Pending = false;
		}
	}

	if (!Pending && (!Started || static_cast<uint32_t>(nowMillis - LastAttemptMillis) >= SamplingPeriodMillis))
	{
		Started = true;
		LastAttemptMillis = nowMillis;
		Pending = TemperatureSensor.BeginConversion(micros());
		if (!Pending)
		{
			StatusBlinks = ErrorToBlinkCode(TemperatureSensor.GetError());
		}
	}
}
