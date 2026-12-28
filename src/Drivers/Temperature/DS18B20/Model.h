#ifndef _INERTIA_DRIVERS_TEMPERATURE_DS18B20_MODEL_h
#define _INERTIA_DRIVERS_TEMPERATURE_DS18B20_MODEL_h

#include <stdint.h>

namespace Inertia
{
	namespace Drivers
	{
		namespace Temperature
		{
			namespace Ds18b20
			{
				static constexpr uint32_t LOG_TAG = 1448521322;

				// Log Code is Error; Value is the underlying OneWire error for Transport.
				enum class Error : uint8_t
				{
					None = 0,
					NoPresence = 1,
					NotReady = 2,
					Checksum = 3,
					InvalidReading = 4,
					Transport = 5,
					Busy = 6,
					Timeout = 7,
					Cancelled = 8,
					InvalidConfiguration = 9
				};
			}
		}
	}
}
#endif
