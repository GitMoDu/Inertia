#ifndef _INERTIA_COMPONENTS_CLOCK_CLOCK_ACCUMULATOR_h_
#define _INERTIA_COMPONENTS_CLOCK_CLOCK_ACCUMULATOR_h_
#include "Model.h"

namespace Inertia
{
	namespace Components
	{
		namespace Clock
		{
			class ClockAccumulator
			{
			private:
				uint32_t RollingMillis = 0, MillisEpochs = 0;
				uint32_t RollingMicros = 0, MicrosEpochs = 0;
				uint16_t SubMilliseconds = 0;

			public:
				ClockResult Advance(const uint32_t microseconds)
				{
					if (!microseconds) return ClockResult::Success;
					const uint32_t nextMicros = RollingMicros + microseconds;
					const bool microsCarry = nextMicros < RollingMicros;
					if (microsCarry && MicrosEpochs == UINT32_MAX) return ClockResult::Overflow;
					const uint16_t fraction = static_cast<uint16_t>(microseconds % 1000U) + SubMilliseconds;
					const uint32_t millis = microseconds / 1000U + (fraction >= 1000U ? 1UL : 0UL);
					const uint32_t nextMillis = RollingMillis + millis;
					if (nextMillis < RollingMillis) ++MillisEpochs;
					RollingMillis = nextMillis;
					SubMilliseconds = fraction >= 1000U ? fraction - 1000U : fraction;
					RollingMicros = nextMicros;
					if (microsCarry) ++MicrosEpochs;
					return ClockResult::Success;
				}

				ClockResult AdvanceExtended(const uint64_t microseconds)
				{
					if (microseconds <= UINT32_MAX) return Advance(static_cast<uint32_t>(microseconds));
					const uint64_t current = ExtendedMicros();
					if (microseconds > UINT64_MAX - current) return ClockResult::Overflow;
					const uint64_t nextMicros = current + microseconds;
					const uint16_t fraction = static_cast<uint16_t>(microseconds % 1000U) + SubMilliseconds;
					const uint64_t nextMillis = (static_cast<uint64_t>(MillisEpochs) << 32) + RollingMillis
						+ microseconds / 1000U + (fraction >= 1000U ? 1U : 0U);
					RollingMillis = static_cast<uint32_t>(nextMillis);
					MillisEpochs = static_cast<uint32_t>(nextMillis >> 32);
					SubMilliseconds = fraction >= 1000U ? fraction - 1000U : fraction;
					RollingMicros = static_cast<uint32_t>(nextMicros);
					MicrosEpochs = static_cast<uint32_t>(nextMicros >> 32);
					return ClockResult::Success;
				}

				uint32_t Millis() const { return RollingMillis; }
				uint32_t Micros() const { return RollingMicros; }
				uint64_t ExtendedMicros() const { return (static_cast<uint64_t>(MicrosEpochs) << 32) | RollingMicros; }
				ClockSnapshot Snapshot() const
				{
					ClockSnapshot snapshot;
					snapshot.Milliseconds = (static_cast<uint64_t>(MillisEpochs) << 32) | RollingMillis;
					snapshot.SubMilliseconds = SubMilliseconds;
					return snapshot;
				}
			};
		}
	}
}
#endif
