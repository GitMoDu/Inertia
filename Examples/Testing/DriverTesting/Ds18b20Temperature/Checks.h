#ifndef _DS18B20_TEMPERATURE_CHECKS_h
#define _DS18B20_TEMPERATURE_CHECKS_h

#include <Drivers/Temperature/DS18B20/Driver.h>
#include <Drivers/HardwareInterface/OneWire/BitBangDriver.h>

namespace Ds18b20Checks
{
	struct FakeBus
	{
		uint8_t Scratchpad[9]{};
		uint8_t Commands[4]{};
		uint8_t WriteCount = 0;
		uint8_t ReadCount = 0;
		uint16_t BitReadCount = 0;
		uint8_t FailWrite = 255;
		uint8_t FailRead = 255;
		uint8_t Ready = 1;
		bool Presence = true;
		bool BitSuccess = true;
		Inertia::Components::HardwareInterface::OneWire::SynchronousAdapter<FakeBus> Adapter;
		FakeBus() : Adapter(*this) {}
		bool Begin(Inertia::Components::HardwareInterface::OneWire::Operation operation, uint8_t value, uint32_t now)
		{ return Adapter.Begin(operation, value, now); }
		void Step(uint32_t now) { Adapter.Step(now); }
		void Cancel() { Adapter.Cancel(); }
		Inertia::Components::HardwareInterface::OneWire::Status GetStatus() const { return Adapter.GetStatus(); }
		uint8_t GetResult() const { return Adapter.GetResult(); }
		Inertia::Components::HardwareInterface::OneWire::Error GetError() const
		{ return Presence ? Inertia::Components::HardwareInterface::OneWire::Error::UnexpectedEcho : Inertia::Components::HardwareInterface::OneWire::Error::NoPresence; }
		bool WriteBit(uint8_t) { return BitSuccess; }

		bool Reset() { return Presence; }
		bool Write(uint8_t value)
		{
			if (WriteCount == FailWrite || WriteCount >= 4) return false;
			Commands[WriteCount++] = value;
			return true;
		}
		bool Read(uint8_t& out)
		{
			if (ReadCount == FailRead || ReadCount >= 9) return false;
			out = Scratchpad[ReadCount++];
			return true;
		}
		bool ReadBit(uint8_t& out)
		{
			++BitReadCount;
			if (!BitSuccess) return false;
			out = Ready;
			return true;
		}
		void SetReading(int16_t raw, uint8_t config = 0x7f)
		{
			Scratchpad[0] = static_cast<uint8_t>(raw);
			Scratchpad[1] = static_cast<uint8_t>(static_cast<uint16_t>(raw) >> 8);
			Scratchpad[4] = config;
			uint8_t crc = 0;
			for (uint8_t i = 0; i < 8; ++i)
			{
				uint8_t value = Scratchpad[i];
				for (uint8_t bit = 0; bit < 8; ++bit)
				{
					const bool mix = ((crc ^ value) & 1) != 0;
					crc >>= 1;
					if (mix) crc ^= 0x8c;
					value >>= 1;
				}
			}
			Scratchpad[8] = crc;
		}
	};

	using Sensor = Inertia::Drivers::Temperature::Ds18b20::Driver<FakeBus>;
	using SensorError = Inertia::Drivers::Temperature::Ds18b20::Error;

	inline bool Finish(Sensor& sensor)
	{
		using Status = Inertia::Components::HardwareInterface::OneWire::Status;
		for (uint32_t now = 0; now < 1200 && sensor.GetStatus() == Status::Pending; ++now)
			sensor.Step(now, now * 1000);
		return sensor.GetStatus() == Status::Complete;
	}

	inline bool Decode(int16_t encoded, uint8_t config, int16_t expected)
	{
		FakeBus bus;
		bus.SetReading(encoded, config);
		Sensor sensor(bus);
		int16_t raw = 1234;
		return sensor.BeginConversion(0) && Finish(sensor) && sensor.Read(raw) && raw == expected
			&& sensor.GetError() == SensorError::None
			&& bus.WriteCount == 4 && bus.ReadCount == 9
			&& bus.Commands[0] == 0xcc && bus.Commands[1] == 0x44
			&& bus.Commands[2] == 0xcc && bus.Commands[3] == 0xbe;
	}

	struct LogCapture : Inertia::Model::ILogListener
	{
		uint16_t Count = 0;
		Inertia::Model::LogEntryStruct Last{};
		void OnLog(const Inertia::Model::LogEntryStruct& entry) final { ++Count; Last = entry; }
	};

	inline bool Standards()
	{
		using Status = Inertia::Components::HardwareInterface::OneWire::Status;
		using Data = Inertia::Model::timestamped_temperature_t;
		const int16_t readings[] = { 0, 1, 2, 3, -1, -2, -161, -880, 2000 };
		const uint16_t expected[] = { 27315, 27321, 27328, 27334, 27309, 27303, 26309, 21815, 39815 };
		for (uint8_t i = 0; i < sizeof(readings) / sizeof(readings[0]); ++i)
		{
			FakeBus bus;
			bus.SetReading(readings[i]);
			Sensor sensor(bus);
			LogCapture logs;
			sensor.LogListener = &logs;
			sensor.InstanceId = 7;
			Inertia::Components::Lifecycle::IPeriodicDriver& lifecycle = sensor;
			Inertia::Components::DataSource::IDataSource<Data>& source = sensor;
			Data out{ 1234, 5678 };
			if (source.GetData(out) || out.temperature != 1234 || out.timestamp != 5678) return false;
			if (!lifecycle.Start() || !sensor.BeginConversion(0) || !lifecycle.Start()) return false;
			uint32_t now = 0;
			for (; now < 1200 && sensor.GetStatus() == Status::Pending; ++now) sensor.Step(now, now * 1000);
			if (!source.GetData(out) || out.temperature != expected[i] || out.timestamp != (now - 1) * 1000 || logs.Count) return false;
			lifecycle.Stop();
			lifecycle.Step();
			if (source.GetData(out) || out.temperature != expected[i] || sensor.GetStatus() != Status::Idle) return false;
			bus.WriteCount = bus.ReadCount = 0;
			if (!lifecycle.Start()) return false;
			lifecycle.Step();
			if (sensor.GetStatus() != Status::Pending) return false;
			lifecycle.Stop();
			if (sensor.GetError() != SensorError::Cancelled || logs.Count != 1
				|| logs.Last.Tag != Inertia::Drivers::Temperature::Ds18b20::LOG_TAG || logs.Last.Instance != 7
				|| logs.Last.Type != Inertia::Model::LogTypeEnum::Info || logs.Last.Code != static_cast<uint8_t>(SensorError::Cancelled)) return false;
		}
		FakeBus bus;
		bus.Presence = false;
		Sensor sensor(bus);
		LogCapture logs;
		sensor.LogListener = &logs;
		sensor.InstanceId = 9;
		if (sensor.BeginConversion(0) || sensor.BeginConversion(0) || logs.Count != 1
			|| logs.Last.Tag != Inertia::Drivers::Temperature::Ds18b20::LOG_TAG || logs.Last.Instance != 9
			|| logs.Last.Code != static_cast<uint8_t>(SensorError::NoPresence)
			|| logs.Last.Value != static_cast<uint8_t>(Inertia::Components::HardwareInterface::OneWire::Error::NoPresence)
			|| logs.Last.Type != Inertia::Model::LogTypeEnum::Error) return false;
		bus.Presence = true;
		bus.SetReading(360);
		if (!sensor.BeginConversion(0) || !Finish(sensor) || logs.Count != 1) return false;
		bus.Presence = false;
		if (sensor.BeginConversion(0) || logs.Count != 2) return false;
		Sensor invalid(bus, 999);
		invalid.LogListener = &logs;
		return !invalid.Start() && invalid.GetError() == SensorError::InvalidConfiguration && logs.Count == 3;
	}

	inline bool Decoding()
	{
		FakeBus bus;
		const uint8_t known[9] = { 0x50, 0x05, 0x4b, 0x46, 0x7f, 0xff, 0x0c, 0x10, 0x1c };
		for (uint8_t i = 0; i < 9; ++i) bus.Scratchpad[i] = known[i];
		Sensor sensor(bus);
		int16_t raw = 0;
		if (!sensor.BeginConversion(0) || !Finish(sensor) || !sensor.Read(raw) || raw != 1360) return false;
		return Decode(0, 0x7f, 0) && Decode(-161, 0x7f, -161)
			&& Decode(-880, 0x7f, -880) && Decode(2000, 0x7f, 2000)
			&& Decode(367, 0x1f, 360) && Decode(367, 0x3f, 364)
			&& Decode(367, 0x5f, 366) && Decode(367, 0x7f, 367)
			&& Decode(-161, 0x1f, -168) && Standards();
	}

	inline bool Rejections()
	{
		for (uint8_t test = 0; test < 4; ++test)
		{
			FakeBus bus;
			bus.SetReading(test == 2 ? -881 : test == 3 ? 2001 : 360, test == 1 ? 0 : 0x7f);
			if (test == 0) bus.Scratchpad[8] ^= 1;
			Sensor sensor(bus);
			int16_t raw = 1234;
			if (!sensor.BeginConversion(0) || Finish(sensor) || sensor.Read(raw) || raw != 1234
				|| sensor.GetError() != (test == 0 ? SensorError::Checksum : SensorError::InvalidReading)) return false;
		}
		return true;
	}

	inline bool Failures()
	{
		for (uint8_t fail = 0; fail < 14; ++fail)
		{
			FakeBus bus;
			bus.SetReading(360);
			if (fail < 4) bus.FailWrite = fail;
			else if (fail < 13) bus.FailRead = fail - 4;
			else bus.BitSuccess = false;
			Sensor sensor(bus);
			int16_t raw = 1234;
			if (!sensor.BeginConversion(0) || Finish(sensor) || sensor.Read(raw) || raw != 1234
				|| sensor.GetError() != SensorError::Transport) return false;
		}
		FakeBus bus;
		bus.SetReading(360);
		Sensor sensor(bus);
		int16_t raw = 1234;
		if (sensor.Read(raw) || raw != 1234) return false;
		bus.Presence = false;
		if (sensor.BeginConversion(0) || sensor.GetError() != SensorError::NoPresence) return false;
		bus.Presence = true;
		if (!sensor.BeginConversion(0)) return false;
		if (sensor.BeginConversion(0) || sensor.GetError() != SensorError::Busy) return false;
		bus.Ready = 0;
		for (uint32_t now = 0; now < 800; ++now) sensor.Step(now, now * 1000);
		if (sensor.Read(raw) || raw != 1234) return false;
		bus.Ready = 1;
		for (uint32_t now = 800; now < 850; ++now) sensor.Step(now, now * 1000);
		if (!sensor.Read(raw) || raw != 360) return false;
		FakeBus timeout;
		timeout.Ready = 0;
		Sensor timed(timeout);
		if (!timed.BeginConversion(0) || Finish(timed) || timed.GetError() != SensorError::Timeout) return false;
		FakeBus cancelled;
		Sensor stopped(cancelled);
		if (!stopped.BeginConversion(0)) return false;
		stopped.Stop();
		return stopped.GetError() == SensorError::Cancelled && !stopped.Read(raw);
	}

	struct DelayedBus : FakeBus
	{
		uint8_t Remaining = 0;
		bool Stall = false;
		bool Begin(Inertia::Components::HardwareInterface::OneWire::Operation operation, uint8_t value, uint32_t now)
		{
			Remaining = 5;
			return FakeBus::Begin(operation, value, now);
		}
		void Step(uint32_t) { if (Remaining && !Stall) --Remaining; }
		Inertia::Components::HardwareInterface::OneWire::Status GetStatus() const
		{
			return Remaining ? Inertia::Components::HardwareInterface::OneWire::Status::Pending : FakeBus::GetStatus();
		}
	};

	inline bool Deadlines()
	{
		using Status = Inertia::Components::HardwareInterface::OneWire::Status;
		for (uint8_t rollover = 0; rollover < 2; ++rollover)
		{
			DelayedBus bus;
			bus.SetReading(-161);
			Inertia::Drivers::Temperature::Ds18b20::Driver<DelayedBus> sensor(bus);
			const uint32_t base = rollover ? 0xfffffff0UL : 0;
			if (!sensor.BeginConversion(base)) return false;
			int16_t raw = 1234;
			for (uint32_t elapsed = 0; elapsed < 764; ++elapsed)
			{
				sensor.Step(base + elapsed, base + elapsed * 1000);
				if (bus.BitReadCount || sensor.Read(raw) || raw != 1234) return false;
			}
			sensor.Step(base + 764, base + 764000UL);
			if (bus.BitReadCount != 1) return false;
			for (uint32_t elapsed = 765; elapsed < 900; ++elapsed)
				sensor.Step(base + elapsed, base + elapsed * 1000);
			if (sensor.GetStatus() != Status::Complete || !sensor.Read(raw) || raw != -161) return false;
		}
		// Conversion completes at 14 ms; a ready response at the 1000-ms deadline is too late.
		for (uint8_t rollover = 0; rollover < 2; ++rollover)
		{
			for (uint8_t pending = 0; pending < 2; ++pending)
			{
				DelayedBus late;
				late.SetReading(360);
				Inertia::Drivers::Temperature::Ds18b20::Driver<DelayedBus> timed(late);
				const uint32_t base = rollover ? 0xfffffff0UL : 0;
				if (!timed.BeginConversion(base)) return false;
				for (uint32_t elapsed = 0; elapsed < 765; ++elapsed) timed.Step(base + elapsed, base + elapsed * 1000);
				if (late.BitReadCount != 1) return false;
				late.Remaining = pending ? 1 : 0;
				late.Stall = true;
				timed.Step(base + 1014, base + 1014000UL);
				int16_t raw = 1234;
				if (timed.GetError() != SensorError::Timeout || timed.GetStatus() != Status::Failed
					|| timed.Read(raw) || raw != 1234 || late.ReadCount) return false;
			}
		}
		DelayedBus bus;
		bus.Stall = true;
		Inertia::Drivers::Temperature::Ds18b20::Driver<DelayedBus> sensor(bus);
		if (!sensor.BeginConversion(0)) return false;
		sensor.Step(25, 25000);
		return sensor.GetStatus() == Status::Failed && sensor.GetError() == SensorError::Timeout;
	}

	inline uint32_t InterruptState()
	{
#if defined(ARDUINO_ARCH_AVR)
		return SREG & 0x80;
#elif defined(STM32_CORE_VERSION)
		return __get_PRIMASK();
#else
		return __get_primask();
#endif
	}

	template<typename BusType>
	bool NativeBus(BusType& bus)
	{
		using Error = Inertia::Drivers::HardwareInterface::OneWire::Error;
		Inertia::Drivers::HardwareInterface::OneWire::BitBangDriver<255> invalid;
		LogCapture logs;
		invalid.LogListener = &logs;
		invalid.InstanceId = 4;
		if (invalid.Start() || invalid.Start() || invalid.GetError() != Error::InvalidPin || logs.Count != 1
			|| logs.Last.Tag != Inertia::Components::HardwareInterface::OneWire::LOG_TAG || logs.Last.Instance != 4
			|| logs.Last.Type != Inertia::Model::LogTypeEnum::Error || logs.Last.Code != 16 + static_cast<uint8_t>(Error::InvalidPin)) return false;
		Inertia::Components::Lifecycle::ILifecycleDriver& lifecycle = bus;
		if (!lifecycle.Start()) return false;
		BusType stopped;
		uint8_t out = 0xa5;
		if (stopped.Read(out) || out != 0xa5 || stopped.GetError() != Error::NotStarted) return false;
		const uint32_t state = InterruptState();
		bool success = bus.Reset();
		if (InterruptState() != state) return false;
		{
			Inertia::Drivers::HardwareInterface::OneWire::Detail::InterruptGuard guard;
			const uint32_t disabled = InterruptState();
			success = bus.Reset() && success;
			if (InterruptState() != disabled) return false;
		}
		if (!success || InterruptState() != state) return false;
		bus.Stop();
		if (bus.ReadBit(out) || out != 0xa5 || bus.GetError() != Error::NotStarted) return false;
		return bus.Start() && bus.Reset() && InterruptState() == state;
	}
}
#endif
