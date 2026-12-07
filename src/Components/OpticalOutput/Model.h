#ifndef _INERTIA_COMPONENTS_OPTICAL_OUTPUT_MODEL_h_
#define _INERTIA_COMPONENTS_OPTICAL_OUTPUT_MODEL_h_

#include <stdint.h>
#include "../Core/Checksum/Fletcher.h"

namespace Inertia
{
	namespace Components
	{
		namespace OpticalOutput
		{
			static constexpr uint32_t LOG_TAG = 896420304; // Random unique tag for OpticalOutput logs.

			enum class LogCodeEnum : uint8_t
			{
				Started,
				Completed,
				Cancelled,
				ErrorInvalidPayload,
				ErrorPayloadTooLarge,
				ErrorTimingOverrun,
				EnumCount
			};

			/// Generic Layer 1 optical transport protocol v1.
			/// Transports an opaque byte payload over Direct-NRZ balanced 4B/5B with
			/// zero-bit header, Fletcher-16 trailer, and out-of-band 4B/5B 'T' termination.
			/// Application schemas (odometry, telemetry, names, errors) live in higher layers.
			struct Protocol
			{
				static constexpr uint8_t Version = 1;
				static constexpr uint8_t ChecksumSize = 2;
				static constexpr uint16_t DefaultMaxPayloadBytes = 256;

				// Seeded Fletcher-16 (s1 = 1, s2 = 0; mod 255 per byte) over Payload[0 .. PayloadSize - 1].
				// Non-zero s1 seed prevents all-zero invariance and breaks the mod-255 nibble-swap
				// symmetry (16 * x == swap_nibbles(x) mod 255) on 2-lane auto-orientation links.
				// Check("123456789") = 0x27DF. Transmitted low byte first immediately after the payload.
				static constexpr uint8_t ChecksumSeedS1 = 1;
				static constexpr uint8_t ChecksumSeedS2 = 0;
				static constexpr uint16_t ChecksumInitial =
					static_cast<uint16_t>((static_cast<uint16_t>(ChecksumSeedS2) << 8) | ChecksumSeedS1);
			};

			struct ByteView
			{
				const uint8_t* Data;
				uint16_t Size;
			};

			enum class ErrorEnum : uint8_t
			{
				None,
				Busy,
				InvalidPayload,
				PayloadTooLarge,
				BufferTooSmall,
				TimingOverrun,
				InvalidLevels
			};

			enum class StateEnum : uint8_t
			{
				Idle,
				LeadingGuard,
				Sending,
				TrailingGuard,
				Complete,
				Error
			};

			inline uint16_t UpdateChecksum(const uint16_t checksum, const uint8_t value)
			{
				return Core::Checksum::Fletcher16::Update(checksum, value);
			}

			/// Component model descriptor for Inertia::Components::OpticalOutput.
			class Model
			{
			public:
				static constexpr uint32_t TagId = LOG_TAG;
				static constexpr uint8_t ProtocolVersion = Protocol::Version;
				static constexpr uint8_t ChecksumSize = Protocol::ChecksumSize;
				static constexpr uint16_t DefaultMaxPayloadBytes = Protocol::DefaultMaxPayloadBytes;

				using Error = ErrorEnum;
				using State = StateEnum;
				using LogCode = LogCodeEnum;
				using PayloadView = ByteView;

				static inline uint16_t UpdateChecksum(const uint16_t checksum, const uint8_t value)
				{
					return OpticalOutput::UpdateChecksum(checksum, value);
				}
			};
		}
	}
}
#endif
