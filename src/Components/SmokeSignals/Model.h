#ifndef _INERTIA_COMPONENTS_SMOKE_SIGNALS_MODEL_h_
#define _INERTIA_COMPONENTS_SMOKE_SIGNALS_MODEL_h_

#include <stdint.h>

namespace Inertia
{
	namespace Components
	{
		namespace SmokeSignals
		{
			static constexpr uint32_t LOG_TAG = 3548294148UL;

			enum class StateEnum : uint8_t
			{
				Idle,
				Active,
				Cancelling,
				Completed,
				Cancelled,
				Failed
			};

			enum class StartResultEnum : uint8_t
			{
				Accepted,
				Busy,
				Rejected
			};

			struct PayloadView
			{
				const uint8_t* Data;
				uint16_t Size;
			};
		}
	}
}
#endif
