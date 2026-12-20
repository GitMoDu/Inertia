#ifndef _INERTIA_COMPONENTS_SMOKE_SIGNALS_OPTICAL_MONOCHROME_STRIP_ADAPTER_h_
#define _INERTIA_COMPONENTS_SMOKE_SIGNALS_OPTICAL_MONOCHROME_STRIP_ADAPTER_h_

#include "ParallelStripAdapter.h"

namespace Inertia
{
	namespace Components
	{
		namespace SmokeSignals
		{
			namespace Optical
			{
				template<typename TransportType, uint16_t LedCount, uint8_t Channels, uint8_t Low, uint8_t High>
				class MonochromeStripAdapter : public IMonochromeDriver
				{
					Detail::StripFrameRenderer<TransportType, LedCount, LedCount, 0, 1, Channels, Low, High, 1, 0, 2> Renderer;

				public:
					explicit MonochromeStripAdapter(TransportType& transport) : Renderer(transport) {}
					bool BeginOpticalOutput() override { return Renderer.Begin(); }
					bool WriteOpticalLevel(bool high) override
					{
						const uint8_t mask = high ? 7 : 0;
						return Renderer.Write(&mask, 1);
					}
					bool EndOpticalOutput() override { return Renderer.End(); }
				};
			}
		}
	}
}
#endif
