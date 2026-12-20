#ifndef _INERTIA_SMOKE_SIGNALS_OPTICAL_PROTOCOL_MODEL_h_
#define _INERTIA_SMOKE_SIGNALS_OPTICAL_PROTOCOL_MODEL_h_

#include "../Model.h"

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
					struct Protocol
					{
						static constexpr uint8_t Version = 1;
						static constexpr uint8_t ChecksumSize = 2;
						static constexpr uint16_t DefaultMaxPayloadBytes = 256;
						static constexpr uint8_t ChecksumSeedS1 = 1;
						static constexpr uint8_t ChecksumSeedS2 = 0;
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
						TimingOverrun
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

				}
			}
		}
	}
}
#endif
