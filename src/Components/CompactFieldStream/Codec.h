#ifndef _INERTIA_COMPONENTS_COMPACT_FIELD_STREAM_CODEC_h_
#define _INERTIA_COMPONENTS_COMPACT_FIELD_STREAM_CODEC_h_

#include <stddef.h>
#include <string.h>
#include <MicroPrimitive.h>
#include "../Log/Model.h"
#include "Vocabulary.h"

namespace Inertia
{
	namespace Components
	{
		namespace CompactFieldStream
		{
			namespace Detail
			{
				using UnsignedCodec = MicroPrimitive::Encoding::Uleb128::Codec<uint64_t>;
				using SignedCodec = MicroPrimitive::Encoding::Sleb128::Codec<int64_t>;

				inline bool IsBegin(uint8_t code)
				{
					return code == static_cast<uint8_t>(MetaEnum::StructureBegin)
						|| code == static_cast<uint8_t>(MetaEnum::StructureBeginId);
				}

				inline ResultEnum ScanNumber(const uint8_t* data, size_t available, size_t& length)
				{
					const auto unsignedValue = UnsignedCodec::Decode(data, available);
					const auto signedValue = SignedCodec::Decode(data, available);
					if (unsignedValue.IsSuccess() || signedValue.IsSuccess())
					{
						length = unsignedValue.IsSuccess() ? unsignedValue.Length : signedValue.Length;
						return ResultEnum::Success;
					}
					if (unsignedValue.Code == MicroPrimitive::Encoding::Uleb128::StatusEnum::Truncated
						&& signedValue.Code == MicroPrimitive::Encoding::Sleb128::StatusEnum::Truncated) return ResultEnum::Truncated;
					return ResultEnum::ValueOutOfRange;
				}
			}

			class Encoder
			{
				uint8_t* Buffer;
				size_t Capacity;
				size_t Size = 0;
				size_t Depth = 0;
				bool HasVersion = false;
				bool Finished = false;

				ResultEnum Check(size_t required) const
				{
					if (Buffer == nullptr) return ResultEnum::InvalidArgument;
					return required <= Capacity - Size ? ResultEnum::Success : ResultEnum::BufferTooSmall;
				}

				template<typename CodecType, typename T>
				ResultEnum WriteValue(uint8_t code, T value)
				{
					const size_t length = CodecType::GetEncodedSize(value);
					const ResultEnum result = Check(1 + length);
					if (result != ResultEnum::Success) return result;
					const auto encoded = CodecType::Encode(value, Buffer + Size + 1, length);
					if (!encoded.IsSuccess()) return ResultEnum::InvalidArgument;
					Buffer[Size] = code;
					Size += 1 + length;
					return ResultEnum::Success;
				}

				template<typename CodecType, typename T>
				ResultEnum WriteLayout(uint8_t code, const T* values, size_t count)
				{
					if (!HasVersion || Finished) return ResultEnum::InvalidState;
					const uint8_t expected = FixedLayoutComponentCount(code);
					if (values == nullptr || expected == 0 || count != expected)
						return ResultEnum::InvalidArgument;
					uint8_t encoded[4 * 10];
					size_t length = 0;
					for (uint8_t i = 0; i < count; ++i)
					{
						const auto result = CodecType::Encode(values[i], encoded + length, sizeof(encoded) - length);
						if (!result.IsSuccess()) return ResultEnum::ValueOutOfRange;
						length += result.Length;
					}
					const ResultEnum result = Check(1 + length);
					if (result != ResultEnum::Success) return result;
					Buffer[Size] = code;
					for (size_t i = 0; i < length; ++i) Buffer[Size + 1 + i] = encoded[i];
					Size += 1 + length;
					return ResultEnum::Success;
				}

				ResultEnum WriteBytesInternal(uint8_t code, const void* data, size_t length)
				{
					if (!HasVersion || Finished) return ResultEnum::InvalidState;
					if (!IsLengthDelimitedCode(code)) return ResultEnum::InvalidArgument;
					if (length > UINT8_MAX) return ResultEnum::ValueOutOfRange;
					if (data == nullptr && length != 0) return ResultEnum::InvalidArgument;
					const ResultEnum result = Check(2 + length);
					if (result != ResultEnum::Success) return result;
					if (length != 0) memmove(Buffer + Size + 2, data, length);
					Buffer[Size] = code;
					Buffer[Size + 1] = static_cast<uint8_t>(length);
					Size += 2 + length;
					return ResultEnum::Success;
				}

			public:
				Encoder(uint8_t* buffer, size_t capacity) : Buffer(buffer), Capacity(capacity) {}
				size_t GetSize() const { return Size; }

				ResultEnum WriteVersion(uint64_t version)
				{
					if (HasVersion) return ResultEnum::InvalidState;
					const size_t length = Detail::UnsignedCodec::GetEncodedSize(version);
					const ResultEnum result = Check(length);
					if (result != ResultEnum::Success) return result;
					const auto encoded = Detail::UnsignedCodec::Encode(version, Buffer + Size, length);
					if (!encoded.IsSuccess()) return ResultEnum::InvalidArgument;
					Size += length;
					HasVersion = true;
					return ResultEnum::Success;
				}

				ResultEnum WriteMeta(MetaEnum code)
				{
					if (!HasVersion || Finished) return ResultEnum::InvalidState;
					if (code != MetaEnum::StructureBegin && code != MetaEnum::StructureEnd && code != MetaEnum::StructureSeparator)
						return ResultEnum::InvalidArgument;
					if ((code == MetaEnum::StructureEnd || code == MetaEnum::StructureSeparator) && Depth == 0)
						return ResultEnum::InvalidStructure;
					if (code == MetaEnum::StructureBegin && Depth == SIZE_MAX) return ResultEnum::ValueOutOfRange;
					const ResultEnum result = Check(1);
					if (result != ResultEnum::Success) return result;
					Buffer[Size++] = static_cast<uint8_t>(code);
					if (code == MetaEnum::StructureBegin) ++Depth;
					else if (code == MetaEnum::StructureEnd) --Depth;
					return ResultEnum::Success;
				}

				ResultEnum WriteMeta(MetaEnum code, uint64_t parameter)
				{
					if (!HasVersion || Finished) return ResultEnum::InvalidState;
					if (code != MetaEnum::StructureBeginId)
						return ResultEnum::InvalidArgument;
					if (Depth == SIZE_MAX) return ResultEnum::ValueOutOfRange;
					const ResultEnum result = WriteValue<Detail::UnsignedCodec>(static_cast<uint8_t>(code), parameter);
					if (result == ResultEnum::Success) ++Depth;
					return result;
				}

				ResultEnum BeginStructure()
				{
					return WriteMeta(MetaEnum::StructureBegin);
				}

				ResultEnum BeginStructure(uint64_t conceptId)
				{
					return WriteMeta(MetaEnum::StructureBeginId, conceptId);
				}

				ResultEnum BeginStructure(Vocabulary::ConceptEnum conceptId)
				{
					return WriteMeta(MetaEnum::StructureBeginId, static_cast<uint64_t>(conceptId));
				}

				ResultEnum NextStructure()
				{
					return WriteMeta(MetaEnum::StructureSeparator);
				}

				ResultEnum EndStructure()
				{
					return WriteMeta(MetaEnum::StructureEnd);
				}

				ResultEnum WriteUnsigned(uint8_t code, uint64_t value)
				{
					if (!HasVersion || Finished) return ResultEnum::InvalidState;
					if (!IsScalarCode(code)) return ResultEnum::InvalidArgument;
					return WriteValue<Detail::UnsignedCodec>(code, value);
				}

				ResultEnum WriteUnsigned(Vocabulary::NumericEnum code, uint64_t value)
				{
					return WriteUnsigned(static_cast<uint8_t>(code), value);
				}

				ResultEnum WriteSigned(uint8_t code, int64_t value)
				{
					if (!HasVersion || Finished) return ResultEnum::InvalidState;
					if (!IsScalarCode(code)) return ResultEnum::InvalidArgument;
					return WriteValue<Detail::SignedCodec>(code, value);
				}

				ResultEnum WriteSigned(Vocabulary::NumericEnum code, int64_t value)
				{
					return WriteSigned(static_cast<uint8_t>(code), value);
				}

				ResultEnum WriteBytes(uint8_t code, const void* data, size_t length)
				{
					return WriteBytesInternal(code, data, length);
				}

				ResultEnum WriteBytes(Vocabulary::NumericEnum code, const void* data, size_t length)
				{
					return WriteBytesInternal(static_cast<uint8_t>(code), data, length);
				}

				ResultEnum WriteText(const char* text, size_t length)
				{
					return WriteBytesInternal(static_cast<uint8_t>(Vocabulary::NumericEnum::Utf8), text, length);
				}

				static constexpr size_t MaxLogEntriesPerField = UINT8_MAX / Log::LogEntrySize;

				ResultEnum WriteByteArray(const uint8_t* data, size_t length)
				{
					return WriteBytesInternal(static_cast<uint8_t>(Vocabulary::NumericEnum::ByteArray), data, length);
				}

				ResultEnum WriteLogEntries(const Log::LogEntryStruct* entries, size_t count)
				{
					if (!HasVersion || Finished) return ResultEnum::InvalidState;
					if (count > MaxLogEntriesPerField) return ResultEnum::ValueOutOfRange;
					if (entries == nullptr && count != 0) return ResultEnum::InvalidArgument;
					const size_t byteLength = count * Log::LogEntrySize;
					const ResultEnum result = Check(2 + byteLength);
					if (result != ResultEnum::Success) return result;
					Buffer[Size] = static_cast<uint8_t>(Vocabulary::NumericEnum::LogEntries);
					Buffer[Size + 1] = static_cast<uint8_t>(byteLength);
					uint8_t* dst = Buffer + Size + 2;
					for (size_t i = 0; i < count; ++i)
					{
						const Log::LogEntryStruct& entry = entries[i];
						dst[0] = static_cast<uint8_t>(entry.Tag & 0xFFUL);
						dst[1] = static_cast<uint8_t>((entry.Tag >> 8) & 0xFFUL);
						dst[2] = static_cast<uint8_t>((entry.Tag >> 16) & 0xFFUL);
						dst[3] = static_cast<uint8_t>((entry.Tag >> 24) & 0xFFUL);
						dst[4] = entry.Instance;
						dst[5] = static_cast<uint8_t>(entry.Type);
						dst[6] = entry.Code;
						dst[7] = entry.Value;
						dst += Log::LogEntrySize;
					}
					Size += 2 + byteLength;
					return ResultEnum::Success;
				}

				ResultEnum WriteLogEntry(const Log::LogEntryStruct& entry)
				{
					return WriteLogEntries(&entry, 1);
				}

				ResultEnum WriteUnsignedLayout(uint8_t code, const uint64_t* values, size_t count)
				{
					return WriteLayout<Detail::UnsignedCodec>(code, values, count);
				}

				ResultEnum WriteUnsignedLayout(Vocabulary::NumericEnum code, const uint64_t* values, size_t count)
				{
					return WriteUnsignedLayout(static_cast<uint8_t>(code), values, count);
				}

				ResultEnum WriteSignedLayout(uint8_t code, const int64_t* values, size_t count)
				{
					return WriteLayout<Detail::SignedCodec>(code, values, count);
				}

				ResultEnum WriteSignedLayout(Vocabulary::NumericEnum code, const int64_t* values, size_t count)
				{
					return WriteSignedLayout(static_cast<uint8_t>(code), values, count);
				}

				ResultEnum Finish()
				{
					if (!HasVersion || Finished) return ResultEnum::InvalidState;
					if (Depth != 0) return ResultEnum::InvalidStructure;
					Finished = true;
					return ResultEnum::Success;
				}
			};

			class Decoder
			{
				const uint8_t* Buffer;
				size_t Length;
				size_t Offset = 0;
				size_t Depth = 0;
				bool HasVersion = false;

				template<typename CodecType, typename T>
				static ResultEnum ReadLayout(const EntryStruct& entry, T* values, uint8_t count)
				{
					if (entry.Type != EntryTypeEnum::Layout || entry.Data == nullptr || values == nullptr
						|| count < 2 || count > 4 || entry.Parameter != count) return ResultEnum::InvalidArgument;
					T decodedValues[4];
					size_t offset = 0;
					for (uint8_t i = 0; i < count; ++i)
					{
						const auto decoded = CodecType::Decode(entry.Data + offset, entry.Size - offset);
						if (!decoded.IsSuccess()) return ResultEnum::ValueOutOfRange;
						decodedValues[i] = decoded.Value;
						offset += decoded.Length;
					}
					if (offset != entry.Size) return ResultEnum::ValueOutOfRange;
					for (uint8_t i = 0; i < count; ++i) values[i] = decodedValues[i];
					return ResultEnum::Success;
				}

			public:
				Decoder(const uint8_t* buffer, size_t length) : Buffer(buffer), Length(length) {}

				ResultEnum ReadVersion(uint64_t& version)
				{
					if (HasVersion) return ResultEnum::InvalidState;
					if (Buffer == nullptr && Length != 0) return ResultEnum::InvalidArgument;
					const auto decoded = Detail::UnsignedCodec::Decode(Buffer, Length);
					if (decoded.Code == MicroPrimitive::Encoding::Uleb128::StatusEnum::Truncated) return ResultEnum::Truncated;
					if (!decoded.IsSuccess()) return ResultEnum::ValueOutOfRange;
					version = decoded.Value;
					Offset = decoded.Length;
					HasVersion = true;
					return ResultEnum::Success;
				}

				ResultEnum Next(EntryStruct& entry)
				{
					if (!HasVersion) return ResultEnum::InvalidState;
					if (Offset == Length) return Depth == 0 ? ResultEnum::End : ResultEnum::Truncated;
					const uint8_t code = Buffer[Offset];
					if (IsLengthDelimitedCode(code))
					{
						const size_t available = Length - Offset - 1;
						if (available == 0) return ResultEnum::Truncated;
						const uint8_t size = Buffer[Offset + 1];
						if (size > available - 1) return ResultEnum::Truncated;
						entry = { EntryTypeEnum::Bytes, code, 0, Buffer + Offset + 2, size };
						Offset += 2 + size;
						return ResultEnum::Success;
					}
					const uint8_t count = FixedLayoutComponentCount(code);
					if (count != 0)
					{
						const uint8_t* data = Buffer + Offset + 1;
						const size_t available = Length - Offset - 1;
						size_t size = 0;
						for (uint8_t i = 0; i < count; ++i)
						{
							size_t componentSize = 0;
							const ResultEnum result = Detail::ScanNumber(data + size, available - size, componentSize);
							if (result != ResultEnum::Success) return result;
							size += componentSize;
						}
						entry = { EntryTypeEnum::Layout, code, count, data, static_cast<uint8_t>(size) };
						Offset += 1 + size;
						return ResultEnum::Success;
					}
					const bool meta = IsMetaCode(code);
					if (meta && !IsDefinedMetaCode(code))
						return ResultEnum::InvalidArgument;
					const bool begin = meta && Detail::IsBegin(code);
					if (begin && Depth == SIZE_MAX) return ResultEnum::ValueOutOfRange;
					if (meta && (code == static_cast<uint8_t>(MetaEnum::StructureEnd) || code == static_cast<uint8_t>(MetaEnum::StructureSeparator)) && Depth == 0)
						return ResultEnum::InvalidStructure;
					const bool payload = !meta || code == static_cast<uint8_t>(MetaEnum::StructureBeginId);
					size_t size = 0;
					uint64_t parameter = 0;
					const uint8_t* data = nullptr;
					if (payload)
					{
						data = Buffer + Offset + 1;
						const size_t available = Length - Offset - 1;
						const auto decoded = Detail::UnsignedCodec::Decode(data, available);
						if (meta)
						{
							if (decoded.Code == MicroPrimitive::Encoding::Uleb128::StatusEnum::Truncated) return ResultEnum::Truncated;
							if (!decoded.IsSuccess()) return ResultEnum::ValueOutOfRange;
							parameter = decoded.Value;
							size = decoded.Length;
						}
						else
						{
							const ResultEnum result = Detail::ScanNumber(data, available, size);
							if (result != ResultEnum::Success) return result;
						}
					}
					entry = { meta ? EntryTypeEnum::Meta : EntryTypeEnum::Numeric, code, parameter, data, static_cast<uint8_t>(size) };
					Offset += 1 + size;
					if (begin) ++Depth;
					else if (meta && code == static_cast<uint8_t>(MetaEnum::StructureEnd)) --Depth;
					return ResultEnum::Success;
				}

				ResultEnum SkipStructure()
				{
					if (!HasVersion || Depth == 0) return ResultEnum::InvalidState;
					const size_t targetDepth = Depth - 1;
					EntryStruct entry{};
					while (Depth > targetDepth)
					{
						const ResultEnum result = Next(entry);
						if (result != ResultEnum::Success) return result;
					}
					return ResultEnum::Success;
				}

				static ResultEnum ReadUnsigned(const EntryStruct& entry, uint64_t& value)
				{
					if (entry.Type != EntryTypeEnum::Numeric || entry.Data == nullptr || entry.Size == 0) return ResultEnum::InvalidArgument;
					const auto decoded = Detail::UnsignedCodec::Decode(entry.Data, entry.Size);
					if (!decoded.IsSuccess() || decoded.Length != entry.Size) return ResultEnum::ValueOutOfRange;
					value = decoded.Value;
					return ResultEnum::Success;
				}

				static ResultEnum ReadSigned(const EntryStruct& entry, int64_t& value)
				{
					if (entry.Type != EntryTypeEnum::Numeric || entry.Data == nullptr || entry.Size == 0) return ResultEnum::InvalidArgument;
					const auto decoded = Detail::SignedCodec::Decode(entry.Data, entry.Size);
					if (!decoded.IsSuccess() || decoded.Length != entry.Size) return ResultEnum::ValueOutOfRange;
					value = decoded.Value;
					return ResultEnum::Success;
				}

				static ResultEnum ReadUnsignedLayout(const EntryStruct& entry, uint64_t* values, uint8_t count)
				{
					return ReadLayout<Detail::UnsignedCodec>(entry, values, count);
				}

				static ResultEnum ReadSignedLayout(const EntryStruct& entry, int64_t* values, uint8_t count)
				{
					return ReadLayout<Detail::SignedCodec>(entry, values, count);
				}

				static ResultEnum ReadLogEntryCount(const EntryStruct& entry, size_t& outCount)
				{
					outCount = 0;
					if (entry.Type != EntryTypeEnum::Bytes
						|| entry.Code != static_cast<uint8_t>(Vocabulary::NumericEnum::LogEntries)
						|| (entry.Data == nullptr && entry.Size != 0))
					{
						return ResultEnum::InvalidArgument;
					}
					if ((entry.Size % Log::LogEntrySize) != 0)
					{
						return ResultEnum::ValueOutOfRange;
					}
					outCount = entry.Size / Log::LogEntrySize;
					return ResultEnum::Success;
				}

				static ResultEnum ReadLogEntry(const EntryStruct& entry, size_t index, Log::LogEntryStruct& outEntry)
				{
					size_t count = 0;
					const ResultEnum countResult = ReadLogEntryCount(entry, count);
					if (countResult != ResultEnum::Success) return countResult;
					if (index >= count) return ResultEnum::ValueOutOfRange;
					const uint8_t* src = entry.Data + (index * Log::LogEntrySize);
					outEntry.Tag = static_cast<uint32_t>(src[0])
						| (static_cast<uint32_t>(src[1]) << 8)
						| (static_cast<uint32_t>(src[2]) << 16)
						| (static_cast<uint32_t>(src[3]) << 24);
					outEntry.Instance = src[4];
					outEntry.Type = static_cast<Log::LogTypeEnum>(src[5]);
					outEntry.Code = src[6];
					outEntry.Value = src[7];
					return ResultEnum::Success;
				}
			};

			template <EntryTypeEnum type, uint8_t code>
			inline bool Next(Decoder& decoder, EntryStruct& entry, ResultEnum* codecResult = nullptr)
			{
				const ResultEnum result = decoder.Next(entry);
				if (codecResult != nullptr) *codecResult = result;
				return result == ResultEnum::Success && entry.Type == type && entry.Code == code;
			}

		}
	}
}
#endif
