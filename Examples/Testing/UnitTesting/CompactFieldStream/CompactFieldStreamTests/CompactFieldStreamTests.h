#ifndef COMPACT_FIELD_STREAM_TESTS_H
#define COMPACT_FIELD_STREAM_TESTS_H

#include <InertiaModel.h>
#include <string.h>
#include <limits.h>

namespace CompactFieldStreamTests
{
	using namespace Inertia::Components::CompactFieldStream;
	using namespace Inertia::Components::CompactFieldStream::Vocabulary;

	static constexpr uint8_t CounterCode = static_cast<uint8_t>(NumericEnum::Counter);
	static constexpr uint8_t TemperatureDifferenceCode = static_cast<uint8_t>(NumericEnum::TemperatureDeltaCentiKelvin);

	static_assert(static_cast<uint8_t>(MetaEnum::StructureBegin) == 0
		&& static_cast<uint8_t>(MetaEnum::StructureEnd) == 1
		&& static_cast<uint8_t>(MetaEnum::StructureSeparator) == 2
		&& static_cast<uint8_t>(MetaEnum::StructureBeginId) == 3
		&& static_cast<uint8_t>(MetaEnum::EnumCount) == 4,
		"Unexpected CompactFieldStream metadata codes.");
	static_assert(static_cast<uint8_t>(NumericEnum::Utf8) == WireBand::BytesBegin
		&& static_cast<uint8_t>(NumericEnum::ByteArray) == 9
		&& static_cast<uint8_t>(NumericEnum::Vector2XY) == WireBand::Layout2Begin
		&& static_cast<uint8_t>(NumericEnum::Vector3XYZ) == WireBand::Layout3Begin
		&& static_cast<uint8_t>(NumericEnum::Vector4XYZW) == WireBand::Layout4Begin
		&& static_cast<uint8_t>(NumericEnum::Unsigned) == WireBand::StandardScalarBegin,
		"Vocabulary entries must align with WireBand boundaries.");
	static_assert(FixedComponentCount(static_cast<uint8_t>(NumericEnum::Vector2XY)) == 2
		&& FixedComponentCount(static_cast<uint8_t>(NumericEnum::GeoLatLonE7)) == 2
		&& FixedComponentCount(static_cast<uint8_t>(NumericEnum::EulerCentiDegRPY)) == 3
		&& FixedComponentCount(static_cast<uint8_t>(NumericEnum::DateYMD)) == 3
		&& FixedComponentCount(static_cast<uint8_t>(NumericEnum::QuaternionQ15XYZW)) == 4
		&& FixedComponentCount(CounterCode) == 0
		&& FixedComponentCount(WireBand::ConsumerScalarBegin) == 0,
		"WireBand fixed-component lookup must be constexpr.");

	inline bool EqualBytes(const uint8_t* actual, size_t actualSize, const uint8_t* expected, size_t expectedSize)
	{
		return actualSize == expectedSize && memcmp(actual, expected, expectedSize) == 0;
	}

	inline bool CodecSemantics()
	{
		uint8_t buffer[32]{};
		Encoder encoder(buffer, sizeof(buffer));
		if (encoder.Finish() != ResultEnum::InvalidState
			|| encoder.WriteMeta(MetaEnum::StructureBeginId, 1) != ResultEnum::InvalidState
			|| encoder.WriteVersion(300) != ResultEnum::Success
			|| encoder.WriteMeta(MetaEnum::StructureBeginId, 128) != ResultEnum::Success
			|| encoder.WriteUnsigned(CounterCode, 128) != ResultEnum::Success
			|| encoder.WriteSigned(TemperatureDifferenceCode, -65) != ResultEnum::Success
			|| encoder.WriteMeta(MetaEnum::StructureBeginId, 300) != ResultEnum::Success
			|| encoder.WriteMeta(MetaEnum::StructureEnd) != ResultEnum::Success
			|| encoder.WriteMeta(MetaEnum::StructureEnd) != ResultEnum::Success
			|| encoder.Finish() != ResultEnum::Success) return false;

		const uint8_t expected[] = { 0xac, 0x02, 3, 0x80, 1, CounterCode, 0x80, 1,
			TemperatureDifferenceCode, 0xbf, 0x7f, 3, 0xac, 2, 1, 1 };
		if (!EqualBytes(buffer, encoder.GetSize(), expected, sizeof(expected))) return false;

		Decoder decoder(buffer, encoder.GetSize());
		uint64_t version = 0;
		if (decoder.ReadVersion(version) != ResultEnum::Success || version != 300) return false;
		EntryStruct entry{};
		if (decoder.Next(entry) != ResultEnum::Success || entry.Type != EntryTypeEnum::Meta
			|| entry.Code != static_cast<uint8_t>(MetaEnum::StructureBeginId) || entry.Parameter != 128) return false;
		uint64_t unsignedValue = 0;
		if (decoder.Next(entry) != ResultEnum::Success || entry.Type != EntryTypeEnum::Numeric || entry.Code != CounterCode
			|| Decoder::ReadUnsigned(entry, unsignedValue) != ResultEnum::Success || unsignedValue != 128) return false;
		int64_t signedValue = 0;
		if (decoder.Next(entry) != ResultEnum::Success || entry.Type != EntryTypeEnum::Numeric
			|| entry.Code != TemperatureDifferenceCode || Decoder::ReadSigned(entry, signedValue) != ResultEnum::Success
			|| signedValue != -65) return false;
		if (decoder.Next(entry) != ResultEnum::Success || entry.Type != EntryTypeEnum::Meta
			|| entry.Code != static_cast<uint8_t>(MetaEnum::StructureBeginId) || entry.Parameter != 300) return false;
		if (decoder.Next(entry) != ResultEnum::Success || entry.Type != EntryTypeEnum::Meta
			|| entry.Code != static_cast<uint8_t>(MetaEnum::StructureEnd)) return false;
		if (decoder.Next(entry) != ResultEnum::Success || entry.Type != EntryTypeEnum::Meta
			|| entry.Code != static_cast<uint8_t>(MetaEnum::StructureEnd)) return false;
		return decoder.Next(entry) == ResultEnum::End;
	}

	inline bool FullWidthValues()
	{
		uint8_t buffer[68]{};
		Encoder encoder(buffer, sizeof(buffer));
		if (encoder.WriteVersion(UINT64_MAX) != ResultEnum::Success
			|| encoder.WriteMeta(MetaEnum::StructureBeginId, UINT64_MAX) != ResultEnum::Success
			|| encoder.WriteMeta(MetaEnum::StructureBegin) != ResultEnum::Success
			|| encoder.WriteUnsigned(static_cast<uint8_t>(NumericEnum::Index), UINT64_MAX) != ResultEnum::Success
			|| encoder.WriteUnsigned(CounterCode, UINT64_MAX) != ResultEnum::Success
			|| encoder.WriteSigned(TemperatureDifferenceCode, INT64_MIN) != ResultEnum::Success
			|| encoder.WriteSigned(TemperatureDifferenceCode, INT64_MAX) != ResultEnum::Success
			|| encoder.WriteMeta(MetaEnum::StructureEnd) != ResultEnum::Success
			|| encoder.WriteMeta(MetaEnum::StructureEnd) != ResultEnum::Success
			|| encoder.Finish() != ResultEnum::Success) return false;
		const uint8_t maxUleb[] = { 0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0x01 };
		if (!EqualBytes(buffer, 10, maxUleb, sizeof(maxUleb))) return false;
		const uint8_t* concept = buffer + 10;
		if (concept[0] != static_cast<uint8_t>(MetaEnum::StructureBeginId)
			|| !EqualBytes(concept + 1, 10, maxUleb, sizeof(maxUleb))) return false;

		Decoder decoder(buffer, encoder.GetSize());
		uint64_t value = 0;
		if (decoder.ReadVersion(value) != ResultEnum::Success || value != UINT64_MAX) return false;
		EntryStruct entry{};
		if (decoder.Next(entry) != ResultEnum::Success || entry.Type != EntryTypeEnum::Meta
			|| entry.Code != static_cast<uint8_t>(MetaEnum::StructureBeginId) || entry.Parameter != UINT64_MAX) return false;
		if (decoder.Next(entry) != ResultEnum::Success || entry.Type != EntryTypeEnum::Meta
			|| entry.Code != static_cast<uint8_t>(MetaEnum::StructureBegin)) return false;
		if (decoder.Next(entry) != ResultEnum::Success || entry.Code != static_cast<uint8_t>(NumericEnum::Index)
			|| Decoder::ReadUnsigned(entry, value) != ResultEnum::Success || value != UINT64_MAX) return false;
		if (decoder.Next(entry) != ResultEnum::Success || entry.Size != 10
			|| !EqualBytes(entry.Data, entry.Size, maxUleb, sizeof(maxUleb))
			|| Decoder::ReadUnsigned(entry, value) != ResultEnum::Success || value != UINT64_MAX) return false;
		int64_t signedValue = 0;
		if (decoder.Next(entry) != ResultEnum::Success || Decoder::ReadSigned(entry, signedValue) != ResultEnum::Success || signedValue != INT64_MIN) return false;
		if (decoder.Next(entry) != ResultEnum::Success || Decoder::ReadSigned(entry, signedValue) != ResultEnum::Success || signedValue != INT64_MAX) return false;
		if (decoder.Next(entry) != ResultEnum::Success || entry.Type != EntryTypeEnum::Meta
			|| entry.Code != static_cast<uint8_t>(MetaEnum::StructureEnd)) return false;
		if (decoder.Next(entry) != ResultEnum::Success || entry.Type != EntryTypeEnum::Meta
			|| entry.Code != static_cast<uint8_t>(MetaEnum::StructureEnd)) return false;
		return decoder.Next(entry) == ResultEnum::End;
	}

	inline bool NumericBoundaries()
	{
		const uint64_t unsignedValues[] = { 0, 1, 127, 128, UINT64_MAX };
		for (size_t i = 0; i < sizeof(unsignedValues) / sizeof(unsignedValues[0]); ++i)
		{
			uint8_t buffer[16]{};
			Encoder encoder(buffer, sizeof(buffer));
			if (encoder.WriteVersion(1) != ResultEnum::Success || encoder.WriteUnsigned(CounterCode, unsignedValues[i]) != ResultEnum::Success
				|| encoder.Finish() != ResultEnum::Success) return false;
			Decoder decoder(buffer, encoder.GetSize());
			uint64_t version = 0, decoded = 0;
			EntryStruct entry{};
			if (decoder.ReadVersion(version) != ResultEnum::Success || version != 1 || decoder.Next(entry) != ResultEnum::Success
				|| entry.Type != EntryTypeEnum::Numeric || entry.Code != CounterCode
				|| Decoder::ReadUnsigned(entry, decoded) != ResultEnum::Success || decoded != unsignedValues[i]) return false;
			if (unsignedValues[i] == 128 && (entry.Size != 2 || entry.Data[0] != 0x80 || entry.Data[1] != 1)) return false;
			if (decoder.Next(entry) != ResultEnum::End) return false;
		}

		const int64_t signedValues[] = { INT64_MIN, -129, -128, -65, -64, -1, 0, 63, 64, 127, 128, INT64_MAX };
		for (size_t i = 0; i < sizeof(signedValues) / sizeof(signedValues[0]); ++i)
		{
			uint8_t buffer[16]{};
			Encoder encoder(buffer, sizeof(buffer));
			if (encoder.WriteVersion(1) != ResultEnum::Success
				|| encoder.WriteSigned(TemperatureDifferenceCode, signedValues[i]) != ResultEnum::Success
				|| encoder.Finish() != ResultEnum::Success) return false;
			Decoder decoder(buffer, encoder.GetSize());
			uint64_t version = 0;
			int64_t decoded = 0;
			EntryStruct entry{};
			if (decoder.ReadVersion(version) != ResultEnum::Success || decoder.Next(entry) != ResultEnum::Success
				|| entry.Type != EntryTypeEnum::Numeric || entry.Code != TemperatureDifferenceCode
				|| Decoder::ReadSigned(entry, decoded) != ResultEnum::Success || decoded != signedValues[i]) return false;
			if (signedValues[i] == INT64_MIN)
			{
				if (entry.Size != 10) return false;
				for (uint8_t b = 0; b < 9; ++b) if (entry.Data[b] != 0x80) return false;
				if (entry.Data[9] != 0x7f) return false;
			}
			if (signedValues[i] == INT64_MAX)
			{
				if (entry.Size != 10) return false;
				for (uint8_t b = 0; b < 9; ++b) if (entry.Data[b] != 0xff) return false;
				if (entry.Data[9] != 0) return false;
			}
			if (signedValues[i] == -65 && (entry.Size != 2 || entry.Data[0] != 0xbf || entry.Data[1] != 0x7f)) return false;
			if (signedValues[i] == 64 && (entry.Size != 2 || entry.Data[0] != 0xc0 || entry.Data[1] != 0)) return false;
		}
		return true;
	}

	inline bool StructureTransitions()
	{
		uint8_t buffer[24]{};
		Encoder encoder(buffer, sizeof(buffer));
		if (encoder.WriteVersion(1) != ResultEnum::Success
			|| encoder.WriteMeta(MetaEnum::StructureBegin) != ResultEnum::Success
			|| encoder.WriteMeta(MetaEnum::StructureBegin) != ResultEnum::Success
			|| encoder.WriteUnsigned(static_cast<uint8_t>(NumericEnum::Index), 4) != ResultEnum::Success
			|| encoder.WriteUnsigned(CounterCode, 1) != ResultEnum::Success
			|| encoder.WriteMeta(MetaEnum::StructureSeparator) != ResultEnum::Success
			|| encoder.WriteMeta(MetaEnum::StructureBeginId, static_cast<uint64_t>(ConceptEnum::Motor)) != ResultEnum::Success
			|| encoder.WriteUnsigned(CounterCode, 2) != ResultEnum::Success
			|| encoder.WriteMeta(MetaEnum::StructureEnd) != ResultEnum::Success
			|| encoder.WriteMeta(MetaEnum::StructureEnd) != ResultEnum::Success
			|| encoder.WriteMeta(MetaEnum::StructureEnd) != ResultEnum::Success
			|| encoder.Finish() != ResultEnum::Success) return false;
		const uint8_t indexCode = static_cast<uint8_t>(NumericEnum::Index);
		const uint8_t motorConcept = static_cast<uint8_t>(ConceptEnum::Motor);
		const uint8_t expected[] = { 1, 0, 0, indexCode, 4, CounterCode, 1, 2, 3, motorConcept, CounterCode, 2, 1, 1, 1 };
		if (!EqualBytes(buffer, encoder.GetSize(), expected, sizeof(expected))) return false;

		Decoder decoder(buffer, encoder.GetSize());
		uint64_t version = 0;
		if (decoder.ReadVersion(version) != ResultEnum::Success || version != 1) return false;
		EntryStruct entry{};
		const uint8_t codes[] = { 0, 0, indexCode, CounterCode, 2, 3, CounterCode, 1, 1, 1 };
		const EntryTypeEnum types[] = { EntryTypeEnum::Meta, EntryTypeEnum::Meta, EntryTypeEnum::Numeric, EntryTypeEnum::Numeric, EntryTypeEnum::Meta,
			EntryTypeEnum::Meta, EntryTypeEnum::Numeric, EntryTypeEnum::Meta, EntryTypeEnum::Meta, EntryTypeEnum::Meta };
		for (size_t i = 0; i < sizeof(codes); ++i)
			if (decoder.Next(entry) != ResultEnum::Success || entry.Type != types[i] || entry.Code != codes[i]) return false;
		if (entry.Type != EntryTypeEnum::Meta || entry.Code != static_cast<uint8_t>(MetaEnum::StructureEnd)) return false;
		return decoder.Next(entry) == ResultEnum::End;
	}

	inline bool UnknownNumericCodes()
	{
		// Verify wire-layout banding allows decoders to frame & skip unknown future codes
		// across Bytes (14), Layout2 (23), Layout3 (31), Layout4 (39), StandardScalar (190),
		// and ConsumerScalar (250), while rejecting reserved Meta codes (4..7).
		const uint8_t bytes[] = {
			1,
			14, 2, 0xca, 0xfe,          // unknown Bytes code in 8..15
			23, 1, 2,                    // unknown Layout2 code in 16..23
			31, 3, 4, 5,                 // unknown Layout3 code in 24..31
			39, 6, 7, 8, 9,              // unknown Layout4 code in 32..39
			190, 7,                      // unknown StandardScalar code in 40..191
			250, 0x2a                    // consumer scalar code in 192..255
		};
		Decoder decoder(bytes, sizeof(bytes));
		uint64_t version = 0, value = 0;
		EntryStruct entry{};
		if (decoder.ReadVersion(version) != ResultEnum::Success || version != 1) return false;
		if (decoder.Next(entry) != ResultEnum::Success || entry.Type != EntryTypeEnum::Bytes
			|| entry.Code != 14 || entry.Size != 2 || entry.Data[0] != 0xca || entry.Data[1] != 0xfe) return false;
		if (decoder.Next(entry) != ResultEnum::Success || entry.Type != EntryTypeEnum::Layout
			|| entry.Code != 23 || entry.Parameter != 2) return false;
		if (decoder.Next(entry) != ResultEnum::Success || entry.Type != EntryTypeEnum::Layout
			|| entry.Code != 31 || entry.Parameter != 3) return false;
		if (decoder.Next(entry) != ResultEnum::Success || entry.Type != EntryTypeEnum::Layout
			|| entry.Code != 39 || entry.Parameter != 4) return false;
		if (decoder.Next(entry) != ResultEnum::Success || entry.Type != EntryTypeEnum::Numeric
			|| entry.Code != 190 || Decoder::ReadUnsigned(entry, value) != ResultEnum::Success || value != 7) return false;
		if (decoder.Next(entry) != ResultEnum::Success || entry.Type != EntryTypeEnum::Numeric
			|| entry.Code != 250 || entry.Size != 1
			|| Decoder::ReadUnsigned(entry, value) != ResultEnum::Success || value != 42) return false;
		if (decoder.Next(entry) != ResultEnum::End) return false;

		for (uint8_t reservedMeta = static_cast<uint8_t>(MetaEnum::EnumCount);
			reservedMeta <= WireBand::MetaEnd; ++reservedMeta)
		{
			const uint8_t reservedStream[] = { 1, reservedMeta, 0 };
			Decoder reservedDecoder(reservedStream, sizeof(reservedStream));
			if (reservedDecoder.ReadVersion(version) != ResultEnum::Success
				|| reservedDecoder.Next(entry) != ResultEnum::InvalidArgument
				|| reservedDecoder.Next(entry) != ResultEnum::InvalidArgument) return false;
		}
		return true;
	}

	inline bool NonMinimalAndRetry()
	{
		const uint8_t bytes[] = { 1, CounterCode, 0x81, 0x00, TemperatureDifferenceCode, 0xff, 0x7f };
		Decoder decoder(bytes, sizeof(bytes));
		EntryStruct entry{};
		uint64_t version = 0, unsignedValue = 0;
		int64_t signedValue = 0;
		if (decoder.ReadVersion(version) != ResultEnum::Success || version != 1
			|| decoder.Next(entry) != ResultEnum::Success || entry.Code != CounterCode || entry.Size != 2
			|| Decoder::ReadUnsigned(entry, unsignedValue) != ResultEnum::Success || unsignedValue != 1
			|| decoder.Next(entry) != ResultEnum::Success || entry.Code != TemperatureDifferenceCode || entry.Size != 2
			|| Decoder::ReadSigned(entry, signedValue) != ResultEnum::Success || signedValue != -1
			|| decoder.Next(entry) != ResultEnum::End) return false;

		const uint8_t bounded[] = { 1, CounterCode, 0x81, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x00,
			TemperatureDifferenceCode, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x7f };
		Decoder boundedDecoder(bounded, sizeof(bounded));
		if (boundedDecoder.ReadVersion(version) != ResultEnum::Success
			|| boundedDecoder.Next(entry) != ResultEnum::Success || entry.Code != CounterCode || entry.Size != 10
			|| Decoder::ReadUnsigned(entry, unsignedValue) != ResultEnum::Success || unsignedValue != 1
			|| boundedDecoder.Next(entry) != ResultEnum::Success || entry.Code != TemperatureDifferenceCode || entry.Size != 10
			|| Decoder::ReadSigned(entry, signedValue) != ResultEnum::Success || signedValue != -1
			|| boundedDecoder.Next(entry) != ResultEnum::End) return false;

		uint8_t truncated[] = { 1, CounterCode, 0x80 };
		Decoder retry(truncated, sizeof(truncated));
		if (retry.ReadVersion(version) != ResultEnum::Success || retry.Next(entry) != ResultEnum::Truncated
			|| retry.Next(entry) != ResultEnum::Truncated) return false;
		truncated[2] = 1;
		return retry.Next(entry) == ResultEnum::Success && entry.Code == CounterCode
			&& Decoder::ReadUnsigned(entry, unsignedValue) == ResultEnum::Success && unsignedValue == 1
			&& retry.Next(entry) == ResultEnum::End;
	}

	inline bool DecoderErrors()
	{
		EntryStruct entry{};
		const uint8_t noVersion[] = { 1, 0 };
		Decoder state(noVersion, sizeof(noVersion));
		if (state.Next(entry) != ResultEnum::InvalidState) return false;

		const uint8_t truncatedVersion[] = { 0x80 };
		Decoder truncated(truncatedVersion, sizeof(truncatedVersion));
		uint64_t version = 0;
		if (truncated.ReadVersion(version) != ResultEnum::Truncated) return false;
		const uint8_t overflowVersion[] = { 0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0x02 };
		Decoder versionOverflow(overflowVersion, sizeof(overflowVersion));
		if (versionOverflow.ReadVersion(version) != ResultEnum::ValueOutOfRange) return false;

		const uint8_t truncatedMeta[] = { 1, static_cast<uint8_t>(MetaEnum::StructureBeginId), 0x80 };
		Decoder metaTruncated(truncatedMeta, sizeof(truncatedMeta));
		if (metaTruncated.ReadVersion(version) != ResultEnum::Success || metaTruncated.Next(entry) != ResultEnum::Truncated) return false;
		const uint8_t overflowMeta[] = { 1, static_cast<uint8_t>(MetaEnum::StructureBeginId),
			0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0x02 };
		Decoder metaOverflow(overflowMeta, sizeof(overflowMeta));
		if (metaOverflow.ReadVersion(version) != ResultEnum::Success || metaOverflow.Next(entry) != ResultEnum::ValueOutOfRange) return false;

		const uint8_t truncatedNumber[] = { 1, CounterCode, 0x80 };
		Decoder numberTruncated(truncatedNumber, sizeof(truncatedNumber));
		if (numberTruncated.ReadVersion(version) != ResultEnum::Success || numberTruncated.Next(entry) != ResultEnum::Truncated) return false;
		const uint8_t overflowNumber[] = { 1, CounterCode,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0x02 };
		Decoder numberOverflow(overflowNumber, sizeof(overflowNumber));
		if (numberOverflow.ReadVersion(version) != ResultEnum::Success || numberOverflow.Next(entry) != ResultEnum::ValueOutOfRange) return false;

		const uint8_t endAtRoot[] = { 1, static_cast<uint8_t>(MetaEnum::StructureEnd) };
		Decoder invalidEnd(endAtRoot, sizeof(endAtRoot));
		if (invalidEnd.ReadVersion(version) != ResultEnum::Success || invalidEnd.Next(entry) != ResultEnum::InvalidStructure) return false;
		const uint8_t separatorAtRoot[] = { 1, static_cast<uint8_t>(MetaEnum::StructureSeparator) };
		Decoder invalidSeparator(separatorAtRoot, sizeof(separatorAtRoot));
		if (invalidSeparator.ReadVersion(version) != ResultEnum::Success || invalidSeparator.Next(entry) != ResultEnum::InvalidStructure) return false;
		const uint8_t unclosed[] = { 1, static_cast<uint8_t>(MetaEnum::StructureBegin) };
		Decoder missingEnd(unclosed, sizeof(unclosed));
		if (missingEnd.ReadVersion(version) != ResultEnum::Success || missingEnd.Next(entry) != ResultEnum::Success
			|| missingEnd.Next(entry) != ResultEnum::Truncated) return false;
		return true;
	}

	inline bool AtomicWritesAndState()
	{
		uint8_t tooSmallBytes[] = { 0xaa };
		Encoder tooSmall(tooSmallBytes, sizeof(tooSmallBytes));
		if (tooSmall.WriteVersion(128) != ResultEnum::BufferTooSmall || tooSmall.GetSize() != 0 || tooSmallBytes[0] != 0xaa) return false;

		uint8_t bytes[] = { 0xaa,0xaa,0xaa };
		Encoder encoder(bytes, sizeof(bytes));
		if (encoder.WriteUnsigned(CounterCode, 1) != ResultEnum::InvalidState || encoder.GetSize() != 0
			|| encoder.WriteVersion(1) != ResultEnum::Success || encoder.WriteMeta(static_cast<MetaEnum>(5)) != ResultEnum::InvalidArgument
			|| encoder.WriteMeta(MetaEnum::StructureBeginId) != ResultEnum::InvalidArgument
			|| encoder.WriteUnsigned(static_cast<uint8_t>(MetaEnum::StructureBeginId), 1) != ResultEnum::InvalidArgument
			|| encoder.GetSize() != 1 || bytes[1] != 0xaa || bytes[2] != 0xaa
			|| encoder.WriteMeta(MetaEnum::StructureEnd) != ResultEnum::InvalidStructure || encoder.GetSize() != 1) return false;

		uint8_t entryBytes[] = { 0xaa,0xaa };
		Encoder entryTooSmall(entryBytes, sizeof(entryBytes));
		if (entryTooSmall.WriteVersion(1) != ResultEnum::Success
			|| entryTooSmall.WriteUnsigned(CounterCode, 128) != ResultEnum::BufferTooSmall
			|| entryTooSmall.GetSize() != 1 || entryBytes[1] != 0xaa) return false;

		uint8_t nestedBytes[8]{};
		Encoder nested(nestedBytes, sizeof(nestedBytes));
		if (nested.WriteVersion(1) != ResultEnum::Success || nested.WriteMeta(MetaEnum::StructureBegin) != ResultEnum::Success
			|| nested.Finish() != ResultEnum::InvalidStructure || nested.WriteMeta(MetaEnum::StructureEnd) != ResultEnum::Success
			|| nested.Finish() != ResultEnum::Success) return false;
		return nested.WriteUnsigned(CounterCode, 1) == ResultEnum::InvalidState;
	}

	inline bool FixedBuffers()
	{
		FixedEncoder<8> encoder;
		static_assert(FixedEncoder<8>::GetCapacity() == 8, "Fixed encoder capacity mismatch.");
		if (encoder.GetSize() != 0 || encoder.WriteVersion(1) != ResultEnum::Success
			|| encoder.WriteUnsigned(CounterCode, 128) != ResultEnum::Success || encoder.Finish() != ResultEnum::Success) return false;
		const uint8_t expected[] = { 1, CounterCode, 0x80, 1 };
		if (!EqualBytes(encoder.GetData(), encoder.GetSize(), expected, sizeof(expected))) return false;

		FixedDecoder<8> decoder;
		EntryStruct entry{};
		if (decoder.Next(entry) != ResultEnum::InvalidState) return false;
		memcpy(decoder.GetData(), encoder.GetData(), encoder.GetSize());
		if (decoder.SetSize(encoder.GetSize()) != ResultEnum::Success
			|| decoder.SetSize(decoder.GetCapacity() + 1) != ResultEnum::BufferTooSmall) return false;
		uint64_t version = 0, value = 0;
		return decoder.ReadVersion(version) == ResultEnum::Success && version == 1
			&& decoder.Next(entry) == ResultEnum::Success && Decoder::ReadUnsigned(entry, value) == ResultEnum::Success && value == 128
			&& decoder.Next(entry) == ResultEnum::End;
	}

	inline bool VariablePayloadGolden()
	{
		const uint8_t textCode = static_cast<uint8_t>(NumericEnum::Utf8);
		const uint8_t arrayCode = static_cast<uint8_t>(NumericEnum::ByteArray);
		const char text[] = { 'A', static_cast<char>(0xc3), static_cast<char>(0xa9), 0 };
		const uint8_t binary[] = { 0, 0xff, 0x80 };
		uint8_t bytes[24]{};
		Encoder encoder(bytes, sizeof(bytes));
		if (encoder.WriteVersion(1) != ResultEnum::Success
			|| encoder.WriteText(text, sizeof(text)) != ResultEnum::Success
			|| encoder.WriteByteArray(binary, sizeof(binary)) != ResultEnum::Success
			|| encoder.WriteText(nullptr, 0) != ResultEnum::Success
			|| encoder.WriteByteArray(nullptr, 0) != ResultEnum::Success
			|| encoder.WriteUnsigned(CounterCode, 42) != ResultEnum::Success
			|| encoder.Finish() != ResultEnum::Success) return false;
		const uint8_t expected[] = { 1, textCode, 4, 'A', 0xc3, 0xa9, 0, arrayCode, 3, 0, 0xff, 0x80,
			textCode, 0, arrayCode, 0, CounterCode, 42 };
		if (!EqualBytes(bytes, encoder.GetSize(), expected, sizeof(expected))) return false;
		Decoder decoder(bytes, encoder.GetSize());
		uint64_t version = 0, value = 0;
		EntryStruct entry{};
		if (decoder.ReadVersion(version) != ResultEnum::Success || version != 1
			|| decoder.Next(entry) != ResultEnum::Success || entry.Type != EntryTypeEnum::Bytes
			|| entry.Code != textCode || entry.Size != 4 || entry.Data != bytes + 3
			|| memcmp(entry.Data, text, sizeof(text)) != 0
			|| Decoder::ReadUnsigned(entry, value) != ResultEnum::InvalidArgument
			|| decoder.Next(entry) != ResultEnum::Success || entry.Type != EntryTypeEnum::Bytes
			|| entry.Code != arrayCode || entry.Size != 3 || memcmp(entry.Data, binary, sizeof(binary)) != 0
			|| decoder.Next(entry) != ResultEnum::Success || entry.Code != textCode || entry.Size != 0
			|| decoder.Next(entry) != ResultEnum::Success || entry.Code != arrayCode || entry.Size != 0
			|| decoder.Next(entry) != ResultEnum::Success || entry.Code != CounterCode
			|| Decoder::ReadUnsigned(entry, value) != ResultEnum::Success || value != 42) return false;
		return decoder.Next(entry) == ResultEnum::End;
	}

	inline bool VariablePayloadLimits()
	{
		uint8_t buffer[260]{};
		for (size_t i = 0; i < 255; ++i) buffer[i + 3] = static_cast<uint8_t>(i);
		Encoder encoder(buffer, sizeof(buffer));
		if (encoder.WriteVersion(1) != ResultEnum::Success
			|| encoder.WriteByteArray(buffer + 3, 255) != ResultEnum::Success
			|| encoder.WriteUnsigned(CounterCode, 7) != ResultEnum::Success
			|| encoder.Finish() != ResultEnum::Success) return false;
		if (buffer[1] != static_cast<uint8_t>(NumericEnum::ByteArray) || buffer[2] != 255) return false;
		Decoder decoder(buffer, encoder.GetSize());
		uint64_t version = 0, value = 0;
		EntryStruct entry{};
		if (decoder.ReadVersion(version) != ResultEnum::Success || decoder.Next(entry) != ResultEnum::Success
			|| entry.Type != EntryTypeEnum::Bytes || entry.Code != static_cast<uint8_t>(NumericEnum::ByteArray)
			|| entry.Size != 255 || entry.Data != buffer + 3) return false;
		for (size_t i = 0; i < 255; ++i) if (entry.Data[i] != static_cast<uint8_t>(i)) return false;
		if (decoder.Next(entry) != ResultEnum::Success || entry.Code != CounterCode
			|| Decoder::ReadUnsigned(entry, value) != ResultEnum::Success || value != 7
			|| decoder.Next(entry) != ResultEnum::End) return false;

		const size_t lengths[] = { 0, 1, 127, 128, 255 };
		for (uint8_t kind = 0; kind < 2; ++kind)
		{
			for (size_t length : lengths)
			{
				for (size_t i = 0; i < length; ++i) buffer[i + 3] = 'x';
				Encoder writer(buffer, sizeof(buffer));
				if (writer.WriteVersion(1) != ResultEnum::Success) return false;
				const ResultEnum result = kind == 0
					? writer.WriteText(reinterpret_cast<const char*>(buffer + 3), length)
					: writer.WriteByteArray(buffer + 3, length);
				if (result != ResultEnum::Success || writer.Finish() != ResultEnum::Success
					|| writer.GetSize() != length + 3 || buffer[2] != length) return false;
				Decoder reader(buffer, writer.GetSize());
				if (reader.ReadVersion(version) != ResultEnum::Success || reader.Next(entry) != ResultEnum::Success
					|| entry.Type != EntryTypeEnum::Bytes || entry.Size != length
					|| entry.Code != static_cast<uint8_t>(kind == 0 ? NumericEnum::Utf8 : NumericEnum::ByteArray)) return false;
				for (size_t i = 0; i < length; ++i) if (entry.Data[i] != 'x') return false;
				if (reader.Next(entry) != ResultEnum::End) return false;
			}
		}

		uint8_t overlap[] = { 0xaa, 'a', 'b', 'c', 0xaa, 0xaa, 0xaa };
		Encoder overlapping(overlap, sizeof(overlap));
		if (overlapping.WriteVersion(1) != ResultEnum::Success
			|| overlapping.WriteText(reinterpret_cast<const char*>(overlap + 1), 3) != ResultEnum::Success) return false;
		const uint8_t expected[] = { 1, static_cast<uint8_t>(NumericEnum::Utf8), 3, 'a', 'b', 'c' };
		return EqualBytes(overlap, overlapping.GetSize(), expected, sizeof(expected));
	}

	inline bool VariablePayloadErrors()
	{
		uint8_t bytes[8];
		memset(bytes, 0xaa, sizeof(bytes));
		Encoder encoder(bytes, sizeof(bytes));
		const uint8_t value[] = { 1, 2, 3, 4, 5, 6 };
		const uint8_t textCode = static_cast<uint8_t>(NumericEnum::Utf8);
		const uint8_t arrayCode = static_cast<uint8_t>(NumericEnum::ByteArray);
		if (encoder.WriteText("x", 1) != ResultEnum::InvalidState || encoder.WriteVersion(1) != ResultEnum::Success
			|| encoder.WriteText(nullptr, 1) != ResultEnum::InvalidArgument
			|| encoder.WriteByteArray(nullptr, 1) != ResultEnum::InvalidArgument
			|| encoder.WriteText("x", 256) != ResultEnum::ValueOutOfRange
			|| encoder.WriteByteArray(value, 256) != ResultEnum::ValueOutOfRange
			|| encoder.WriteByteArray(value, sizeof(value)) != ResultEnum::BufferTooSmall
			|| encoder.WriteUnsigned(textCode, 1) != ResultEnum::InvalidArgument
			|| encoder.WriteSigned(arrayCode, 1) != ResultEnum::InvalidArgument
			|| encoder.WriteUnsigned(arrayCode, 1) != ResultEnum::InvalidArgument
			|| encoder.WriteSigned(textCode, 1) != ResultEnum::InvalidArgument
			|| encoder.GetSize() != 1 || bytes[0] != 1) return false;
		for (size_t i = 1; i < sizeof(bytes); ++i) if (bytes[i] != 0xaa) return false;
		if (encoder.Finish() != ResultEnum::Success || encoder.WriteText(nullptr, 0) != ResultEnum::InvalidState
			|| encoder.WriteByteArray(nullptr, 0) != ResultEnum::InvalidState) return false;

		const uint8_t complete[] = { 1, arrayCode, 3, 0, 0xff, 0x80 };
		for (size_t length = 2; length < sizeof(complete); ++length)
		{
			Decoder truncated(complete, length);
			uint64_t version = 0;
			EntryStruct entry{ EntryTypeEnum::Meta, 99, 99, nullptr, 99 };
			if (truncated.ReadVersion(version) != ResultEnum::Success
				|| truncated.Next(entry) != ResultEnum::Truncated || truncated.Next(entry) != ResultEnum::Truncated
				|| entry.Type != EntryTypeEnum::Meta || entry.Code != 99 || entry.Size != 99) return false;
		}
		return true;
	}

	inline bool VariablePayloadFixedBuffers()
	{
		FixedEncoder<6> encoder;
		if (encoder.WriteVersion(1) != ResultEnum::Success || encoder.WriteText("abc", 3) != ResultEnum::Success
			|| encoder.Finish() != ResultEnum::Success) return false;
		FixedDecoder<6> decoder;
		memcpy(decoder.GetData(), encoder.GetData(), encoder.GetSize());
		uint64_t version = 0;
		EntryStruct entry{};
		return decoder.SetSize(encoder.GetSize()) == ResultEnum::Success
			&& decoder.ReadVersion(version) == ResultEnum::Success && decoder.Next(entry) == ResultEnum::Success
			&& entry.Type == EntryTypeEnum::Bytes && entry.Code == static_cast<uint8_t>(NumericEnum::Utf8)
			&& entry.Size == 3 && memcmp(entry.Data, "abc", 3) == 0 && decoder.Next(entry) == ResultEnum::End;
	}

	inline bool VariablePayloads()
	{
		return VariablePayloadGolden() && VariablePayloadLimits() && VariablePayloadErrors() && VariablePayloadFixedBuffers();
	}

	inline bool LayoutGoldenVectors()
	{
		if (FixedComponentCount(static_cast<uint8_t>(NumericEnum::Vector2XY)) != 2
			|| FixedComponentCount(static_cast<uint8_t>(NumericEnum::GeoLatLonE7)) != 2
			|| FixedComponentCount(static_cast<uint8_t>(NumericEnum::Vector3XYZ)) != 3
			|| FixedComponentCount(static_cast<uint8_t>(NumericEnum::EulerCentiDegRPY)) != 3
			|| FixedComponentCount(static_cast<uint8_t>(NumericEnum::DateYMD)) != 3
			|| FixedComponentCount(static_cast<uint8_t>(NumericEnum::Vector4XYZW)) != 4
			|| FixedComponentCount(static_cast<uint8_t>(NumericEnum::QuaternionQ15XYZW)) != 4
			|| FixedComponentCount(CounterCode) != 0
			|| FixedComponentCount(0) != 0) return false;
		for (uint16_t code = 0; code <= UINT8_MAX; ++code)
		{
			const uint8_t expected = (code >= WireBand::Layout2Begin && code <= WireBand::Layout2End) ? 2
				: (code >= WireBand::Layout3Begin && code <= WireBand::Layout3End) ? 3
				: (code >= WireBand::Layout4Begin && code <= WireBand::Layout4End) ? 4 : 0;
			if (FixedComponentCount(static_cast<uint8_t>(code)) != expected) return false;
		}
		const int64_t euler[] = { -65, 0, 64 };
		const int64_t quaternion[] = { -1, 0, 1, 128 };
		const uint8_t eulerCode = static_cast<uint8_t>(NumericEnum::EulerCentiDegRPY);
		const uint8_t quaternionCode = static_cast<uint8_t>(NumericEnum::QuaternionQ15XYZW);
		uint8_t bytes[32]{};
		Encoder encoder(bytes, sizeof(bytes));
		if (encoder.WriteVersion(1) != ResultEnum::Success
			|| encoder.WriteSignedLayout(eulerCode, euler, 3) != ResultEnum::Success
			|| encoder.WriteSignedLayout(quaternionCode, quaternion, 4) != ResultEnum::Success
			|| encoder.Finish() != ResultEnum::Success) return false;
		const uint8_t expected[] = { 1, eulerCode, 0xbf, 0x7f, 0, 0xc0, 0, quaternionCode, 0x7f, 0, 1, 0x80, 1 };
		if (!EqualBytes(bytes, encoder.GetSize(), expected, sizeof(expected))) return false;
		Decoder decoder(bytes, encoder.GetSize());
		uint64_t version = 0;
		EntryStruct entry{};
		int64_t values[4]{};
		if (decoder.ReadVersion(version) != ResultEnum::Success || version != 1
			|| decoder.Next(entry) != ResultEnum::Success || entry.Type != EntryTypeEnum::Layout
			|| entry.Code != eulerCode || entry.Parameter != 3 || entry.Data != bytes + 2 || entry.Size != 5
			|| Decoder::ReadSignedLayout(entry, values, 3) != ResultEnum::Success) return false;
		for (uint8_t i = 0; i < 3; ++i) if (values[i] != euler[i]) return false;
		if (decoder.Next(entry) != ResultEnum::Success || entry.Type != EntryTypeEnum::Layout
			|| entry.Code != quaternionCode || entry.Parameter != 4 || entry.Data != bytes + 8 || entry.Size != 5
			|| Decoder::ReadSignedLayout(entry, values, 4) != ResultEnum::Success) return false;
		for (uint8_t i = 0; i < 4; ++i) if (values[i] != quaternion[i]) return false;
		return decoder.Next(entry) == ResultEnum::End;
	}

	inline bool LayoutEndpoints()
	{
		const uint8_t layoutCodes[] = { static_cast<uint8_t>(NumericEnum::Vector2XY),
			static_cast<uint8_t>(NumericEnum::Vector3XYZ), static_cast<uint8_t>(NumericEnum::Vector4XYZW) };
		const uint64_t unsignedValues[] = { 0, UINT64_MAX, 128, 127 };
		const int64_t signedValues[] = { INT64_MIN, INT64_MAX, -65, 64 };
		for (uint8_t count = 2; count <= 4; ++count)
		{
			uint8_t bytes[96]{};
			Encoder encoder(bytes, sizeof(bytes));
			const uint8_t code = layoutCodes[count - 2];
			if (encoder.WriteVersion(1) != ResultEnum::Success
				|| encoder.WriteUnsignedLayout(code, unsignedValues, count) != ResultEnum::Success
				|| encoder.WriteSignedLayout(code, signedValues, count) != ResultEnum::Success
				|| encoder.Finish() != ResultEnum::Success) return false;
			Decoder decoder(bytes, encoder.GetSize());
			uint64_t version = 0, decodedUnsigned[4]{};
			int64_t decodedSigned[4]{};
			EntryStruct entry{};
			if (decoder.ReadVersion(version) != ResultEnum::Success
				|| decoder.Next(entry) != ResultEnum::Success || entry.Type != EntryTypeEnum::Layout
				|| entry.Code != code || entry.Parameter != count
				|| Decoder::ReadUnsignedLayout(entry, decodedUnsigned, count) != ResultEnum::Success) return false;
			for (uint8_t i = 0; i < count; ++i) if (decodedUnsigned[i] != unsignedValues[i]) return false;
			if (decoder.Next(entry) != ResultEnum::Success || entry.Type != EntryTypeEnum::Layout
				|| entry.Code != code || entry.Parameter != count
				|| Decoder::ReadSignedLayout(entry, decodedSigned, count) != ResultEnum::Success) return false;
			for (uint8_t i = 0; i < count; ++i) if (decodedSigned[i] != signedValues[i]) return false;
			if (decoder.Next(entry) != ResultEnum::End) return false;
		}
		return true;
	}

	inline bool LayoutErrors()
	{
		const uint8_t layoutCode = static_cast<uint8_t>(NumericEnum::Vector2XY);
		const uint64_t unsignedValues[] = { 1, 128, UINT64_MAX, 0, 7 };
		const int64_t signedValues[] = { 1, -65, INT64_MIN, 0, 7 };
		uint8_t bytes[32];
		memset(bytes, 0xaa, sizeof(bytes));
		Encoder encoder(bytes, sizeof(bytes));
		if (encoder.WriteUnsignedLayout(layoutCode, unsignedValues, 2) != ResultEnum::InvalidState
			|| encoder.WriteSignedLayout(layoutCode, signedValues, 2) != ResultEnum::InvalidState
			|| encoder.GetSize() != 0 || encoder.WriteVersion(1) != ResultEnum::Success
			|| encoder.WriteUnsigned(layoutCode, 1) != ResultEnum::InvalidArgument
			|| encoder.WriteSigned(layoutCode, 1) != ResultEnum::InvalidArgument) return false;
		for (uint8_t code = 0; code < static_cast<uint8_t>(MetaEnum::EnumCount); ++code)
			if (encoder.WriteUnsignedLayout(code, unsignedValues, 2) != ResultEnum::InvalidArgument
				|| encoder.WriteSignedLayout(code, signedValues, 2) != ResultEnum::InvalidArgument) return false;
		for (uint8_t count = 0; count <= 5; ++count)
			if (count != 2 && (encoder.WriteUnsignedLayout(layoutCode, unsignedValues, count) != ResultEnum::InvalidArgument
				|| encoder.WriteSignedLayout(layoutCode, signedValues, count) != ResultEnum::InvalidArgument)) return false;
		if (encoder.WriteUnsignedLayout(static_cast<uint8_t>(NumericEnum::Vector3XYZ), unsignedValues, 2) != ResultEnum::InvalidArgument
			|| encoder.WriteSignedLayout(static_cast<uint8_t>(NumericEnum::Vector4XYZW), signedValues, 3) != ResultEnum::InvalidArgument
			|| encoder.WriteUnsignedLayout(CounterCode, unsignedValues, 2) != ResultEnum::InvalidArgument
			|| encoder.WriteSignedLayout(250, signedValues, 2) != ResultEnum::InvalidArgument
			|| encoder.WriteUnsignedLayout(layoutCode, nullptr, 2) != ResultEnum::InvalidArgument
			|| encoder.WriteSignedLayout(layoutCode, nullptr, 2) != ResultEnum::InvalidArgument
			|| encoder.GetSize() != 1 || bytes[0] != 1) return false;
		for (size_t i = 1; i < sizeof(bytes); ++i) if (bytes[i] != 0xaa) return false;
		if (encoder.Finish() != ResultEnum::Success
			|| encoder.WriteUnsignedLayout(layoutCode, unsignedValues, 2) != ResultEnum::InvalidState
			|| encoder.WriteSignedLayout(layoutCode, signedValues, 2) != ResultEnum::InvalidState) return false;
		for (size_t capacity = 1; capacity < 4; ++capacity)
		{
			uint8_t small[5];
			memset(small, 0xaa, sizeof(small));
			Encoder limited(small, capacity);
			if (limited.WriteVersion(1) != ResultEnum::Success
				|| limited.WriteUnsignedLayout(layoutCode, unsignedValues, 2) != ResultEnum::BufferTooSmall
				|| limited.WriteSignedLayout(layoutCode, signedValues, 2) != ResultEnum::BufferTooSmall
				|| limited.GetSize() != 1 || small[0] != 1) return false;
			for (size_t i = 1; i < sizeof(small); ++i) if (small[i] != 0xaa) return false;
		}

		const uint8_t complete[] = { 1, static_cast<uint8_t>(NumericEnum::Vector4XYZW), 1, 0x80, 1, 2, 3 };
		for (size_t length = 2; length < sizeof(complete); ++length)
		{
			Decoder truncated(complete, length);
			uint64_t version = 0;
			EntryStruct entry{};
			if (truncated.ReadVersion(version) != ResultEnum::Success
				|| truncated.Next(entry) != ResultEnum::Truncated
				|| truncated.Next(entry) != ResultEnum::Truncated) return false;
		}

		uint8_t retryBytes[] = { 1, layoutCode, 1, 0x80 };
		Decoder retry(retryBytes, sizeof(retryBytes));
		uint64_t version = 0, retriedValues[2]{};
		EntryStruct entry{};
		if (retry.Next(entry) != ResultEnum::InvalidState || retry.ReadVersion(version) != ResultEnum::Success
			|| retry.Next(entry) != ResultEnum::Truncated || retry.Next(entry) != ResultEnum::Truncated) return false;
		retryBytes[3] = 2;
		if (retry.Next(entry) != ResultEnum::Success || entry.Type != EntryTypeEnum::Layout
			|| entry.Code != layoutCode || entry.Parameter != 2
			|| Decoder::ReadUnsignedLayout(entry, retriedValues, 2) != ResultEnum::Success
			|| retriedValues[0] != 1 || retriedValues[1] != 2 || retry.Next(entry) != ResultEnum::End) return false;

		uint8_t malformedBytes[] = { 1, layoutCode, 1, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x02 };
		Decoder malformed(malformedBytes, sizeof(malformedBytes));
		if (malformed.ReadVersion(version) != ResultEnum::Success
			|| malformed.Next(entry) != ResultEnum::ValueOutOfRange
			|| malformed.Next(entry) != ResultEnum::ValueOutOfRange) return false;
		malformedBytes[12] = 1;
		if (malformed.Next(entry) != ResultEnum::Success || entry.Type != EntryTypeEnum::Layout
			|| entry.Code != layoutCode || entry.Parameter != 2
			|| Decoder::ReadUnsignedLayout(entry, retriedValues, 2) != ResultEnum::Success
			|| retriedValues[0] != 1 || retriedValues[1] != UINT64_MAX || malformed.Next(entry) != ResultEnum::End) return false;
		return true;
	}

	inline bool LayoutReaderErrors()
	{
		const uint8_t layoutCode = static_cast<uint8_t>(NumericEnum::Vector2XY);
		const uint8_t unsignedOverflow[] = { 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x02 };
		const uint8_t signedOverflow[] = { 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x01 };
		const uint8_t malformed[] = { 0x80 }, trailing[] = { 1, 2, 3 }, valid[] = { 1, 2 };
		EntryStruct badUnsigned{ EntryTypeEnum::Layout, layoutCode, 2, unsignedOverflow, sizeof(unsignedOverflow) };
		EntryStruct badSigned{ EntryTypeEnum::Layout, layoutCode, 2, signedOverflow, sizeof(signedOverflow) };
		EntryStruct bad{ EntryTypeEnum::Layout, layoutCode, 2, malformed, sizeof(malformed) };
		EntryStruct extra{ EntryTypeEnum::Layout, layoutCode, 2, trailing, sizeof(trailing) };
		EntryStruct good{ EntryTypeEnum::Layout, layoutCode, 2, valid, sizeof(valid) };
		EntryStruct scalar{ EntryTypeEnum::Numeric, layoutCode, 2, valid, sizeof(valid) };
		uint64_t unsignedResult[] = { 91, 92, 93 };
		int64_t signedResult[] = { 91, 92, 93 };
		if (Decoder::ReadUnsignedLayout(badUnsigned, unsignedResult, 2) == ResultEnum::Success
			|| Decoder::ReadSignedLayout(badSigned, signedResult, 2) == ResultEnum::Success
			|| Decoder::ReadUnsignedLayout(bad, unsignedResult, 2) == ResultEnum::Success
			|| Decoder::ReadSignedLayout(bad, signedResult, 2) == ResultEnum::Success
			|| Decoder::ReadUnsignedLayout(extra, unsignedResult, 2) == ResultEnum::Success
			|| Decoder::ReadSignedLayout(extra, signedResult, 2) == ResultEnum::Success
			|| Decoder::ReadUnsignedLayout(good, unsignedResult, 3) == ResultEnum::Success
			|| Decoder::ReadSignedLayout(good, signedResult, 1) == ResultEnum::Success
			|| Decoder::ReadUnsignedLayout(good, nullptr, 2) == ResultEnum::Success
			|| Decoder::ReadSignedLayout(good, nullptr, 2) == ResultEnum::Success
			|| Decoder::ReadUnsignedLayout(scalar, unsignedResult, 2) == ResultEnum::Success
			|| Decoder::ReadSignedLayout(scalar, signedResult, 2) == ResultEnum::Success) return false;
		for (uint8_t i = 0; i < 3; ++i)
			if (unsignedResult[i] != 91 + i || signedResult[i] != 91 + i) return false;
		return true;
	}

	inline bool LayoutFixedBuffers()
	{
		const uint8_t code = static_cast<uint8_t>(NumericEnum::Vector2XY);
		const uint64_t values[] = { 1, 128 };
		FixedEncoder<4> limited;
		if (limited.WriteVersion(1) != ResultEnum::Success
			|| limited.WriteUnsignedLayout(code, values, 2) != ResultEnum::BufferTooSmall
			|| limited.GetSize() != 1) return false;
		FixedEncoder<7> encoder;
		if (encoder.WriteVersion(1) != ResultEnum::Success
			|| encoder.WriteUnsignedLayout(code, values, 2) != ResultEnum::Success
			|| encoder.WriteUnsigned(CounterCode, 7) != ResultEnum::Success || encoder.Finish() != ResultEnum::Success) return false;
		const uint8_t expected[] = { 1, code, 1, 0x80, 1, CounterCode, 7 };
		if (!EqualBytes(encoder.GetData(), encoder.GetSize(), expected, sizeof(expected))) return false;
		FixedDecoder<7> decoder;
		memcpy(decoder.GetData(), encoder.GetData(), encoder.GetSize());
		if (decoder.SetSize(encoder.GetSize()) != ResultEnum::Success) return false;
		uint64_t version = 0, result[2]{}, value = 0;
		EntryStruct entry{};
		if (decoder.ReadVersion(version) != ResultEnum::Success
			|| decoder.Next(entry) != ResultEnum::Success || entry.Type != EntryTypeEnum::Layout
			|| entry.Code != code || entry.Parameter != 2 || entry.Size != 3
			|| Decoder::ReadUnsignedLayout(entry, result, 2) != ResultEnum::Success || result[0] != 1 || result[1] != 128
			|| decoder.Next(entry) != ResultEnum::Success || entry.Code != CounterCode
			|| Decoder::ReadUnsigned(entry, value) != ResultEnum::Success || value != 7 || decoder.Next(entry) != ResultEnum::End) return false;
		return true;
	}

	inline bool FixedLayouts()
	{
		return LayoutGoldenVectors() && LayoutEndpoints() && LayoutErrors() && LayoutReaderErrors() && LayoutFixedBuffers();
	}
}
#endif
