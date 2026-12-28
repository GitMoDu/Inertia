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

#if defined(ARDUINO_ARCH_AVR)
	__attribute__((noinline))
#endif
	inline bool ExpectBeginConcept(Decoder& decoder, ConceptEnum concept)
	{
		EntryStruct entry{};
		return decoder.Next(entry) == ResultEnum::Success
			&& entry.Type == EntryTypeEnum::Meta
			&& entry.Code == static_cast<uint8_t>(MetaEnum::StructureBeginId)
			&& entry.Parameter == static_cast<uint64_t>(concept);
	}

#if defined(ARDUINO_ARCH_AVR)
	__attribute__((noinline))
#endif
	inline bool ExpectEnd(Decoder& decoder)
	{
		EntryStruct entry{};
		return decoder.Next(entry) == ResultEnum::Success
			&& entry.Type == EntryTypeEnum::Meta
			&& entry.Code == static_cast<uint8_t>(MetaEnum::StructureEnd);
	}

#if defined(ARDUINO_ARCH_AVR)
	__attribute__((noinline))
#endif
	inline bool ExpectUnsigned(Decoder& decoder, NumericEnum code, uint32_t expected)
	{
		EntryStruct entry{};
		uint64_t actual = 0;
		return decoder.Next(entry) == ResultEnum::Success
			&& entry.Type == EntryTypeEnum::Numeric
			&& entry.Code == static_cast<uint8_t>(code)
			&& Decoder::ReadUnsigned(entry, actual) == ResultEnum::Success
			&& actual == expected;
	}

#if defined(ARDUINO_ARCH_AVR)
	__attribute__((noinline))
#endif
	inline bool ExpectSigned(Decoder& decoder, NumericEnum code, int32_t expected)
	{
		EntryStruct entry{};
		int64_t actual = 0;
		return decoder.Next(entry) == ResultEnum::Success
			&& entry.Type == EntryTypeEnum::Numeric
			&& entry.Code == static_cast<uint8_t>(code)
			&& Decoder::ReadSigned(entry, actual) == ResultEnum::Success
			&& actual == expected;
	}

#if defined(ARDUINO_ARCH_AVR)
	__attribute__((noinline))
#endif
	inline bool ExpectConceptCode(Decoder& decoder, ConceptEnum concept, uint32_t expectedCode)
	{
		return ExpectBeginConcept(decoder, concept)
			&& ExpectUnsigned(decoder, NumericEnum::Code, expectedCode)
			&& ExpectEnd(decoder);
	}

#if defined(ARDUINO_ARCH_AVR)
	__attribute__((noinline))
#endif
	inline bool ExpectFirmware(Decoder& decoder, uint16_t major, uint16_t minor, uint16_t patch)
	{
		return ExpectBeginConcept(decoder, ConceptEnum::Firmware)
			&& ExpectUnsigned(decoder, NumericEnum::VersionMajor, major)
			&& ExpectUnsigned(decoder, NumericEnum::VersionMinor, minor)
			&& ExpectUnsigned(decoder, NumericEnum::VersionPatch, patch)
			&& ExpectEnd(decoder);
	}

#if defined(ARDUINO_ARCH_AVR)
	__attribute__((noinline))
#endif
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

#if defined(ARDUINO_ARCH_AVR)
	__attribute__((noinline))
#endif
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
		const ErrorReport::ErrorInfoStruct errorInfo{
			Cfs::Documents::BootErrorEnum::OdometryFailed,
			Cfs::Documents::ResetCauseEnum::BrownOut
		};

		uint8_t buffer[80]{};
		size_t size = 0;
		if (!ErrorReport::Build(buffer, sizeof(buffer), size, entries, 3, 42UL, firmware, errorInfo)) return false;
		// Minimal 25 + 16 (2 extra entries) + 5 (Device) + 9 (Firmware) + 13 (Error { Boot, Reset }) = 68 bytes.
		if (size != 68) return false;

		Decoder decoder(buffer, size);
		EntryStruct tail{};
		return ExpectBaseId(decoder)
			&& ExpectConceptCode(decoder, ConceptEnum::Device, 42UL)
			&& ExpectFirmware(decoder, 1, 2, 3)
			&& ExpectBeginConcept(decoder, ConceptEnum::Error)
			&& ExpectConceptCode(decoder, ConceptEnum::Boot, static_cast<uint8_t>(Cfs::Documents::BootErrorEnum::OdometryFailed))
			&& ExpectConceptCode(decoder, ConceptEnum::Reset, static_cast<uint8_t>(Cfs::Documents::ResetCauseEnum::BrownOut))
			&& ExpectEnd(decoder)
			&& ExpectLogSection(decoder, entries, 3)
			&& decoder.Next(tail) == ResultEnum::End;
	}

	inline bool ErrorReportBootOnlyWithZeroLogEntries()
	{
		const ErrorReport::ErrorInfoStruct bootOnly{ Cfs::Documents::BootErrorEnum::ClockInitFailed };
		uint8_t buffer[48]{};
		size_t size = 0;
		if (!ErrorReport::Build(buffer, sizeof(buffer), size, bootOnly)) return false;
		// 1 (ver) + 11 (Id) + 8 (Error { Boot { Code } }) + 5 (Log { LogEntries[0] }) = 25 bytes exact.
		if (size != 25) return false;

		Decoder decoder(buffer, size);
		EntryStruct tail{};
		return ExpectBaseId(decoder)
			&& ExpectBeginConcept(decoder, ConceptEnum::Error)
			&& ExpectConceptCode(decoder, ConceptEnum::Boot, static_cast<uint8_t>(Cfs::Documents::BootErrorEnum::ClockInitFailed))
			&& ExpectEnd(decoder)
			&& ExpectLogSection(decoder, nullptr, 0)
			&& decoder.Next(tail) == ResultEnum::End;
	}

	inline bool ErrorReportValidationErrors()
	{
		const LogEntryStruct entry{ 1234UL, 0, LogTypeEnum::Error, 1, 2 };
		uint8_t buffer[32]{};
		size_t size = 7;

		if (ErrorReport::Build(buffer, sizeof(buffer), size, nullptr, 1) || size != 0) return false;
		if (ErrorReport::Build(buffer, sizeof(buffer), size, &entry, 0) || size != 0) return false;
		if (ErrorReport::Build(buffer, sizeof(buffer), size, ErrorReport::ErrorInfoStruct{}) || size != 0) return false;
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
		using HardwareField = Cfs::Schema::Structure<
			ConsumerErrorExtras, ConsumerErrorExtras::HardwareInfo, &ConsumerErrorExtras::Hardware,
			static_cast<uint64_t>(ConceptEnum::Hardware),
			Cfs::Schema::Scalar<ConsumerErrorExtras::HardwareInfo, uint8_t, &ConsumerErrorExtras::HardwareInfo::Code,
				static_cast<uint8_t>(NumericEnum::Code)>>;
		using PowerField = Cfs::Schema::Structure<
			ConsumerErrorExtras, ConsumerErrorExtras::PowerInfo, &ConsumerErrorExtras::Power,
			static_cast<uint64_t>(ConceptEnum::Power),
			Cfs::Schema::Scalar<ConsumerErrorExtras::PowerInfo, int16_t, &ConsumerErrorExtras::PowerInfo::VoltageMillivolts,
				static_cast<uint8_t>(NumericEnum::VoltageMillivolts)>>;
		using CustomField = Cfs::Schema::Structure<
			ConsumerErrorExtras, ConsumerErrorExtras::CustomInfo, &ConsumerErrorExtras::Custom,
			Cfs::WireBand::ConsumerConceptBegin + 1,
			Cfs::Schema::Scalar<ConsumerErrorExtras::CustomInfo, uint16_t, &ConsumerErrorExtras::CustomInfo::CodeA, 200>,
			Cfs::Schema::Scalar<ConsumerErrorExtras::CustomInfo, int16_t, &ConsumerErrorExtras::CustomInfo::DeltaB, 201>>;

		using CustomReport = ErrorReport::Extended<ConsumerErrorExtras, HardwareField, PowerField, CustomField>;
		using ErrorOnlyReport = ErrorReport::ExtendedError<ConsumerErrorExtras, HardwareField>;
		using ComposedReport = ErrorReport::Compose<
			ErrorReport::Section<ConsumerErrorExtras, HardwareField>,
			ErrorReport::Section<ConsumerErrorExtras, PowerField>>;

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

		// Verify base sections + report-root Schema::Fields round-trip.
		{
			Decoder decoder(buffer, size);
			ConsumerErrorExtras decodedExtras{};
			EntryStruct tail{};
			if (!ExpectBaseId(decoder)
				|| !ExpectConceptCode(decoder, ConceptEnum::Device, 77UL)
				|| !ExpectFirmware(decoder, 2, 1, 0)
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
		}

		// Verify Decoder::SkipStructure skips all extra consumer structures cleanly.
		{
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
			if (skipped != 6) return false;
		}

		// Verify ExtendedError: custom field inside Error { ... } with no Boot/Reset and 0 log entries.
		if (!ErrorOnlyReport::Build(buffer, sizeof(buffer), size, extras)) return false;
		{
			Decoder decoder(buffer, size);
			EntryStruct tail{};
			if (!ExpectBaseId(decoder)
				|| !ExpectBeginConcept(decoder, ConceptEnum::Error)
				|| !ExpectConceptCode(decoder, ConceptEnum::Hardware, 3)
				|| !ExpectEnd(decoder)
				|| !ExpectLogSection(decoder, nullptr, 0)
				|| decoder.Next(tail) != ResultEnum::End)
			{
				return false;
			}
		}

		// Verify Compose: custom field inside Error { ... } alongside Reset + custom field at report root.
		const ErrorReport::ErrorInfoStruct resetOnly{
			Cfs::Documents::BootErrorEnum::None,
			Cfs::Documents::ResetCauseEnum::Watchdog
		};
		if (!ComposedReport::Build(buffer, sizeof(buffer), size, fault, extras, extras, 9UL, ErrorReport::FirmwareVersionStruct{}, resetOnly))
		{
			return false;
		}
		{
			Decoder decoder(buffer, size);
			EntryStruct tail{};
			if (!ExpectBaseId(decoder)
				|| !ExpectConceptCode(decoder, ConceptEnum::Device, 9UL)
				|| !ExpectBeginConcept(decoder, ConceptEnum::Error)
				|| !ExpectConceptCode(decoder, ConceptEnum::Reset, static_cast<uint8_t>(Cfs::Documents::ResetCauseEnum::Watchdog))
				|| !ExpectConceptCode(decoder, ConceptEnum::Hardware, 3)
				|| !ExpectEnd(decoder)
				|| !ExpectLogSection(decoder, &fault, 1)
				|| !ExpectBeginConcept(decoder, ConceptEnum::Power)
				|| !ExpectSigned(decoder, NumericEnum::VoltageMillivolts, -125)
				|| !ExpectEnd(decoder)
				|| decoder.Next(tail) != ResultEnum::End)
			{
				return false;
			}
		}

		return true;
	}

	inline bool Run()
	{
		return LogEntriesFieldCodec()
			&& ErrorReportMinimal()
			&& ErrorReportWithDeviceAndFirmware()
			&& ErrorReportBootOnlyWithZeroLogEntries()
			&& ErrorReportValidationErrors()
			&& ErrorReportExtendedWithSchema();
	}
}

#endif
