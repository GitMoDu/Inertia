#ifndef _INERTIA_COMPONENTS_SMOKE_SIGNALS_OPTICAL_MODEL_h_
#define _INERTIA_COMPONENTS_SMOKE_SIGNALS_OPTICAL_MODEL_h_

#include <stdint.h>

namespace Inertia
{
	namespace Components
	{
		namespace SmokeSignals
		{
			namespace Optical
			{
				enum class LaneModeEnum : uint8_t
				{
					Monochrome,
					Rgb
				};

				enum class ErrorEnum : uint8_t
				{
					None,
					InvalidPayload,
					PayloadTooLarge,
					AcquireFailed,
					TimingOverrun,
					WriteFailed,
					CleanupFailed,
					SignalFailure
				};

				struct IDriver
				{
					virtual bool BeginOpticalOutput() = 0;
					virtual bool EndOpticalOutput() = 0;

				protected:
					~IDriver() = default;
				};

				struct IMonochromeDriver : IDriver
				{
					virtual bool WriteOpticalLevel(bool high) = 0;

				protected:
					~IMonochromeDriver() = default;
				};

				struct IParallelDriver : IDriver
				{
					virtual bool WriteOpticalLanes(const uint8_t* masks, uint8_t count) = 0;

				protected:
					~IParallelDriver() = default;
				};
			}
		}
	}
}
#endif
