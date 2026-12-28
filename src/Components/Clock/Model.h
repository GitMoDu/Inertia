#ifndef _INERTIA_COMPONENTS_CLOCK_CLOCK_MODEL_h_
#define _INERTIA_COMPONENTS_CLOCK_CLOCK_MODEL_h_

#include <stdint.h>
#include "../Timestamp/Model.h"

namespace Inertia
{
	namespace Components
	{
		namespace Clock
		{
			static constexpr uint32_t LOG_TAG = 2597699578UL; // Random unique tag for Clock logs.

			enum class ClockState : uint8_t { Stopped, Running, Faulted };

			enum class ClockResult : uint8_t
			{
				Success, NotRunning, InvalidConfiguration, AlreadyRunning, ResourceBusy,
				ReadFailed, SourceChanged, Overflow
			};


			struct CounterSample
			{
				uint32_t Periods;
				uint16_t Count;
				uint32_t Generation;
			};

			class ClockAccumulator;

			class ClockSnapshot
			{
				friend class ClockAccumulator;

			private:
				uint64_t Milliseconds = 0;
				uint16_t SubMilliseconds = 0;

			public:
				uint64_t ExtendedMicros() const { return Milliseconds * 1000U + SubMilliseconds; }
				uint32_t Micros() const { return Millis() * 1000UL + SubMilliseconds; }
				uint32_t Millis() const { return static_cast<uint32_t>(Milliseconds); }
				uint64_t Seconds() const { return Milliseconds / 1000U; }
				uint16_t SubMillisMicros() const { return SubMilliseconds; }

				Inertia::Components::Timestamp::millis_timestamp_t Timestamp() const
				{
					return Inertia::Components::Timestamp::millis_timestamp_t(Millis(), static_cast<uint16_t>(Milliseconds >> 32));
				}
			};
		}
	}
}
#endif
