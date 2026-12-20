#ifndef _INERTIA_SMOKE_SIGNALS_OPTICAL_PROTOCOL_PACKET_h_
#define _INERTIA_SMOKE_SIGNALS_OPTICAL_PROTOCOL_PACKET_h_

#include <string.h>
#include <MicroPrimitive.h>
#include "Model.h"

namespace Inertia
{
	namespace Components
	{
		namespace SmokeSignals
		{
			namespace Optical
			{
				namespace ProtocolDetail
				{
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
							if (size == 0 || payload == nullptr) return ErrorEnum::InvalidPayload;
							if (size > MaxPayloadBytes) return ErrorEnum::PayloadTooLarge;
							memcpy(Bytes, payload, size);
							MicroPrimitive::Checksum::Fletcher::Calculator16 checksum;
							checksum.Reset(Protocol::ChecksumSeedS1, Protocol::ChecksumSeedS2);
							checksum.Update(Bytes, size);
							const uint16_t value = checksum.Digest();
							Bytes[size] = static_cast<uint8_t>(value);
							Bytes[size + 1] = static_cast<uint8_t>(value >> 8);
							Size = static_cast<uint16_t>(size + Protocol::ChecksumSize);
							return ErrorEnum::None;
						}

						const uint8_t* GetData() const { return Bytes; }
						uint16_t GetSize() const { return Size; }
						uint32_t GetNibbleCount() const { return uint32_t(Size) * 2; }
					};

				}
			}
		}
	}
}
#endif
