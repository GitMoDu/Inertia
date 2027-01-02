#ifndef _DS18B20_UART_CHECKS_h
#define _DS18B20_UART_CHECKS_h
#include <Drivers/HardwareInterface/OneWire/UartDriver.h>

namespace UartChecks
{
	using Operation = Inertia::Components::HardwareInterface::OneWire::Operation;
	using Status = Inertia::Components::HardwareInterface::OneWire::Status;
	using Error = Inertia::Components::HardwareInterface::OneWire::Error;
	template<typename TimingType>
	struct SerialFakeFor
	{
		uint32_t Now = 0;
		uint32_t SentAt = 0;
		uint32_t ReceivedAt = 0;
		uint32_t Baud = 0;
		uint8_t Writes[16]{};
		uint8_t WriteCount = 0;
		uint8_t Echo = 0;
		uint8_t ResetEcho = 0xe0;
		uint8_t Reply = 0xa5;
		bool InFlight = false;
		bool MissingEcho = false;
		bool ReadMode = false;
		bool Extra = false;
		bool Unsafe = false;
		bool ZeroWrite = false;

		void begin(uint32_t baud)
		{
			if (InFlight || (Baud == 9600 && static_cast<uint32_t>(Now - ReceivedAt) < TimingType::ResetGuardMicros)) Unsafe = true;
			Baud = baud;
		}
		size_t write(uint8_t value)
		{
			if (ZeroWrite) return 0;
			if (InFlight || WriteCount >= 16 || (WriteCount && static_cast<uint32_t>(Now - ReceivedAt) < TimingType::DataGuardMicros))
			{ Unsafe = true; return 0; }
			Writes[WriteCount] = value;
			Echo = Baud == 9600 ? ResetEcho : ReadMode ? ((Reply & (1U << WriteCount)) ? 0xff : 0xfe) : value;
			++WriteCount;
			SentAt = Now;
			InFlight = true;
			return 1;
		}
		int available() const
		{
			return !MissingEcho && InFlight && static_cast<uint32_t>(Now - SentAt) >= (Baud == 9600 ? 1000U : 80U);
		}
		int read()
		{
			if (!available()) return -1;
			ReceivedAt = Now;
			if (!Extra) InFlight = false;
			return Echo;
		}
	};
	template<typename BusType, typename SerialType>
	inline void Drive(BusType& bus, SerialType& serial, uint32_t start = 0)
	{
		for (uint32_t elapsed = 0; elapsed <= 21000 && bus.GetStatus() == Status::Pending; elapsed += 10)
		{
			serial.Now = start + elapsed;
			bus.Step(serial.Now);
		}
	}

	template<typename TimingType>
	bool CheckProfile()
	{
		using SerialFake = SerialFakeFor<TimingType>;
		using Bus = Inertia::Drivers::HardwareInterface::OneWire::UartDriver<SerialFake, TimingType>;
		{
			SerialFake serial;
			Bus bus(serial);
			if (bus.Begin(Operation::Reset, 0, 0) || bus.GetError() != Error::NotStarted) return false;
			if (!bus.Start() || !bus.Begin(Operation::Reset, 0, 0)) return false;
			Inertia::Components::Lifecycle::ILifecycleDriver& lifecycle = bus;
			if (!lifecycle.Start() || bus.GetStatus() != Status::Pending || serial.WriteCount) return false;
			if (bus.Begin(Operation::ReadByte, 0, 0) || bus.GetError() != Error::Busy) return false;
			Drive(bus, serial);
			if (bus.GetStatus() != Status::Complete || bus.GetError() != Error::None || serial.Unsafe
				|| serial.WriteCount != 1 || serial.Writes[0] != 0xf0 || serial.Baud != 115200) return false;
		}
		for (uint8_t reading = 0; reading < 2; ++reading)
		{
			SerialFake serial;
			serial.ReadMode = reading != 0;
			Bus bus(serial);
			if (!bus.Start() || !bus.Begin(reading ? Operation::ReadByte : Operation::WriteByte, 0xa5, 0)) return false;
			Drive(bus, serial);
			if (bus.GetStatus() != Status::Complete || serial.Unsafe || serial.WriteCount != 8) return false;
			for (uint8_t bit = 0; bit < 8; ++bit)
				if (serial.Writes[bit] != (reading || (0xa5 & (1U << bit)) ? 0xff : 0)) return false;
			if (reading && bus.GetResult() != 0xa5) return false;
		}
		for (uint8_t failure = 0; failure < 6; ++failure)
		{
			SerialFake serial;
			if (failure == 0) serial.ResetEcho = 0xf0;
			if (failure == 1) serial.ResetEcho = 0;
			if (failure == 2) serial.MissingEcho = true;
			if (failure == 3) serial.Extra = true;
			if (failure == 4) serial.ZeroWrite = true;
			if (failure == 5) serial.ResetEcho = 0xf1;
			Bus bus(serial);
			if (!bus.Start() || !bus.Begin(Operation::Reset, 0, 0)) return false;
			Drive(bus, serial);
			const Error expected = failure == 0 ? Error::NoPresence : failure == 1 ? Error::StuckLow
				: failure == 3 || failure == 5 ? Error::UnexpectedEcho : Error::Timeout;
			if (bus.GetStatus() != Status::Failed || bus.GetError() != expected) return false;
		}
		{
			SerialFake serial;
			Bus bus(serial);
			if (!bus.Start() || !bus.Begin(Operation::ReadBit, 0, 0xfffffff0UL)) return false;
			Drive(bus, serial, 0xfffffff0UL);
			if (bus.GetStatus() != Status::Complete || bus.GetResult() != 1 || serial.Unsafe) return false;
			bus.Cancel();
			if (bus.GetError() != Error::Cancelled) return false;
			serial.WriteCount = 0;
			if (!bus.Begin(Operation::Reset, 0, serial.Now)) return false;
			Drive(bus, serial, serial.Now);
			if (bus.GetStatus() != Status::Complete || serial.Unsafe) return false;
		}
		{
			SerialFake serial;
			Bus bus(serial);
			if (!bus.Start() || !bus.Begin(Operation::Reset, 0, 0)) return false;
			serial.Now = 2000;
			bus.Step(serial.Now);
			if (!serial.InFlight) return false;
			bus.Cancel();
			bus.Stop();
			if (!bus.Start() || serial.Unsafe || !bus.Begin(Operation::Reset, 0, 2000)) return false;
			Drive(bus, serial, 2000);
			if (bus.GetStatus() != Status::Complete || serial.Unsafe || serial.WriteCount != 2) return false;
		}
		{
			SerialFake serial;
			serial.ReadMode = true;
			Bus bus(serial);
			if (!bus.Start() || !bus.Begin(Operation::WriteBit, 0, 0)) return false;
			Drive(bus, serial);
			if (bus.GetStatus() != Status::Failed || bus.GetError() != Error::UnexpectedEcho) return false;
		}
		{
			struct Capture : Inertia::Model::ILogListener
			{
				uint8_t Count = 0;
				Inertia::Model::LogEntryStruct Last{};
				void OnLog(const Inertia::Model::LogEntryStruct& entry) final { ++Count; Last = entry; }
			} logs;
			SerialFake serial;
			Bus bus(serial);
			bus.LogListener = &logs;
			bus.InstanceId = 3;
			if (!bus.Start() || !bus.Begin(Operation::Reset, 0, 0)) return false;
			bus.Step(0);
			if (logs.Count) return false;
			if (bus.Begin(Operation::ReadBit, 0, 0) || bus.Begin(Operation::ReadBit, 0, 0) || logs.Count != 1
				|| logs.Last.Tag != Inertia::Components::HardwareInterface::OneWire::LOG_TAG || logs.Last.Instance != 3
				|| logs.Last.Type != Inertia::Model::LogTypeEnum::Error || logs.Last.Code != static_cast<uint8_t>(Error::Busy)
				|| logs.Last.Value != static_cast<uint8_t>(Operation::Reset)) return false;
			Drive(bus, serial);
			if (logs.Count != 1 || bus.GetStatus() != Status::Complete) return false;
			if (!bus.Begin(Operation::ReadBit, 0, serial.Now)) return false;
			bus.Cancel();
			bus.Cancel();
			if (logs.Count != 2 || logs.Last.Type != Inertia::Model::LogTypeEnum::Info
				|| logs.Last.Code != static_cast<uint8_t>(Error::Cancelled) || logs.Last.Value != static_cast<uint8_t>(Operation::ReadBit)) return false;
		}
		return true;
	}

	inline bool Check()
	{
		using namespace Inertia::Drivers::HardwareInterface::OneWire;
		static_assert(Timing::Avr16MHz::DataGuardMicros == 18, "Preserve tested 16 MHz guard.");
		static_assert(Timing::Avr8MHz::DataGuardMicros >= 26, "8 MHz guard includes micros quantization.");
		static_assert(Timing::Avr8MHz::ResetGuardMicros >= 217, "8 MHz reset guard includes micros quantization.");
#if defined(ARDUINO_ARCH_AVR) && F_CPU == 8000000UL
		static_assert(Timing::Default::DataGuardMicros == 26, "Select the 8 MHz profile automatically.");
#elif defined(ARDUINO_ARCH_AVR) && F_CPU == 16000000UL
		static_assert(Timing::Default::DataGuardMicros == 18, "Select the 16 MHz profile automatically.");
#endif
		return CheckProfile<Timing::Standard>() && CheckProfile<Timing::Avr16MHz>() && CheckProfile<Timing::Avr8MHz>();
	}
}
#endif
