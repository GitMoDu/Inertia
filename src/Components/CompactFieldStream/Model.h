#ifndef _INERTIA_COMPONENTS_COMPACT_FIELD_STREAM_MODEL_h_
#define _INERTIA_COMPONENTS_COMPACT_FIELD_STREAM_MODEL_h_

#include <limits.h>
#include <stdint.h>

namespace Inertia
{
	namespace Components
	{
		namespace CompactFieldStream
		{
			static constexpr uint32_t LOG_TAG = 2574612882;

			enum class MetaEnum : uint8_t
			{
				StructureBegin = 0,
				StructureEnd = 1,
				StructureSeparator = 2,
				StructureBeginId = 3,
				EnumCount = 4
			};

			// Wire-layout banding partitions the 1-byte entry code space (0..255) by payload shape
			// so decoders can safely frame and skip unknown future codes without a schema table.
			namespace WireBand
			{
				// 0..7: Structural metadata markers (0..3 defined in v1; 4..7 reserved)
				static constexpr uint8_t MetaBegin = 0;
				static constexpr uint8_t MetaEnd = 7;

				// 8..15: Length-delimited byte payloads ([code][u8 length][0..255 bytes])
				static constexpr uint8_t BytesBegin = 8;
				static constexpr uint8_t BytesEnd = 15;

				// 16..23: Fixed 2-component varint layouts ([code][leb0][leb1])
				static constexpr uint8_t Layout2Begin = 16;
				static constexpr uint8_t Layout2End = 23;

				// 24..31: Fixed 3-component varint layouts ([code][leb0][leb1][leb2])
				static constexpr uint8_t Layout3Begin = 24;
				static constexpr uint8_t Layout3End = 31;

				// 32..39: Fixed 4-component varint layouts ([code][leb0][leb1][leb2][leb3])
				static constexpr uint8_t Layout4Begin = 32;
				static constexpr uint8_t Layout4End = 39;

				// 40..191: Standard single-varint scalars ([code][leb0])
				static constexpr uint8_t StandardScalarBegin = 40;
				static constexpr uint8_t StandardScalarEnd = 191;

				// 192..255: Consumer / application-private single-varint scalars ([code][leb0])
				static constexpr uint8_t ConsumerScalarBegin = 192;
				static constexpr uint8_t ConsumerScalarEnd = 255;

				// Concept ID wire-cost tiers (ULEB128 after MetaEnum::StructureBeginId):
				//   0..127       (1 byte) : Hot standard core concepts (odometry, devices, buses, kinematics)
				//   128..4095    (2 bytes): Extended standard concepts (HVAC, environment, air quality)
				//   4096..16383  (2 bytes): Consumer / private concepts (12288 2-byte slots)
				//   >= 16384     (3+ bytes): Open consumer / hash-derived concepts
				static constexpr uint64_t StandardConceptShortEnd = 127;
				static constexpr uint64_t StandardConceptBegin = 128;
				static constexpr uint64_t StandardConceptEnd = 4095;
				static constexpr uint64_t ConsumerConceptBegin = 4096;
			}

			static_assert(static_cast<uint8_t>(MetaEnum::EnumCount) <= WireBand::MetaEnd + 1,
				"MetaEnum entries must fit inside the Meta wire band.");
			static_assert(WireBand::MetaEnd + 1 == WireBand::BytesBegin
				&& WireBand::BytesEnd + 1 == WireBand::Layout2Begin
				&& WireBand::Layout2End + 1 == WireBand::Layout3Begin
				&& WireBand::Layout3End + 1 == WireBand::Layout4Begin
				&& WireBand::Layout4End + 1 == WireBand::StandardScalarBegin
				&& WireBand::StandardScalarEnd + 1 == WireBand::ConsumerScalarBegin
				&& WireBand::ConsumerScalarEnd == UINT8_MAX,
				"Wire bands must contiguously partition 0..255.");
			static_assert(WireBand::StandardConceptShortEnd == 127
				&& WireBand::StandardConceptShortEnd + 1 == WireBand::StandardConceptBegin
				&& WireBand::StandardConceptEnd + 1 == WireBand::ConsumerConceptBegin,
				"Concept ID tiers must partition 1-byte and 2-byte ULEB128 ranges cleanly.");

			constexpr bool IsMetaCode(const uint8_t code)
			{
				return code <= WireBand::MetaEnd;
			}

			constexpr bool IsDefinedMetaCode(const uint8_t code)
			{
				return code < static_cast<uint8_t>(MetaEnum::EnumCount);
			}

			constexpr bool IsLengthDelimitedCode(const uint8_t code)
			{
				return code >= WireBand::BytesBegin && code <= WireBand::BytesEnd;
			}

			constexpr uint8_t FixedLayoutComponentCount(const uint8_t code)
			{
				return (code >= WireBand::Layout2Begin && code <= WireBand::Layout2End) ? 2
					: (code >= WireBand::Layout3Begin && code <= WireBand::Layout3End) ? 3
					: (code >= WireBand::Layout4Begin && code <= WireBand::Layout4End) ? 4
					: 0;
			}

			constexpr bool IsScalarCode(const uint8_t code)
			{
				return code >= WireBand::StandardScalarBegin;
			}

			constexpr bool IsConsumerScalarCode(const uint8_t code)
			{
				return code >= WireBand::ConsumerScalarBegin;
			}

			constexpr bool IsConsumerConceptId(const uint64_t conceptId)
			{
				return conceptId >= WireBand::ConsumerConceptBegin;
			}

			enum class EntryTypeEnum : uint8_t { Invalid, Numeric, Meta, Layout, Bytes };

			struct EntryStruct
			{
				EntryTypeEnum Type;
				uint8_t Code;
				uint64_t Parameter;
				const uint8_t* Data;
				uint8_t Size;
			};

			enum class ResultEnum : uint8_t
			{
				Success, End, InvalidArgument, BufferTooSmall, ValueOutOfRange,
				Truncated, InvalidStructure, InvalidState
			};
		}
	}
}
#endif
