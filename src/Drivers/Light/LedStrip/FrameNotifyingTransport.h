#ifndef _INERTIA_DRIVERS_LIGHT_LED_STRIP_FRAME_NOTIFYING_TRANSPORT_h_
#define _INERTIA_DRIVERS_LIGHT_LED_STRIP_FRAME_NOTIFYING_TRANSPORT_h_

#include <stddef.h>
#include <stdint.h>

namespace Inertia
{
	namespace Drivers
	{
		namespace Light
		{
			namespace LedStrip
			{
				template<typename TransportType, typename ClockType>
				class FrameNotifyingTransport : public TransportType
				{
				private:
					ClockType& Clock;

				public:
					explicit FrameNotifyingTransport(ClockType& clock) : Clock(clock) {}

					bool Push(const uint8_t* buffer, const size_t size) override
					{
						if (!TransportType::Push(buffer, size)) return false;
						Clock.OnFramePushed();
						return true;
					}
				};
			}
		}
	}
}

#endif
