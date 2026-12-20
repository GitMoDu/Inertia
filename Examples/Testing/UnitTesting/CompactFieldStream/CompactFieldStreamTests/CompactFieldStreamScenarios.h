#ifndef COMPACT_FIELD_STREAM_SCENARIOS_H
#define COMPACT_FIELD_STREAM_SCENARIOS_H

#include <InertiaModel.h>
#include <string.h>

#if defined(ARDUINO_ARCH_AVR)
#include <avr\pgmspace.h>
#define CFS_SCENARIO_FLASH PROGMEM
#else
#define CFS_SCENARIO_FLASH
#endif

namespace CompactFieldStreamScenarios
{
	using namespace Inertia::Components::CompactFieldStream;
	using namespace Inertia::Components::CompactFieldStream::Vocabulary;

	inline bool LampSnapshot()
	{
		const uint8_t temperatureCode = static_cast<uint8_t>(NumericEnum::TemperatureCentiKelvin);
		uint8_t buffer[24]{};
		Encoder encoder(buffer, sizeof(buffer));
		if (encoder.WriteVersion(1) != ResultEnum::Success
			|| encoder.WriteMeta(MetaEnum::StructureBeginId, static_cast<uint64_t>(ConceptEnum::Device)) != ResultEnum::Success
			|| encoder.WriteMeta(MetaEnum::StructureBeginId, static_cast<uint64_t>(ConceptEnum::Motor)) != ResultEnum::Success
			|| encoder.WriteMeta(MetaEnum::StructureBegin) != ResultEnum::Success
			|| encoder.WriteUnsigned(static_cast<uint8_t>(NumericEnum::Index), 2) != ResultEnum::Success
			|| encoder.WriteUnsigned(temperatureCode, 29815) != ResultEnum::Success
			|| encoder.WriteMeta(MetaEnum::StructureEnd) != ResultEnum::Success
			|| encoder.WriteMeta(MetaEnum::StructureEnd) != ResultEnum::Success
			|| encoder.WriteMeta(MetaEnum::StructureEnd) != ResultEnum::Success
			|| encoder.Finish() != ResultEnum::Success) return false;

		const uint8_t expected[] = { 1, 3, 1, 3, 73, 0, 44, 2, 124, 0xf7, 0xe8, 1, 1, 1, 1 };
		if (encoder.GetSize() != sizeof(expected) || memcmp(buffer, expected, sizeof(expected)) != 0) return false;

		Decoder decoder(buffer, encoder.GetSize());
		uint64_t version = 0, temperature = 0, index = 0;
		if (decoder.ReadVersion(version) != ResultEnum::Success || version != 1) return false;
		EntryStruct entry{};
		if (decoder.Next(entry) != ResultEnum::Success || entry.Type != EntryTypeEnum::Meta
			|| entry.Code != static_cast<uint8_t>(MetaEnum::StructureBeginId) || entry.Parameter != static_cast<uint64_t>(ConceptEnum::Device)) return false;
		if (decoder.Next(entry) != ResultEnum::Success || entry.Type != EntryTypeEnum::Meta
			|| entry.Code != static_cast<uint8_t>(MetaEnum::StructureBeginId) || entry.Parameter != static_cast<uint64_t>(ConceptEnum::Motor)) return false;
		if (decoder.Next(entry) != ResultEnum::Success || entry.Type != EntryTypeEnum::Meta
			|| entry.Code != static_cast<uint8_t>(MetaEnum::StructureBegin)) return false;
		if (decoder.Next(entry) != ResultEnum::Success || entry.Code != static_cast<uint8_t>(NumericEnum::Index)
			|| Decoder::ReadUnsigned(entry, index) != ResultEnum::Success || index != 2) return false;
		if (decoder.Next(entry) != ResultEnum::Success || entry.Type != EntryTypeEnum::Numeric || entry.Code != temperatureCode
			|| Decoder::ReadUnsigned(entry, temperature) != ResultEnum::Success || temperature != 29815) return false;
		return decoder.Next(entry) == ResultEnum::Success && entry.Type == EntryTypeEnum::Meta
			&& entry.Code == static_cast<uint8_t>(MetaEnum::StructureEnd)
			&& decoder.Next(entry) == ResultEnum::Success && entry.Code == static_cast<uint8_t>(MetaEnum::StructureEnd)
			&& decoder.Next(entry) == ResultEnum::Success && entry.Code == static_cast<uint8_t>(MetaEnum::StructureEnd)
			&& decoder.Next(entry) == ResultEnum::End;
	}

	enum class ScenarioKind : uint8_t { Marker, Parameter, Unsigned, Signed };
	struct ScenarioEntry { ScenarioKind Kind; uint8_t Code; int32_t Value; };

	constexpr ScenarioEntry Marker(MetaEnum code) { return { ScenarioKind::Marker, static_cast<uint8_t>(code), 0 }; }
	constexpr ScenarioEntry Parameter(MetaEnum code, uint64_t value) { return { ScenarioKind::Parameter, static_cast<uint8_t>(code), static_cast<int32_t>(value) }; }
	constexpr ScenarioEntry Unsigned(uint8_t code, uint32_t value) { return { ScenarioKind::Unsigned, code, static_cast<int32_t>(value) }; }
	constexpr ScenarioEntry Signed(uint8_t code, int32_t value) { return { ScenarioKind::Signed, code, value }; }

	static constexpr uint8_t Counter = static_cast<uint8_t>(NumericEnum::Counter);
	static constexpr uint8_t UptimeSeconds = static_cast<uint8_t>(NumericEnum::DurationSeconds);
	static constexpr uint8_t Index = static_cast<uint8_t>(NumericEnum::Index);
	static constexpr uint8_t Temperature = static_cast<uint8_t>(NumericEnum::TemperatureCentiKelvin);
	static constexpr uint8_t ErrorCode = static_cast<uint8_t>(NumericEnum::Code);
	static constexpr uint8_t Enabled = static_cast<uint8_t>(NumericEnum::Bool);
	// Consumer codes (192..255) and consumer concepts (4096+) are local to these illustrative scenarios.
	static constexpr uint8_t OnTime = 200, RunTime = 201, Source = 202, Interval = 203;
	static constexpr uint8_t Session = 204, Elapsed = 205, Steering = 206, Throttle = 207;
	static constexpr uint64_t Reporting = WireBand::ConsumerConceptBegin;

	inline uint8_t ReadFixtureByte(const uint8_t* source)
	{
#if defined(ARDUINO_ARCH_AVR)
		return pgm_read_byte(source);
#else
		return *source;
#endif
	}

	inline ScenarioEntry ReadFixtureEntry(const ScenarioEntry* source)
	{
#if defined(ARDUINO_ARCH_AVR)
		ScenarioEntry entry;
		memcpy_P(&entry, source, sizeof(entry));
		return entry;
#else
		return *source;
#endif
	}

	template<size_t byteCount, size_t entryCount>
	bool RoundTrip(const uint8_t(&expectedBytes)[byteCount], const ScenarioEntry(&expected)[entryCount])
	{
		uint8_t buffer[byteCount]{};
		Encoder encoder(buffer, sizeof(buffer));
		if (encoder.WriteVersion(1) != ResultEnum::Success) return false;
		for (size_t i = 0; i < entryCount; ++i)
		{
			const ScenarioEntry item = ReadFixtureEntry(expected + i);
			ResultEnum result = ResultEnum::InvalidArgument;
			if (item.Kind == ScenarioKind::Marker) result = encoder.WriteMeta(static_cast<MetaEnum>(item.Code));
			else if (item.Kind == ScenarioKind::Parameter) result = encoder.WriteMeta(static_cast<MetaEnum>(item.Code), static_cast<uint64_t>(item.Value));
			else if (item.Kind == ScenarioKind::Unsigned) result = encoder.WriteUnsigned(item.Code, static_cast<uint64_t>(item.Value));
			else result = encoder.WriteSigned(item.Code, static_cast<int64_t>(item.Value));
			if (result != ResultEnum::Success) return false;
		}
		if (encoder.Finish() != ResultEnum::Success || encoder.GetSize() != byteCount) return false;
		for (size_t i = 0; i < byteCount; ++i)
			if (buffer[i] != ReadFixtureByte(expectedBytes + i)) return false;

		Decoder decoder(buffer, encoder.GetSize());
		uint64_t version = 0;
		if (decoder.ReadVersion(version) != ResultEnum::Success || version != 1) return false;
		EntryStruct entry{};
		for (size_t i = 0; i < entryCount; ++i)
		{
			const ScenarioEntry item = ReadFixtureEntry(expected + i);
			if (decoder.Next(entry) != ResultEnum::Success || entry.Code != item.Code) return false;
			if (item.Kind == ScenarioKind::Marker || item.Kind == ScenarioKind::Parameter)
			{
				if (entry.Type != EntryTypeEnum::Meta) return false;
				if (item.Kind == ScenarioKind::Parameter && entry.Parameter != static_cast<uint64_t>(item.Value)) return false;
			}
			else if (item.Kind == ScenarioKind::Unsigned)
			{
				uint64_t value = 0;
				if (entry.Type != EntryTypeEnum::Numeric || Decoder::ReadUnsigned(entry, value) != ResultEnum::Success
					|| value != static_cast<uint64_t>(item.Value)) return false;
			}
			else
			{
				int64_t value = 0;
				if (entry.Type != EntryTypeEnum::Numeric || Decoder::ReadSigned(entry, value) != ResultEnum::Success
					|| value != item.Value) return false;
			}
		}
		return decoder.Next(entry) == ResultEnum::End;
	}

	inline bool BatteryAndFlow()
	{
		static const uint8_t bytes[] CFS_SCENARIO_FLASH = { 1, 3, 59, 108, 0xe8, 0x07, 3, 68, 52, 0xff, 1, 1, 1, 129, 60 };
		static const ScenarioEntry entries[] CFS_SCENARIO_FLASH = {
			Parameter(MetaEnum::StructureBeginId, static_cast<uint64_t>(ConceptEnum::Cell)),
			Unsigned(static_cast<uint8_t>(NumericEnum::ResistanceMilliohms), 1000),
			Parameter(MetaEnum::StructureBeginId, static_cast<uint64_t>(ConceptEnum::StateOfCharge)),
			Unsigned(static_cast<uint8_t>(NumericEnum::FractionUnsigned8), 255),
			Marker(MetaEnum::StructureEnd), Marker(MetaEnum::StructureEnd),
			Unsigned(static_cast<uint8_t>(NumericEnum::FlowLitersPerMinute), 60)
		};
		return RoundTrip(bytes, entries);
	}

	inline bool LampOdometry()
	{
		static const uint8_t bytes[] CFS_SCENARIO_FLASH = { 0x01, 0x03, 0x08, 0x03, 0x09, 0x2b, 0x2a, 0x01, 0x40, 0x78, 0xc8, 0x1e, 0x03, 0x30, 0x7c, 0xb0, 0xea, 0x01, 0x01, 0x01 };
		static const ScenarioEntry entries[] CFS_SCENARIO_FLASH = {
			Parameter(MetaEnum::StructureBeginId, static_cast<uint64_t>(ConceptEnum::Odometer)), Parameter(MetaEnum::StructureBeginId, static_cast<uint64_t>(ConceptEnum::Boot)),
			Unsigned(Counter, 42), Marker(MetaEnum::StructureEnd),
			Unsigned(UptimeSeconds, 120), Unsigned(OnTime, 30),
			Parameter(MetaEnum::StructureBeginId, static_cast<uint64_t>(ConceptEnum::Output)), Unsigned(Temperature, 30000),
			Marker(MetaEnum::StructureEnd), Marker(MetaEnum::StructureEnd)
		};
		return RoundTrip(bytes, entries);
	}

	inline bool DroneOdometry()
	{
		static const uint8_t bytes[] CFS_SCENARIO_FLASH = { 0x01, 0x03, 0x08, 0x03, 0x09, 0x2b, 0x07, 0x01, 0x03, 0x49, 0x2c, 0x01, 0xc9, 0x64, 0x7c, 0xb0, 0xea, 0x01, 0x02, 0x03, 0x49, 0x2c, 0x02, 0xc9, 0xc8, 0x01, 0x7c, 0x98, 0xf2, 0x01, 0x01, 0x01, 0x01 };
		static const ScenarioEntry entries[] CFS_SCENARIO_FLASH = {
			Parameter(MetaEnum::StructureBeginId, static_cast<uint64_t>(ConceptEnum::Odometer)), Parameter(MetaEnum::StructureBeginId, static_cast<uint64_t>(ConceptEnum::Boot)),
			Unsigned(Counter, 7), Marker(MetaEnum::StructureEnd),
			Parameter(MetaEnum::StructureBeginId, static_cast<uint64_t>(ConceptEnum::Motor)), Unsigned(Index, 1),
			Unsigned(RunTime, 100), Unsigned(Temperature, 30000),
			Marker(MetaEnum::StructureSeparator), Parameter(MetaEnum::StructureBeginId, static_cast<uint64_t>(ConceptEnum::Motor)),
			Unsigned(Index, 2), Unsigned(RunTime, 200),
			Unsigned(Temperature, 31000), Marker(MetaEnum::StructureEnd),
			Marker(MetaEnum::StructureEnd), Marker(MetaEnum::StructureEnd)
		};
		return RoundTrip(bytes, entries);
	}

	inline bool LampBootError()
	{
		static const uint8_t bytes[] CFS_SCENARIO_FLASH = { 0x01, 0x03, 0x09, 0x2b, 0x2a, 0x03, 0x2d, 0xca, 0x01, 0x2d, 0x02, 0x01, 0x01 };
		static const ScenarioEntry entries[] CFS_SCENARIO_FLASH = {
			Parameter(MetaEnum::StructureBeginId, static_cast<uint64_t>(ConceptEnum::Boot)), Unsigned(Counter, 42),
			Parameter(MetaEnum::StructureBeginId, static_cast<uint64_t>(ConceptEnum::Error)), Unsigned(Source, 1),
			Unsigned(ErrorCode, 2), Marker(MetaEnum::StructureEnd),
			Marker(MetaEnum::StructureEnd)
		};
		return RoundTrip(bytes, entries);
	}

	inline bool DroneBootErrors()
	{
		static const uint8_t bytes[] CFS_SCENARIO_FLASH = { 0x01, 0x03, 0x09, 0x2b, 0x07, 0x03, 0x2d, 0xca, 0x01, 0x2d, 0x02, 0x02, 0x03, 0x2d, 0xca, 0x02, 0x2d, 0x03, 0x01, 0x01, 0x01 };
		static const ScenarioEntry entries[] CFS_SCENARIO_FLASH = {
			Parameter(MetaEnum::StructureBeginId, static_cast<uint64_t>(ConceptEnum::Boot)), Unsigned(Counter, 7),
			Parameter(MetaEnum::StructureBeginId, static_cast<uint64_t>(ConceptEnum::Error)), Unsigned(Source, 1),
			Unsigned(ErrorCode, 2), Marker(MetaEnum::StructureSeparator),
			Parameter(MetaEnum::StructureBeginId, static_cast<uint64_t>(ConceptEnum::Error)), Unsigned(Source, 2),
			Unsigned(ErrorCode, 3), Marker(MetaEnum::StructureEnd),
			Marker(MetaEnum::StructureEnd), Marker(MetaEnum::StructureEnd)
		};
		return RoundTrip(bytes, entries);
	}

	inline bool ConfigurationUpdate()
	{
		static const uint8_t bytes[] CFS_SCENARIO_FLASH = { 0x01, 0x03, 0x11, 0x03, 0x80, 0x20, 0xcb, 0x3c, 0x01, 0x03, 0x2e, 0x2a, 0x01, 0x7c, 0xa3, 0x84, 0x02, 0x01, 0x01 };
		static const ScenarioEntry entries[] CFS_SCENARIO_FLASH = {
			Parameter(MetaEnum::StructureBeginId, static_cast<uint64_t>(ConceptEnum::Config)), Parameter(MetaEnum::StructureBeginId, Reporting),
			Unsigned(Interval, 60), Marker(MetaEnum::StructureEnd),
			Parameter(MetaEnum::StructureBeginId, static_cast<uint64_t>(ConceptEnum::Alarm)), Unsigned(Enabled, 1),
			Unsigned(Temperature, 33315), Marker(MetaEnum::StructureEnd),
			Marker(MetaEnum::StructureEnd)
		};
		return RoundTrip(bytes, entries);
	}

	inline bool VehicleLog()
	{
		static const uint8_t bytes[] CFS_SCENARIO_FLASH = { 0x01, 0x03, 0x16, 0xcc, 0x11, 0x03, 0x17, 0xcd, 0x64, 0xce, 0x88, 0x7f, 0xcf, 0x2d, 0x02, 0x03, 0x17, 0xcd, 0x78, 0xce, 0x9c, 0x7f, 0xcf, 0x2f, 0x01, 0x01, 0x01 };
		static const ScenarioEntry entries[] CFS_SCENARIO_FLASH = {
			Parameter(MetaEnum::StructureBeginId, static_cast<uint64_t>(ConceptEnum::Log)), Unsigned(Session, 17),
			Parameter(MetaEnum::StructureBeginId, static_cast<uint64_t>(ConceptEnum::Sample)), Unsigned(Elapsed, 100),
			Signed(Steering, -120), Unsigned(Throttle, 45),
			Marker(MetaEnum::StructureSeparator), Parameter(MetaEnum::StructureBeginId, static_cast<uint64_t>(ConceptEnum::Sample)),
			Unsigned(Elapsed, 120), Signed(Steering, -100),
			Unsigned(Throttle, 47), Marker(MetaEnum::StructureEnd),
			Marker(MetaEnum::StructureEnd), Marker(MetaEnum::StructureEnd)
		};
		return RoundTrip(bytes, entries);
	}
}
#undef CFS_SCENARIO_FLASH
#endif
