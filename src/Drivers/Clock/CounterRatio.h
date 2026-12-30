#ifndef _INERTIA_DRIVERS_CLOCK_COUNTER_RATIO_h_
#define _INERTIA_DRIVERS_CLOCK_COUNTER_RATIO_h_

#include <stdint.h>

namespace Inertia
{
	namespace Drivers
	{
		namespace Clock
		{
			namespace Detail
			{
				inline uint32_t GreatestCommonDivisor(uint32_t a, uint32_t b)
				{
					while (b)
					{
						const uint32_t remainder = a % b;
						a = b;
						b = remainder;
					}
					return a;
				}
			}
		}
	}
}
#endif
