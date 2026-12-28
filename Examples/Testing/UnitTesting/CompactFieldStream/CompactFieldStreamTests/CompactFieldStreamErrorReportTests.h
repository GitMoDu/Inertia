#ifndef _INERTIA_COMPACT_FIELD_STREAM_ERROR_REPORT_TESTS_h_
#define _INERTIA_COMPACT_FIELD_STREAM_ERROR_REPORT_TESTS_h_

#include <InertiaModel.h>

namespace CompactFieldStreamErrorReportTests
{
	namespace Cfs = Inertia::Components::CompactFieldStream;
	using Cfs::Decoder;
	using Cfs::Encoder;
	using Cfs::EntryStruct;
	using Cfs::EntryTypeEnum;
	using Cfs::MetaEnum;
	using Cfs::ResultEnum;
	using Cfs::Documents::ErrorReport;
	using Cfs::Vocabulary::ConceptEnum;
	using Cfs::Vocabulary::NumericEnum;
	using Inertia::Components::Log::LogEntryStruct;
	using Inertia::Components::Log::LogTypeEnum;

	inline bool EqualEntry(const LogEntryStruct& a, const LogEntryStruct& b)
	{
		return a.Tag == b.Tag
			&& a.Instance == b.Instance
			&& a.Type == b.Type
			&& a.Code == b.Code
			&& a.Value == b.Value;
	}

	inline bool ExpectBeginConcept(Decoder& decoder, uint64_t conceptId)
	{
		EntryStruct entry{};
		return decoder.Next(entry) == ResultEnum::Success
			&& entry.Type == EntryTypeEnum::Meta
			&& entry.Code == static_cast<uint8_t>(MetaEnum::StructureBeginId)
			&& entry.Parameter == conceptId;
	}

	inline bool ExpectBeginConcept(Decoder& decoder, ConceptEnum concept)
	{
		return ExpectBeginConcept(decoder, static_cast<uint64_t>(concept));
	}

	inline bool ExpectEnd(Decoder& decoder)
	{
		EntryStruct entry{};
		return decoder.Next(entry) == ResultEnum::Success
			&& entry.Type == EntryTypeEnum::Meta
			&& entry.Code == static_cast<uint8_t>(MetaEnum::StructureEnd);
	}

	inline bool ExpectUnsigned(Decoder& decoder, NumericEnum code, uint64_t expected)
	{
		EntryStruct entry{};
		uint64_t actual = 0;
		return decoder.Next(entry) == ResultEnum::Success
			&& entry.Type == EntryTypeEnum::Numeric
			&& entry.Code == static_cast<uint8_t>(code)
			&& Decoder::ReadUnsigned(entry, actual) == ResultEnum::Success
			&& actual == expected;
	}

	inline bool ExpectBaseId(Decoder& decoder)
	{
		uint64_t streamVersion = 0;
		return decoder.ReadVersion(streamVersion) == ResultEnum::Success
			&& streamVersion == 1
			&& ExpectBeginConcept(decoder, ConceptEnum::Id)
			&& ExpectUnsigned(decoder, NumericEnum::Code, ErrorReport::DocumentId)
			&& ExpectUnsigned(decoder, NumericEnum::Version, ErrorReport::SchemaVersion)
			&& ExpectEnd(decoder);
	}

	inline bool ExpectLogSection(Decoder& decoder, const LogEntryStruct* expected, size_t expectedCount)
	{
		EntryStruct entry{};
		size_t count = 0;
		if (!ExpectBeginConcept(decoder, ConceptEnum::Log)) return false;
		if (decoder.Next(entry) != ResultEnum::Success) return false;
		if (Decoder::ReadLogEntryCount(entry, count) != ResultEnum::Success || count != expectedCount) return false;
		for (size_t i = 0; i < expectedCount; ++i)
		{
			LogEntryStruct decoded{};
			if (Decoder::ReadLogEntry(entry, i, decoded) != ResultEnum::Success) return false;
			if (!EqualEntry(expected[i], decoded)) return false;
		}
		return ExpectEnd(decoder);
	}

	inline bool LogEntriesFieldCodec()
	{
		const LogEntryStruct entries[2] = {
			{ Inertia::Components::Odometry::LOG_TAG, 0, LogTypeEnum::Error,
				static_cast<uint8_t>(Inertia::Components::Odometry::OdometryErrorEnum::LoadFailed), 0x12 },
			{ Inertia::Components::Clock::LOG_TAG, 2, LogTypeEnum::Warning,
				static_cast<uint8_t>(Inertia::Components::Clock::ClockResult::ReadFailed), 0xAB }
		};

		uint8_t buffer[32]{};
		Encoder encoder(buffer, sizeof(buffer));
		if (encoder.WriteVersion(1) != ResultEnum::Success) return false;
		if (encoder.WriteLogEntries(nullptr, 1) != ResultEnum::InvalidArgument) return false;
		if (encoder.WriteLogEntries(entries, Encoder::MaxLogEntriesPerField + 1) != ResultEnum::ValueOutOfRange) return false;
		if (encoder.WriteLogEntries(entries, 2) != ResultEnum::Success) return false;
		if (encoder.Finish() != ResultEnum::Success) return false;

		// Exact wire layout: version(1) + code(10) + len(16) + 2*8 LE bytes = 19 bytes.
		if (encoder.GetSize() != 19) return false;
		if (buffer[0] != 1 || buffer[1] != static_cast<uint8_t>(NumericEnum::LogEntries) || buffer[2] != 16) return false;
		const uint32_t expectedTag0 = Inertia::Components::Odometry::LOG_TAG;
		if (buffer[3] != static_cast<uint8_t>(expectedTag0 & 0xFFUL)
			|| buffer[4] != static_cast<uint8_t>((expectedTag0 >> 8) & 0xFFUL)
			|| buffer[5] != static_cast<uint8_t>((expectedTag0 >> 16) & 0xFFUL)
			|| buffer[6] != static_cast<uint8_t>((expectedTag0 >> 24) & 0xFFUL))
		{
			return false;
		}

		Decoder decoder(buffer, encoder.GetSize());
		uint64_t version = 0;
		EntryStruct entry{};
		size_t count = 0;
		LogEntryStruct decoded[2]{};
		if (decoder.ReadVersion(version) != ResultEnum::Success || version != 1) return false;
		if (decoder.Next(entry) != ResultEnum::Success) return false;
		if (entry.Type != EntryTypeEnum::Bytes || entry.Code != static_cast<uint8_t>(NumericEnum::LogEntries)) return false;
		if (Decoder::ReadLogEntryCount(entry, count) != ResultEnum::Success || count != 2) return false;
		if (Decoder::ReadLogEntry(entry, 0, decoded[0]) != ResultEnum::Success) return false;
		if (Decoder::ReadLogEntry(entry, 1, decoded[1]) != ResultEnum::Success) return false;
		if (Decoder::ReadLogEntry(entry, 2, decoded[0]) != ResultEnum::ValueOutOfRange) return false;
		if (!EqualEntry(entries[0], decoded[0]) || !EqualEntry(entries[1], decoded[1])) return false;
		if (decoder.Next(entry) != ResultEnum::End) return false;

		// Reject non-multiple-of-8 payload for LogEntries.
		const uint8_t malformedBytes[3] = { 1, 2, 3 };
		EntryStruct malformed{ EntryTypeEnum::Bytes, static_cast<uint8_t>(NumericEnum::LogEntries), 0, malformedBytes, 3 };
		if (Decoder::ReadLogEntryCount(malformed, count) != ResultEnum::ValueOutOfRange) return false;

		// Reject wrong code (ByteArray instead of LogEntries).
		EntryStruct wrongCode{ EntryTypeEnum::Bytes, static_cast<uint8_t>(NumericEnum::ByteArray), 0, buffer + 3, 8 };
		if (Decoder::ReadLogEntryCount(wrongCode, count) != ResultEnum::InvalidArgument) return false;

		return true;
	}

	inline bool ErrorReportMinimal()
	{
		const LogEntryStruct fault{
			Inertia::Components::Odometry::LOG_TAG,
			0,
			LogTypeEnum::Error,
			static_cast<uint8_t>(Inertia::Components::Odometry::OdometryErrorEnum::LoadFailed),
			7
		};

		uint8_t buffer[48]{};
		size_t size = 0;
		if (!ErrorReport::Build(buffer, sizeof(buffer), size, fault)) return false;
		// 1 (ver) + 11 (Id) + 13 (Log { LogEntries[1] }) = 25 bytes exact.
		if (size != 25) return false;

		// Buffer too small must fail cleanly and zero outSize.
		size_t tooSmallSize = 99;
		if (ErrorReport::Build(buffer, size - 1, tooSmallSize, fault) || tooSmallSize != 0) return false;

		Decoder decoder(buffer, size);
		EntryStruct tail{};
		return ExpectBaseId(decoder)
			&& ExpectLogSection(decoder, &fault, 1)
			&& decoder.Next(tail) == ResultEnum::End;
	}

	inline bool ErrorReportWithDeviceAndFirmware()
	{
		const LogEntryStruct entries[3] = {
			{ Inertia::Components::HardwareInterface::I2c::LOG_TAG, 0, LogTypeEnum::Error, 3, 0x50 },
			{ Inertia::Components::Storage::Fram::LOG_TAG, 0, LogTypeEnum::Error, 2, 1 },
			{ Inertia::Components::Odometry::LOG_TAG, 0, LogTypeEnum::Error,
				static_cast<uint8_t>(Inertia::Components::Odometry::OdometryErrorEnum::LoadFailed), 0 }
		};
		const ErrorReport::FirmwareVersionStruct firmware{ 1, 2, 3 };

		uint8_t buffer[80]{};
		size_t size = 0;
		if (!ErrorReport::Build(buffer, sizeof(buffer), size, entries, 3, 42UL, firmware)) return false;
		// Minimal 25 + 16 (2 extra entries) + 5 (Device { Code=42 }) + 9 (Firmware { 1, 2, 3 }) = 55 bytes.
		if (size != 55) return false;

		Decoder decoder(buffer, size);
		EntryStruct tail{};
		return ExpectBaseId(decoder)
			&& ExpectBeginConcept(decoder, ConceptEnum::Device)
			&& ExpectUnsigned(decoder, NumericEnum::Code, 42UL)
			&& ExpectEnd(decoder)
			&& ExpectBeginConcept(decoder, ConceptEnum::Firmware)
			&& ExpectUnsigned(decoder, NumericEnum::VersionMajor, 1)
			&& ExpectUnsigned(decoder, NumericEnum::VersionMinor, 2)
			&& ExpectUnsigned(decoder, NumericEnum::VersionPatch, 3)
			&& ExpectEnd(decoder)
			&& ExpectLogSection(decoder, entries, 3)
			&& decoder.Next(tail) == ResultEnum::End;
	}

	inline bool ErrorReportValidationErrors()
	{
		const LogEntryStruct entry{ 1234UL, 0, LogTypeEnum::Error, 1, 2 };
		uint8_t buffer[32]{};
		size_t size = 7;

		if (ErrorReport::Build(buffer, sizeof(buffer), size, nullptr, 1) || size != 0) return false;
		if (ErrorReport::Build(buffer, sizeof(buffer), size, &entry, 0) || size != 0) return false;
		if (ErrorReport::Build(buffer, sizeof(buffer), size, &entry, ErrorReport::MaxEntries + 1) || size != 0) return false;
		return true;
	}

	struct ConsumerErrorExtras
	{
		struct HardwareInfo
		{
			uint8_t Code;
		};
		struct PowerInfo
		{
			int16_t VoltageMillivolts;
		};
		struct CustomInfo
		{
			uint16_t CodeA;
			int16_t DeltaB;
		};

		HardwareInfo Hardware;
		PowerInfo Power;
		CustomInfo Custom;
	};

	inline bool ErrorReportExtendedWithSchema()
	{
		using CustomReport = ErrorReport::Extended<
			ConsumerErrorExtras,
			Cfs::Schema::Structure<
				ConsumerErrorExtras, ConsumerErrorExtras::HardwareInfo, &ConsumerErrorExtras::Hardware,
				static_cast<uint64_t>(ConceptEnum::Hardware),
				Cfs::Schema::Scalar<ConsumerErrorExtras::HardwareInfo, uint8_t, &ConsumerErrorExtras::HardwareInfo::Code,
					static_cast<uint8_t>(NumericEnum::Code)>>,
			Cfs::Schema::Structure<
				ConsumerErrorExtras, ConsumerErrorExtras::PowerInfo, &ConsumerErrorExtras::Power,
				static_cast<uint64_t>(ConceptEnum::Power),
				Cfs::Schema::Scalar<ConsumerErrorExtras::PowerInfo, int16_t, &ConsumerErrorExtras::PowerInfo::VoltageMillivolts,
					static_cast<uint8_t>(NumericEnum::VoltageMillivolts)>>,
			Cfs::Schema::Structure<
				ConsumerErrorExtras, ConsumerErrorExtras::CustomInfo, &ConsumerErrorExtras::Custom,
				Cfs::WireBand::ConsumerConceptBegin + 1,
				Cfs::Schema::Scalar<ConsumerErrorExtras::CustomInfo, uint16_t, &ConsumerErrorExtras::CustomInfo::CodeA, 200>,
				Cfs::Schema::Scalar<ConsumerErrorExtras::CustomInfo, int16_t, &ConsumerErrorExtras::CustomInfo::DeltaB, 201>>>;

		const LogEntryStruct fault{
			Inertia::Components::Odometry::LOG_TAG,
			0,
			LogTypeEnum::Error,
			static_cast<uint8_t>(Inertia::Components::Odometry::OdometryErrorEnum::LoadFailed),
			9
		};
		const ErrorReport::FirmwareVersionStruct firmware{ 2, 1, 0 };
		const ConsumerErrorExtras extras{ { 3 }, { -125 }, { 300, -42 } };

		uint8_t buffer[96]{};
		size_t size = 0;
		if (!CustomReport::Build(buffer, sizeof(buffer), size, fault, extras, 77UL, firmware)) return false;

		// Verify base sections + extra Schema::Fields round-trip.
		Decoder decoder(buffer, size);
		ConsumerErrorExtras decodedExtras{};
		EntryStruct tail{};
		if (!ExpectBaseId(decoder)
			|| !ExpectBeginConcept(decoder, ConceptEnum::Device)
			|| !ExpectUnsigned(decoder, NumericEnum::Code, 77UL)
			|| !ExpectEnd(decoder)
			|| !ExpectBeginConcept(decoder, ConceptEnum::Firmware)
			|| !ExpectUnsigned(decoder, NumericEnum::VersionMajor, 2)
			|| !ExpectUnsigned(decoder, NumericEnum::VersionMinor, 1)
			|| !ExpectUnsigned(decoder, NumericEnum::VersionPatch, 0)
			|| !ExpectEnd(decoder)
			|| !ExpectLogSection(decoder, &fault, 1)
			|| !CustomReport::ExtraFields::Read(decoder, decodedExtras).IsSuccess()
			|| decoder.Next(tail) != ResultEnum::End)
		{
			return false;
		}
		if (decodedExtras.Hardware.Code != 3
			|| decodedExtras.Power.VoltageMillivolts != -125
			|| decodedExtras.Custom.CodeA != 300
			|| decodedExtras.Custom.DeltaB != -42)
		{
			return false;
		}

		// Verify Decoder::SkipStructure skips all extra consumer structures cleanly.
		Decoder skipDecoder(buffer, size);
		if (!ExpectBaseId(skipDecoder)) return false;
		uint8_t skipped = 0;
		EntryStruct entry{};
		while (true)
		{
			const ResultEnum res = skipDecoder.Next(entry);
			if (res == ResultEnum::End) break;
			if (res != ResultEnum::Success) return false;
			if (entry.Type == EntryTypeEnum::Meta
				&& entry.Code == static_cast<uint8_t>(MetaEnum::StructureBeginId))
			{
				if (skipDecoder.SkipStructure() != ResultEnum::Success) return false;
				++skipped;
			}
		}
		// Device + Firmware + Log + Hardware + Power + Custom = 6 structures after Id.
		return skipped == 6;
	}

	inline bool Run()
	{
		return LogEntriesFieldCodec()
			&& ErrorReportMinimal()
			&& ErrorReportWithDeviceAndFirmware()
			&& ErrorReportValidationErrors()
			&& ErrorReportExtendedWithSchema();
	}
}

#endif
