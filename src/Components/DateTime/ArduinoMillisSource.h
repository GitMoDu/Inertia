#ifndef _INERTIA_COMPONENTS_DATE_TIME_ARDUINO_MILLIS_SOURCE_h_
#define _INERTIA_COMPONENTS_DATE_TIME_ARDUINO_MILLIS_SOURCE_h_

#if defined(ARDUINO)
#include <Arduino.h>
#endif

namespace Inertia
{
	namespace Components
	{
		namespace DateTime
		{
			struct ArduinoMillisSource
			{
				uint32_t Millis() const { return static_cast<uint32_t>(millis()); }
			};
		}
	}
}

#endif
