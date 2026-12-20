#ifndef _INERTIA_COMPONENTS_COMPACT_FIELD_STREAM_FIXED_CODEC_h_
#define _INERTIA_COMPONENTS_COMPACT_FIELD_STREAM_FIXED_CODEC_h_

#include "Codec.h"

namespace Inertia
{
	namespace Components
	{
		namespace CompactFieldStream
		{
			template<size_t capacity>
			class FixedEncoder : public Encoder
			{
				static_assert(capacity > 0, "Encoder capacity must be positive.");
				uint8_t Data[capacity];

			public:
				FixedEncoder() : Encoder(Data, capacity) {}
				FixedEncoder(const FixedEncoder&) = delete;
				FixedEncoder& operator=(const FixedEncoder&) = delete;

				const uint8_t* GetData() const& { return Data; }
				const uint8_t* GetData() const&& = delete;
				static constexpr size_t GetCapacity() { return capacity; }
			};

			namespace Detail
			{
				template<size_t capacity, typename DecoderType> class FixedDecoderStorage : public DecoderType
				{
					static_assert(capacity > 0, "Decoder capacity must be positive.");
					uint8_t Data[capacity];

				public:
					FixedDecoderStorage() : DecoderType(Data, 0) {}
					FixedDecoderStorage(const FixedDecoderStorage&) = delete;
					FixedDecoderStorage& operator=(const FixedDecoderStorage&) = delete;

					uint8_t* GetData()& { return Data; }
					const uint8_t* GetData() const& { return Data; }
					const uint8_t* GetData() const&& = delete;
					static constexpr size_t GetCapacity() { return capacity; }

					ResultEnum SetSize(size_t size)
					{
						if (size > capacity) return ResultEnum::BufferTooSmall;
						static_cast<DecoderType&>(*this) = DecoderType(Data, size);
						return ResultEnum::Success;
					}
				};
			}

			template<size_t capacity>
			class FixedDecoder : public Detail::FixedDecoderStorage<capacity, Decoder> {};
		}
	}
}
#endif
