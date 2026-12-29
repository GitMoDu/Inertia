#ifndef _INERTIA_COMPONENTS_CLOCK_ARDUINO_MICROS_SOURCE_h_
#define _INERTIA_COMPONENTS_CLOCK_ARDUINO_MICROS_SOURCE_h_

#if defined(ARDUINO)
#include <Arduino.h>
#endif

namespace Inertia
{
	namespace Components
	{
		namespace Clock
		{
			struct ArduinoMicrosSource
			{
				uint32_t Micros() const { return static_cast<uint32_t>(micros()); }
			};
		}
	}
}

#endif
