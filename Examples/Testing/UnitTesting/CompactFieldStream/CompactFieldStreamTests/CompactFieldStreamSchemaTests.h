#ifndef COMPACT_FIELD_STREAM_SCHEMA_TESTS_H
#define COMPACT_FIELD_STREAM_SCHEMA_TESTS_H
#include <InertiaModel.h>
#include <string.h>

namespace CompactFieldStreamSchemaTests
{
	using namespace Inertia::Components::CompactFieldStream;
	struct Child
	{
		uint8_t u;
		int8_t s;
	};
	struct Report
	{
		uint16_t counter;
		Child child;
		uint16_t unmapped;
	};
	using Mapping = Schema::Object<
		Report, 7, Schema::Scalar<Report, uint16_t, &Report::counter, 200>,
		Schema::Structure<Report, Child, &Report::child, 400, Schema::Scalar<Child, uint8_t, &Child::u, 201>,
		Schema::Scalar<Child, int8_t, &Child::s, 202>>>;
	struct Wide
	{
		uint64_t u;
		int64_t s;
	};
	using WideMapping = Schema::Object<Wide, 1, Schema::Scalar<Wide, uint64_t, &Wide::u, 200>,
		Schema::Scalar<Wide, int64_t, &Wide::s, 201>>;
	inline bool WideRoundTrip(const Wide& source)
	{
		FixedEncoder<32> encoder;
		if (!WideMapping::Encode(encoder, source).IsSuccess())
			return false;
		Wide result = {};
		Decoder decoder(encoder.GetData(), encoder.GetSize());
		return WideMapping::Decode(decoder, result).IsSuccess() && result.u == source.u && result.s == source.s;
	}

	inline bool Unchanged(const Report& r)
	{
		return r.counter == 123 && r.child.u == 45 && r.child.s == -12 && r.unmapped == 999;
	}
	inline bool Failure(const uint8_t* data, size_t size, Schema::Status status, ResultEnum codec = ResultEnum::Success)
	{
		Report r = { 123,{ 45, -12 }, 999 };
		Decoder decoder(data, size);
		const Schema::Result result = Mapping::Decode(decoder, r);
		return result.Code == status && (status != Schema::Status::CodecError || result.CodecResult == codec) &&
			Unchanged(r);
	}
	struct NonCopyable
	{
		uint16_t counter = 0;
		NonCopyable() = default;
		NonCopyable(const NonCopyable&) = delete;
		NonCopyable& operator=(const NonCopyable&) = delete;
	};
	using DirectMapping = Schema::Object<NonCopyable, 7,
		Schema::Scalar<NonCopyable, uint16_t, &NonCopyable::counter, 200>>;

	inline bool HostedDecode()
	{
		const uint8_t valid[] = { 7, 200, 42 };
		Schema::ObjectDecoder<DirectMapping> host;
		Decoder decoder(valid, sizeof(valid));
		if (host.Value.counter != 0 || !host.Decode(decoder).IsSuccess() || host.Value.counter != 42)
			return false;
		const uint8_t partial[] = { 7, 200, 42 };
		Schema::ObjectDecoder<Mapping> report;
		report.Value = { 123,{ 45, -12 }, 999 };
		Decoder partialDecoder(partial, sizeof(partial));
		const Schema::Result result = report.Decode(partialDecoder);
		if (result.Code != Schema::Status::UnexpectedEntry || report.Value.counter != 42 ||
			report.Value.child.u != 45 || report.Value.child.s != -12 || report.Value.unmapped != 999)
			return false;
		const uint8_t wrongVersion[] = { 8 };
		Decoder wrongDecoder(wrongVersion, sizeof(wrongVersion));
		return host.Decode(wrongDecoder).Code == Schema::Status::VersionMismatch && host.Value.counter == 42;
	}

	inline bool EntryMatching()
	{
		const uint8_t data[] = { 7, 200, 42, 201, 1, 202, 2 };
		Decoder decoder(data, sizeof(data));
		uint64_t version;
		EntryStruct entry{};
		ResultEnum result = ResultEnum::InvalidArgument;
		if (decoder.ReadVersion(version) != ResultEnum::Success ||
			!Next<EntryTypeEnum::Numeric, 200>(decoder, entry, &result) || result != ResultEnum::Success ||
			Next<EntryTypeEnum::Meta, 201>(decoder, entry, &result) || result != ResultEnum::Success || entry.Code != 201 ||
			Next<EntryTypeEnum::Numeric, 203>(decoder, entry) || entry.Code != 202 ||
			Next<EntryTypeEnum::Numeric, 200>(decoder, entry, &result) || result != ResultEnum::End)
			return false;
		const uint8_t truncated[] = { 7, 200, 0x80 };
		Decoder broken(truncated, sizeof(truncated));
		if (broken.ReadVersion(version) != ResultEnum::Success ||
			Next<EntryTypeEnum::Numeric, 200>(broken, entry, &result) || result != ResultEnum::Truncated)
			return false;
		return !Next<EntryTypeEnum::Numeric, 200>(broken, entry, &result) && result == ResultEnum::Truncated;
	}

	struct CustomChildCodec
	{
		static Schema::Result Write(Encoder& encoder, const Child& value)
		{
			ResultEnum result = encoder.BeginStructure(400);
			if (result == ResultEnum::Success)
				result = encoder.WriteUnsigned(201, value.u);
			if (result == ResultEnum::Success)
				result = encoder.WriteSigned(202, value.s);
			if (result == ResultEnum::Success)
				result = encoder.EndStructure();
			return Schema::FromCodec(result);
		}
		static Schema::Result Read(Decoder& decoder, Child& value)
		{
			using ChildFields = Schema::Fields<
				Schema::Scalar<Child, uint8_t, &Child::u, 201>,
				Schema::Scalar<Child, int8_t, &Child::s, 202>>;
			EntryStruct entry{};
			Schema::Result result = Schema::Detail::Expect<EntryTypeEnum::Meta,
				static_cast<uint8_t>(MetaEnum::StructureBeginId)>(decoder, entry);
			if (result.IsSuccess() && entry.Parameter != 400)
				return { Schema::Status::UnexpectedEntry, ResultEnum::Success };
			if (result.IsSuccess())
				result = ChildFields::Read(decoder, value);
			if (result.IsSuccess())
				result = Schema::Detail::Expect<EntryTypeEnum::Meta,
				static_cast<uint8_t>(MetaEnum::StructureEnd)>(decoder, entry);
			return result;
		}
	};
	using CustomMapping = Schema::Object<
		Report, 7, Schema::Scalar<Report, uint16_t, &Report::counter, 200>,
		Schema::Custom<Report, Child, &Report::child, CustomChildCodec>>;

	inline bool CustomAndBufferOverloads()
	{
		const Report source = { 65535,{ 255, -128 }, 0 };
		const uint8_t expected[] = { 7, 200, 0xff, 0xff, 3, 3, 0x90, 3, 201, 0xff, 1, 202, 0x80, 0x7f, 1 };
		uint8_t buffer[32]{};
		size_t size = 0;
		if (!CustomMapping::Encode(buffer, sizeof(buffer), source, size).IsSuccess() || size != sizeof(expected) ||
			memcmp(buffer, expected, sizeof(expected)) != 0)
			return false;
		Report decoded = { 0,{ 0, 0 }, 999 };
		if (!CustomMapping::Decode(buffer, size, decoded).IsSuccess() || decoded.counter != source.counter ||
			decoded.child.u != source.child.u || decoded.child.s != source.child.s || decoded.unmapped != 999)
			return false;
		Report direct = { 0,{ 0, 0 }, 777 };
		if (!CustomMapping::DecodeInto(buffer, size, direct).IsSuccess() || direct.counter != source.counter ||
			direct.child.u != source.child.u || direct.child.s != source.child.s || direct.unmapped != 777)
			return false;
		uint8_t tiny[1]{};
		size = 99;
		const Schema::Result shortResult = CustomMapping::Encode(tiny, sizeof(tiny), source, size);
		return shortResult.Code == Schema::Status::CodecError &&
			shortResult.CodecResult == ResultEnum::BufferTooSmall && size == 0;
	}

	inline bool Run()
	{
		if (!HostedDecode() || !EntryMatching() || !CustomAndBufferOverloads())
			return false;
		const Wide minimum = { UINT64_MAX, INT64_MIN };
		const Wide maximum = { 0, INT64_MAX };
		if (!WideRoundTrip(minimum) || !WideRoundTrip(maximum))
			return false;
		const Report source = { 65535,{ 255, -128 }, 0 };
		const uint8_t expected[] = { 7, 200, 0xff, 0xff, 3, 3, 0x90, 3, 201, 0xff, 1, 202, 0x80, 0x7f, 1 };
		FixedEncoder<32> encoder;
		if (!Mapping::Encode(encoder, source).IsSuccess() || encoder.GetSize() != sizeof(expected) ||
			memcmp(encoder.GetData(), expected, sizeof(expected)))
			return false;
		Report decoded = { 0,{ 0, 0 }, 999 };
		Decoder decoder(expected, sizeof(expected));
		if (!Mapping::Decode(decoder, decoded).IsSuccess() || decoded.counter != source.counter ||
			decoded.child.u != source.child.u || decoded.child.s != source.child.s || decoded.unmapped != 999)
			return false;
		Schema::ObjectDecoder<Mapping> hosted;
		hosted.Value.unmapped = 999;
		Decoder hostedCodec(expected, sizeof(expected));
		if (!hosted.Decode(hostedCodec).IsSuccess() || hosted.Value.counter != source.counter ||
			hosted.Value.child.u != source.child.u || hosted.Value.child.s != source.child.s || hosted.Value.unmapped != 999)
			return false;
		uint8_t tiny[1];
		Encoder shortEncoder(tiny, sizeof(tiny));
		Schema::Result shortResult = Mapping::Encode(shortEncoder, source);
		if (shortResult.Code != Schema::Status::CodecError || shortResult.CodecResult != ResultEnum::BufferTooSmall)
			return false;
		const uint8_t wrongVersion[] = { 8 };
		const uint8_t missing[] = { 7 };
		const uint8_t badConcept[] = { 7, 200, 0, 3, 1, 201, 0, 202, 0, 1 };
		const uint8_t wrongOrder[] = { 7, 201, 0 };
		const uint8_t unsignedOverflow[] = { 7, 200, 0, 3, 0x90, 3, 201, 0x80, 2, 202, 0, 1 };
		const uint8_t signedOverflow[] = { 7, 200, 0, 3, 0x90, 3, 201, 0, 202, 0x80, 1, 1 };
		const uint8_t signedUnderflow[] = { 7, 200, 0, 3, 0x90, 3, 201, 0, 202, 0xff, 0x7e, 1 };
		const uint8_t trailing[] = { 7, 200, 0, 3, 0x90, 3, 201, 0, 202, 0, 1, 200, 0 };
		const uint8_t truncated[] = { 7, 200, 0, 3, 0x90 };
		return Failure(wrongVersion, sizeof(wrongVersion), Schema::Status::VersionMismatch) &&
			Failure(missing, sizeof(missing), Schema::Status::UnexpectedEntry) &&
			Failure(badConcept, sizeof(badConcept), Schema::Status::UnexpectedEntry) &&
			Failure(wrongOrder, sizeof(wrongOrder), Schema::Status::UnexpectedEntry) &&
			Failure(unsignedOverflow, sizeof(unsignedOverflow), Schema::Status::OutOfRange) &&
			Failure(signedOverflow, sizeof(signedOverflow), Schema::Status::OutOfRange) &&
			Failure(signedUnderflow, sizeof(signedUnderflow), Schema::Status::OutOfRange) &&
			Failure(trailing, sizeof(trailing), Schema::Status::UnexpectedEntry) &&
			Failure(truncated, sizeof(truncated), Schema::Status::CodecError, ResultEnum::Truncated);
	}
} // namespace CompactFieldStreamSchemaTests
#endif
