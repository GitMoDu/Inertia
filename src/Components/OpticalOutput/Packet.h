#ifndef _INERTIA_COMPONENTS_OPTICAL_OUTPUT_PACKET_h_
#define _INERTIA_COMPONENTS_OPTICAL_OUTPUT_PACKET_h_

#include <string.h>
#include "Model.h"

namespace Inertia
{
	namespace Components
	{
		namespace OpticalOutput
		{
			/// Generic Layer 1 optical frame buffer: [Opaque Payload (1..MaxPayloadBytes)][Fletcher-16 LE (2 B)].
			/// Heap-free, immutable once built; invalid inputs preserve the previous frame.
			template<uint16_t MaxPayloadBytes = Protocol::DefaultMaxPayloadBytes>
			class Packet
			{
			public:
				static_assert(MaxPayloadBytes > 0, "Optical packet must allow at least one payload byte.");
				static constexpr uint32_t Capacity = uint32_t(MaxPayloadBytes) + Protocol::ChecksumSize;
				static_assert(Capacity <= UINT16_MAX, "Optical packet exceeds 16-bit buffer capacity.");

			private:
				uint8_t Bytes[Capacity]{};
				uint16_t Size = 0;

			public:
				ErrorEnum Build(const uint8_t* payload, const uint16_t size)
				{
					if (size == 0 || payload == nullptr) { return ErrorEnum::InvalidPayload; }
					if (size > MaxPayloadBytes) { return ErrorEnum::PayloadTooLarge; }

					memcpy(Bytes, payload, size);
					const uint16_t checksum = Core::Checksum::Fletcher16::Compute(
						Bytes, size, Protocol::ChecksumSeedS1, Protocol::ChecksumSeedS2);
					Bytes[size] = static_cast<uint8_t>(checksum);
					Bytes[size + 1] = static_cast<uint8_t>(checksum >> 8);
					Size = static_cast<uint16_t>(size + Protocol::ChecksumSize);
					return ErrorEnum::None;
				}

				ErrorEnum Build(const ByteView& payload)
				{
					return Build(payload.Data, payload.Size);
				}

				const uint8_t* GetData() const { return Bytes; }
				uint16_t GetSize() const { return Size; }
				uint16_t GetPayloadSize() const
				{
					return Size > Protocol::ChecksumSize ? static_cast<uint16_t>(Size - Protocol::ChecksumSize) : 0;
				}
				uint32_t GetNibbleCount() const { return uint32_t(Size) * 2; }
			};
		}
	}
}
#endif
