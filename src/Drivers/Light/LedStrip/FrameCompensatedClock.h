#ifndef _INERTIA_DRIVERS_LIGHT_LED_STRIP_FRAME_COMPENSATED_CLOCK_h_
#define _INERTIA_DRIVERS_LIGHT_LED_STRIP_FRAME_COMPENSATED_CLOCK_h_

#include "../../../Components/DateTime/CompensatedClock.h"

namespace Inertia
{
	namespace Drivers
	{
		namespace Light
		{
			namespace LedStrip
			{
				template<typename SourceType>
				class FrameCompensatedClock : public Inertia::Components::DateTime::CompensatedClock<SourceType>
				{
				private:
					uint32_t MissedMicrosecondsPerFrame = 0;
					uint32_t FrameCount = 0;
					uint32_t TotalMissedMicroseconds = 0;

				public:
					explicit FrameCompensatedClock(SourceType& source)
						: Inertia::Components::DateTime::CompensatedClock<SourceType>(source)
					{}

					FrameCompensatedClock(SourceType& source, const uint32_t initialMillis)
						: Inertia::Components::DateTime::CompensatedClock<SourceType>(source, initialMillis)
					{}

					void SetMissedMicrosecondsPerFrame(const uint32_t microseconds)
					{
						MissedMicrosecondsPerFrame = microseconds;
					}

					uint32_t GetMissedMicrosecondsPerFrame() const { return MissedMicrosecondsPerFrame; }
					uint32_t GetFrameCount() const { return FrameCount; }
					uint32_t GetTotalMissedMicroseconds() const { return TotalMissedMicroseconds; }

					void OnFramePushed()
					{
						++FrameCount;
						TotalMissedMicroseconds += MissedMicrosecondsPerFrame;
						this->ForwardMicroseconds(MissedMicrosecondsPerFrame);
					}
				};
			}
		}
	}
}

#endif
