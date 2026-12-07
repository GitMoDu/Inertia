#ifndef _INERTIA_COMPONENTS_DATE_TIME_COMPENSATED_CLOCK_h_
#define _INERTIA_COMPONENTS_DATE_TIME_COMPENSATED_CLOCK_h_

#include <stdint.h>

namespace Inertia
{
	namespace Components
	{
		namespace DateTime
		{
			// Source must provide uint32_t Millis(). Read at least once per source rollover.
			template<typename SourceType>
			class CompensatedClock
			{
			private:
				SourceType& Source;
				uint32_t LastSourceMillis;
				uint32_t ClockMillis;
				int32_t RatePpm = 0;
				int32_t RateRemainder = 0;
				uint16_t OffsetMicrosecondRemainder = 0;

			public:
				explicit CompensatedClock(SourceType& source)
					: CompensatedClock(source, source.Millis())
				{}

				CompensatedClock(SourceType& source, const uint32_t initialMillis)
					: Source(source)
					, LastSourceMillis(initialMillis)
					, ClockMillis(initialMillis)
				{}

				// Resets the timestamp and fractional corrections while retaining the configured rate.
				void Reset()
				{
					LastSourceMillis = Source.Millis();
					ClockMillis = LastSourceMillis;
					RateRemainder = 0;
					OffsetMicrosecondRemainder = 0;
				}

				uint32_t Millis()
				{
					Update();
					return ClockMillis;
				}

				// Positive ppm makes the clock faster; offsets are not rate-adjusted.
				bool SetRatePpm(const int32_t ppm)
				{
					if (ppm <= -1000000L || ppm > 1000000L)
						return false;
					Update();
					RatePpm = ppm;
					return true;
				}

				int32_t GetRatePpm() const { return RatePpm; }

				void ForwardMillis(const uint32_t offsetMillis)
				{
					ClockMillis += offsetMillis;
				}

				void ForwardMicroseconds(const uint32_t offsetMicroseconds)
				{
					ClockMillis += offsetMicroseconds / 1000U;
					const uint16_t remainder = OffsetMicrosecondRemainder + offsetMicroseconds % 1000U;
					ClockMillis += remainder / 1000U;
					OffsetMicrosecondRemainder = remainder % 1000U;
				}

			private:
				void Update()
				{
					const uint32_t now = Source.Millis();
					const uint32_t elapsed = now - LastSourceMillis;
					LastSourceMillis = now;
					ClockMillis += elapsed;
					if (RatePpm != 0)
					{
						const int64_t adjustment = static_cast<int64_t>(elapsed) * RatePpm + RateRemainder;
						const int64_t wholeMillis = adjustment / 1000000L;
						RateRemainder = static_cast<int32_t>(adjustment % 1000000L);
						ClockMillis += static_cast<uint32_t>(wholeMillis);
					}
				}
			};
		}
	}
}

#endif
