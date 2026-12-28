#ifndef _INERTIA_COMPACT_FIELD_STREAM_ERROR_REPORT_TESTS_h_
#define _INERTIA_COMPACT_FIELD_STREAM_ERROR_REPORT_TESTS_h_

#include <InertiaModel.h>

namespace CompactFieldStreamErrorReportTests
{
	using Inertia::Components::CompactFieldStream::Decoder;
	using Inertia::Components::CompactFieldStream::Encoder;
	using Inertia::Components::CompactFieldStream::EntryStruct;
	using Inertia::Components::CompactFieldStream::EntryTypeEnum;
	using Inertia::Components::CompactFieldStream::ResultEnum;
	using Inertia::Components::CompactFieldStream::Documents::ErrorReport;
	using Inertia::Components::CompactFieldStream::Vocabulary::ConceptEnum;
	using Inertia::Components::CompactFieldStream::Vocabulary::NumericEnum;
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

	inline bool ErrorReportMinimalRoundTrip()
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

		LogEntryStruct decoded[4]{};
		size_t decodedCount = 0;
		uint32_t deviceId = 999;
		ErrorReport::FirmwareVersionStruct firmware{ 9, 9, 9 };
		if (!ErrorReport::Decode(buffer, size, decoded, 4, decodedCount, &deviceId, &firmware))
		{
			return false;
		}
		if (decodedCount != 1 || !EqualEntry(fault, decoded[0])) return false;
		if (deviceId != 0 || !firmware.IsEmpty()) return false;

		return true;
	}

	inline bool ErrorReportWithDeviceFirmwareAndMultipleEntries()
	{
		const LogEntryStruct entries[3] = {
			{ Inertia::Components::HardwareInterface::I2c::LOG_TAG, 0, LogTypeEnum::Error, 3, 0x50 },
			{ Inertia::Components::Storage::Fram::LOG_TAG, 0, LogTypeEnum::Error, 2, 1 },
			{ Inertia::Components::Odometry::LOG_TAG, 0, LogTypeEnum::Error,
				static_cast<uint8_t>(Inertia::Components::Odometry::OdometryErrorEnum::LoadFailed), 0 }
		};
		const ErrorReport::FirmwareVersionStruct expectedFirmware{ 1, 2, 3 };

		uint8_t buffer[80]{};
		size_t size = 0;
		if (!ErrorReport::Build(buffer, sizeof(buffer), size, entries, 3, 42UL, expectedFirmware)) return false;
		// Minimal 25 + 16 (2 extra entries) + 5 (Device { Code=42 }) + 9 (Firmware { 1, 2, 3 }) = 55 bytes.
		if (size != 55) return false;

		LogEntryStruct decoded[4]{};
		size_t decodedCount = 0;
		uint32_t deviceId = 0;
		ErrorReport::FirmwareVersionStruct firmware{};
		if (!ErrorReport::Decode(buffer, size, decoded, 4, decodedCount, &deviceId, &firmware))
		{
			return false;
		}
		if (decodedCount != 3 || deviceId != 42UL) return false;
		if (firmware.Major != 1 || firmware.Minor != 2 || firmware.Patch != 3) return false;
		for (size_t i = 0; i < 3; ++i)
		{
			if (!EqualEntry(entries[i], decoded[i])) return false;
		}

		// Capacity check on decode.
		size_t smallCount = 0;
		if (ErrorReport::Decode(buffer, size, decoded, 2, smallCount)) return false;

		return true;
	}

	inline bool ErrorReportValidationErrors()
	{
		const LogEntryStruct entry{ 1234UL, 0, LogTypeEnum::Error, 1, 2 };
		uint8_t buffer[64]{};
		size_t size = 7;

		// Reject empty or null entries.
		if (ErrorReport::Build(buffer, sizeof(buffer), size, nullptr, 1) || size != 0) return false;
		if (ErrorReport::Build(buffer, sizeof(buffer), size, &entry, 0) || size != 0) return false;
		if (ErrorReport::Build(buffer, sizeof(buffer), size, &entry, ErrorReport::MaxEntries + 1) || size != 0) return false;

		// Wrong DocumentId must be rejected by Decode.
		Encoder encoder(buffer, sizeof(buffer));
		if (encoder.WriteVersion(1) != ResultEnum::Success
			|| encoder.BeginStructure(ConceptEnum::Id) != ResultEnum::Success
			|| encoder.WriteUnsigned(NumericEnum::Code, 0x11223344UL) != ResultEnum::Success
			|| encoder.WriteUnsigned(NumericEnum::Version, ErrorReport::SchemaVersion) != ResultEnum::Success
			|| encoder.EndStructure() != ResultEnum::Success
			|| encoder.BeginStructure(ConceptEnum::Log) != ResultEnum::Success
			|| encoder.WriteLogEntry(entry) != ResultEnum::Success
			|| encoder.EndStructure() != ResultEnum::Success
			|| encoder.Finish() != ResultEnum::Success)
		{
			return false;
		}

		LogEntryStruct decoded[2]{};
		size_t decodedCount = 0;
		if (ErrorReport::Decode(buffer, encoder.GetSize(), decoded, 2, decodedCount)) return false;

		return true;
	}

	inline bool Run()
	{
		return LogEntriesFieldCodec()
			&& ErrorReportMinimalRoundTrip()
			&& ErrorReportWithDeviceFirmwareAndMultipleEntries()
			&& ErrorReportValidationErrors();
	}
}

#endif
