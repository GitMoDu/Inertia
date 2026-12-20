#ifndef _INERTIA_COMPONENTS_COMPACT_FIELD_STREAM_SCHEMA_h_
#define _INERTIA_COMPONENTS_COMPACT_FIELD_STREAM_SCHEMA_h_

#include "Codec.h"

namespace Inertia
{
	namespace Components
	{
		namespace CompactFieldStream
		{
			namespace Schema
			{
				enum class Status : uint8_t
				{
					Success,
					CodecError,
					VersionMismatch,
					UnexpectedEntry,
					OutOfRange
				};
				struct Result
				{
					Status Code;
					ResultEnum CodecResult;
					bool IsSuccess() const
					{
						return Code == Status::Success;
					}
				};

				inline Result FromCodec(ResultEnum result)
				{
					return {result == ResultEnum::Success ? Status::Success : Status::CodecError, result};
				}

				namespace Detail
				{
					template <typename T> struct Integer
					{
						static constexpr bool Value = false;
					};
					template <> struct Integer<signed char>
					{
						static constexpr bool Value = true;
					};
					template <> struct Integer<unsigned char>
					{
						static constexpr bool Value = true;
					};
					template <> struct Integer<short>
					{
						static constexpr bool Value = true;
					};
					template <> struct Integer<unsigned short>
					{
						static constexpr bool Value = true;
					};
					template <> struct Integer<int>
					{
						static constexpr bool Value = true;
					};
					template <> struct Integer<unsigned int>
					{
						static constexpr bool Value = true;
					};
					template <> struct Integer<long>
					{
						static constexpr bool Value = true;
					};
					template <> struct Integer<unsigned long>
					{
						static constexpr bool Value = true;
					};
					template <> struct Integer<long long>
					{
						static constexpr bool Value = true;
					};
					template <> struct Integer<unsigned long long>
					{
						static constexpr bool Value = true;
					};

					template <EntryTypeEnum type, uint8_t code>
					inline Result Expect(Decoder &decoder, EntryStruct &entry)
					{
						ResultEnum result;
						const bool matches = CompactFieldStream::Next<type, code>(decoder, entry, &result);
						if (result == ResultEnum::End)
							return {Status::UnexpectedEntry, result};
						if (result != ResultEnum::Success)
							return FromCodec(result);
						return {matches ? Status::Success : Status::UnexpectedEntry, result};
					}

					template <bool signedValue> struct IntegerCodec;
					template <> struct IntegerCodec<true>
					{
						template <typename T> static Result Write(Encoder &encoder, uint8_t code, T value)
						{
							return FromCodec(encoder.WriteSigned(code, static_cast<int64_t>(value)));
						}
						template <typename T> static Result Read(const EntryStruct &entry, T &target)
						{
							int64_t value = 0;
							const ResultEnum result = Decoder::ReadSigned(entry, value);
							if (result != ResultEnum::Success)
								return FromCodec(result);
							const int64_t maximum = INT64_MAX >> (64 - sizeof(T) * CHAR_BIT);
							if (value < -maximum - 1 || value > maximum)
								return {Status::OutOfRange, ResultEnum::Success};
							target = static_cast<T>(value);
							return FromCodec(ResultEnum::Success);
						}
					};
					template <> struct IntegerCodec<false>
					{
						template <typename T> static Result Write(Encoder &encoder, uint8_t code, T value)
						{
							return FromCodec(encoder.WriteUnsigned(code, static_cast<uint64_t>(value)));
						}
						template <typename T> static Result Read(const EntryStruct &entry, T &target)
						{
							uint64_t value = 0;
							const ResultEnum result = Decoder::ReadUnsigned(entry, value);
							if (result != ResultEnum::Success)
								return FromCodec(result);
							const uint64_t maximum = UINT64_MAX >> (64 - sizeof(T) * CHAR_BIT);
							if (value > maximum)
								return {Status::OutOfRange, ResultEnum::Success};
							target = static_cast<T>(value);
							return FromCodec(ResultEnum::Success);
						}
					};
				} // namespace Detail

				template <typename Owner, typename T, T Owner::*Member, uint8_t code> struct Scalar
				{
					static_assert(Detail::Integer<T>::Value && sizeof(T) <= sizeof(uint64_t),
								  "Scalar requires an integer type of at most 64 bits (not bool or char).");
					static_assert(code >= static_cast<uint8_t>(MetaEnum::EnumCount) &&
									  !Vocabulary::IsLengthDelimited(code) &&
									  Vocabulary::FixedComponentCount(code) == 0,
								  "Scalar requires a scalar numeric code.");
					using Codec = Detail::IntegerCodec<(T(-1) < T(0))>;
					static Result Write(Encoder &encoder, const Owner &object)
					{
						return Codec::Write(encoder, code, object.*Member);
					}
					static Result Read(Decoder &decoder, Owner &object)
					{
						EntryStruct entry{};
						Result result = Detail::Expect<EntryTypeEnum::Numeric, code>(decoder, entry);
						return result.IsSuccess() ? Codec::Read(entry, object.*Member) : result;
					}
				};

				template <typename... Members> struct Fields;
				template <> struct Fields<>
				{
					template <typename T> static Result Write(Encoder &, const T &)
					{
						return FromCodec(ResultEnum::Success);
					}
					template <typename T> static Result Read(Decoder &, T &)
					{
						return FromCodec(ResultEnum::Success);
					}
				};
				template <typename First, typename... Rest> struct Fields<First, Rest...>
				{
					template <typename T> static Result Write(Encoder &encoder, const T &object)
					{
						Result result = First::Write(encoder, object);
						return result.IsSuccess() ? Fields<Rest...>::Write(encoder, object) : result;
					}
					template <typename T> static Result Read(Decoder &decoder, T &object)
					{
						Result result = First::Read(decoder, object);
						return result.IsSuccess() ? Fields<Rest...>::Read(decoder, object) : result;
					}
				};

				template <typename Owner, typename Child, Child Owner::*Member, uint64_t conceptId,
						  typename... ChildFields>
				struct Structure
				{
					static Result Write(Encoder &encoder, const Owner &object)
					{
						Result result = FromCodec(encoder.WriteMeta(MetaEnum::StructureBeginId, conceptId));
						if (result.IsSuccess())
							result = Fields<ChildFields...>::Write(encoder, object.*Member);
						if (result.IsSuccess())
							result = FromCodec(encoder.WriteMeta(MetaEnum::StructureEnd));
						return result;
					}
					static Result Read(Decoder &decoder, Owner &object)
					{
						EntryStruct entry{};
						Result result = Detail::Expect<EntryTypeEnum::Meta,
							static_cast<uint8_t>(MetaEnum::StructureBeginId)>(decoder, entry);
						if (result.IsSuccess() && entry.Parameter != conceptId)
							return {Status::UnexpectedEntry, ResultEnum::Success};
						if (result.IsSuccess())
							result = Fields<ChildFields...>::Read(decoder, object.*Member);
						if (result.IsSuccess())
							result = Detail::Expect<EntryTypeEnum::Meta,
								static_cast<uint8_t>(MetaEnum::StructureEnd)>(decoder, entry);
						return result;
					}
				};

				template <typename Owner, typename Child, Child Owner::*Member, typename CodecType>
				struct Custom
				{
					static Result Write(Encoder &encoder, const Owner &object)
					{
						return CodecType::Write(encoder, object.*Member);
					}
					static Result Read(Decoder &decoder, Owner &object)
					{
						return CodecType::Read(decoder, object.*Member);
					}
				};

				template <typename T, uint64_t version, typename... Members> struct Object
				{
					using ValueType = T;

					static Result Encode(Encoder &encoder, const T &object)
					{
						Result result = FromCodec(encoder.WriteVersion(version));
						if (result.IsSuccess())
							result = Fields<Members...>::Write(encoder, object);
						if (result.IsSuccess())
							result = FromCodec(encoder.Finish());
						return result;
					}
					static Result Encode(uint8_t *buffer, size_t capacity, const T &object, size_t &size)
					{
						size = 0;
						Encoder encoder(buffer, capacity);
						const Result result = Encode(encoder, object);
						if (result.IsSuccess())
							size = encoder.GetSize();
						return result;
					}
					static Result Decode(Decoder &decoder, T &object)
					{
						T candidate = object;
						Result result = DecodeInto(decoder, candidate);
						if (result.IsSuccess())
							object = candidate;
						return result;
					}
					static Result Decode(const uint8_t *buffer, size_t length, T &object)
					{
						Decoder decoder(buffer, length);
						return Decode(decoder, object);
					}
					static Result DecodeInto(Decoder &decoder, T &object)
					{
						uint64_t actual = 0;
						Result result = FromCodec(decoder.ReadVersion(actual));
						if (!result.IsSuccess())
							return result;
						if (actual != version)
							return {Status::VersionMismatch, ResultEnum::Success};
						result = Fields<Members...>::Read(decoder, object);
						if (!result.IsSuccess())
							return result;
						EntryStruct entry{};
						const ResultEnum end = decoder.Next(entry);
						if (end == ResultEnum::Success)
							return {Status::UnexpectedEntry, end};
						if (end != ResultEnum::End)
							return FromCodec(end);
						return FromCodec(ResultEnum::Success);
					}
					static Result DecodeInto(const uint8_t *buffer, size_t length, T &object)
					{
						Decoder decoder(buffer, length);
						return DecodeInto(decoder, object);
					}
				};

				template <typename Mapping> struct ObjectDecoder
				{
					typename Mapping::ValueType Value{};

					Result Decode(Decoder &decoder)
					{
						return Mapping::DecodeInto(decoder, Value);
					}
				};
			} // namespace Schema
		} // namespace CompactFieldStream
	} // namespace Components
} // namespace Inertia
#endif
