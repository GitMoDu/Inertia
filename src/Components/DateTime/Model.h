#ifndef _INERTIA_COMPONENTS_DATE_TIME_MODEL_h_
#define _INERTIA_COMPONENTS_DATE_TIME_MODEL_h_

#include <IntegerSignal.h>

namespace Inertia
{
	namespace Components
	{
		namespace DateTime
		{
			static constexpr uint16_t MillisecondsPerSecond = 1000;
			static constexpr uint8_t SecondsPerMinute = 60;
			static constexpr uint8_t MinutesPerHour = 60;
			static constexpr uint8_t HoursPerDay = 24;

			static constexpr uint32_t MillisecondsPerHour =
				static_cast<uint32_t>(MillisecondsPerSecond) * SecondsPerMinute * MinutesPerHour;

			static constexpr uint32_t MillisecondsPerDay = MillisecondsPerHour * HoursPerDay;

			/// <summary>
			/// TextDate value with year, month, and day.
			/// Simple data structure for storing date information; provides no validation or operations.
			/// </summary>
			struct TextDateStruct
			{
				uint16_t Year;
				uint8_t Month;
				uint8_t Day;

				static constexpr TextDateStruct Get(const uint16_t year, const uint8_t month, const uint8_t day)
				{
					return TextDateStruct{ year, month, day };
				}
			};
		}
	}
}
#endif
