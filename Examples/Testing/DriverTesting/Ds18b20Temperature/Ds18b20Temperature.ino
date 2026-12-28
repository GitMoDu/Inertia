#include <InertiaDrivers.h>
#include "Checks.h"
#include "UartChecks.h"

// Maple now uses Serial1; set to zero to restore the pin-27 bitbang test.
#if defined(ARDUINO_ARCH_STM32F1)
#define DS18B20_USE_UART 1
#else
#define DS18B20_USE_UART 0
#endif
#if defined(ARDUINO_ARCH_AVR)
static constexpr uint8_t DataPin = 3;
#else
static constexpr uint8_t DataPin = 27;
#endif
static constexpr uint32_t SerialBaud = 115200;
static constexpr uint32_t SamplingPeriodMillis = 3000;

using BusError = Inertia::Components::HardwareInterface::OneWire::Error;
using Status = Inertia::Components::HardwareInterface::OneWire::Status;
#if DS18B20_USE_UART
using TransportType = Inertia::Drivers::HardwareInterface::OneWire::UartDriver<HardwareSerial>;
TransportType Bus(Serial1);
TransportType& Transport = Bus;
#else
using BusType = Inertia::Drivers::HardwareInterface::OneWire::BitBangDriver<DataPin>;
using TransportType = Inertia::Components::HardwareInterface::OneWire::SynchronousAdapter<BusType>;
BusType Bus;
TransportType Transport(Bus);
#endif
using Sensor = Inertia::Drivers::Temperature::Ds18b20::Driver<TransportType>;
using SensorError = Inertia::Drivers::Temperature::Ds18b20::Error;
static_assert(SamplingPeriodMillis >= Sensor::ConversionMillis, "Sampling period must allow a full conversion.");

Sensor TemperatureSensor(Transport);
uint32_t LastConversionStart = 0;
bool Started = false;
bool Pending = false;
bool BusStarted = false;
bool ChecksReported = false;
uint32_t MaxStepMicros = 0;
uint32_t PendingLoopCount = 0;

void ReportCheck(const __FlashStringHelper* name, bool success)
{
	Serial.print(success ? F("PASS ") : F("FAIL "));
	Serial.println(name);
}

void PrintBusError()
{
	Serial.print(F("OneWire error: "));
	switch (Bus.GetError())
	{
	case BusError::None: Serial.println(F("none")); break;
	case BusError::NotStarted: Serial.println(F("not started")); break;
	case BusError::InvalidPin: Serial.println(F("invalid pin")); break;
	case BusError::NoPresence: Serial.println(F("no presence")); break;
	case BusError::StuckLow: Serial.println(F("stuck low (check wiring and pull-up)")); break;
	case BusError::Busy: Serial.println(F("busy")); break;
	case BusError::Timeout: Serial.println(F("echo timeout (check diode orientation)")); break;
	case BusError::UnexpectedEcho: Serial.println(F("unexpected echo")); break;
	case BusError::InvalidOperation: Serial.println(F("invalid operation")); break;
	case BusError::Cancelled: Serial.println(F("cancelled")); break;
	default: Serial.println(F("unknown")); break;
	}
}

void PrintError(SensorError error)
{
	Serial.print(F("DS18B20 error: "));
	switch (error)
	{
	case SensorError::None: Serial.println(F("none")); break;
	case SensorError::NoPresence: Serial.println(F("no presence (check wiring and pull-up)")); break;
	case SensorError::NotReady: Serial.println(F("conversion not ready")); break;
	case SensorError::Checksum: Serial.println(F("scratchpad CRC")); break;
	case SensorError::InvalidReading: Serial.println(F("invalid configuration or temperature")); break;
	case SensorError::Transport: Serial.println(F("bus transfer failed")); break;
	case SensorError::Busy: Serial.println(F("busy")); break;
	case SensorError::Timeout: Serial.println(F("acquisition timeout")); break;
	case SensorError::Cancelled: Serial.println(F("cancelled")); break;
	case SensorError::InvalidConfiguration: Serial.println(F("invalid sampling configuration")); break;
	default: Serial.println(F("unknown")); break;
	}
	if (Bus.GetError() != BusError::None) PrintBusError();
}

void PrintTemperature(int16_t raw)
{
	const int32_t magnitude = raw < 0 ? -static_cast<int32_t>(raw) : raw;
	const uint16_t fraction = static_cast<uint16_t>((magnitude % 16) * 625);
	Serial.print(F("Temperature: "));
	if (raw < 0) Serial.print('-');
	Serial.print(magnitude / 16);
	Serial.print('.');
	if (fraction < 1000) Serial.print('0');
	if (fraction < 100) Serial.print('0');
	if (fraction < 10) Serial.print('0');
	Serial.print(fraction);
	Serial.print(F(" C (raw sixteenths: "));
	Serial.print(raw);
	Serial.println(')');
}

void setup()
{
	Serial.begin(SerialBaud);
	BusStarted = Bus.Start();
	if (!BusStarted) PrintBusError();
}

void loop()
{
	const uint32_t now = millis();
	if (!BusStarted)
	{
		if (static_cast<uint32_t>(now - LastConversionStart) < SamplingPeriodMillis) return;
		LastConversionStart = now;
		BusStarted = Bus.Start();
		if (!BusStarted) { PrintBusError(); return; }
	}
	if (!ChecksReported && Serial && !Pending)
	{
		ReportCheck(F("signed decoding and resolutions"), Ds18b20Checks::Decoding());
		ReportCheck(F("CRC, configuration and range rejection"), Ds18b20Checks::Rejections());
		ReportCheck(F("transport failures and not-ready retry"), Ds18b20Checks::Failures());
		ReportCheck(F("delayed completion, deadlines and rollover"), Ds18b20Checks::Deadlines());
		ReportCheck(F("UART software blanking and recovery"), UartChecks::Check());
#if !DS18B20_USE_UART
		ReportCheck(F("native presence and interrupt restoration"), Ds18b20Checks::NativeBus(Bus));
#endif
		ChecksReported = true;
	}
	if (Pending)
	{
		const uint32_t start = micros();
		TemperatureSensor.Step(now, start);
		const uint32_t elapsed = static_cast<uint32_t>(micros() - start);
		if (elapsed > MaxStepMicros) MaxStepMicros = elapsed;
		++PendingLoopCount;
		if (TemperatureSensor.GetStatus() != Status::Pending)
		{
			int16_t raw = 0;
			if (TemperatureSensor.Read(raw)) PrintTemperature(raw);
			else PrintError(TemperatureSensor.GetError());
			Serial.print(F("Max step us: "));
			Serial.print(MaxStepMicros);
			Serial.print(F("; pending loops: "));
			Serial.println(PendingLoopCount);
			Pending = false;
		}
	}

	if (!Pending && (!Started || static_cast<uint32_t>(now - LastConversionStart) >= SamplingPeriodMillis))
	{
		Started = true;
		MaxStepMicros = PendingLoopCount = 0;
		Pending = TemperatureSensor.BeginConversion(micros());
		LastConversionStart = millis();
		if (!Pending) PrintError(TemperatureSensor.GetError());
	}
}
