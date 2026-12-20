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
				StructureEnd,
				StructureSeparator,
				StructureBeginId,
				EnumCount
			};

			template<uint8_t code, uint8_t count>
			struct FixedComponent
			{
				static_assert(code >= static_cast<uint8_t>(MetaEnum::EnumCount), "Fixed component code must be a numeric code.");
				static_assert(count >= 2 && count <= 4, "Fixed component layouts support two to four values.");
				static constexpr uint8_t Code = code;
				static constexpr uint8_t Count = count;
			};

			template<typename... Components> struct FixedComponentSet;

			template<>
			struct FixedComponentSet<>
			{
				static constexpr uint8_t Count(uint8_t) { return 0; }
			};

			template<typename First, typename... Rest>
			struct FixedComponentSet<First, Rest...>
			{
				static_assert(FixedComponentSet<Rest...>::Count(First::Code) == 0, "Duplicate fixed component code.");
				static constexpr uint8_t Count(uint8_t code)
				{
					return code == First::Code ? First::Count : FixedComponentSet<Rest...>::Count(code);
				}
			};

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
