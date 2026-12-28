#ifndef _INERTIA_COMPONENTS_SMOKE_SIGNALS_OPTICAL_PARALLEL_STRIP_ADAPTER_h_
#define _INERTIA_COMPONENTS_SMOKE_SIGNALS_OPTICAL_PARALLEL_STRIP_ADAPTER_h_

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "Model.h"

namespace Inertia
{
	namespace Components
	{
		namespace SmokeSignals
		{
			namespace Optical
			{
				namespace Detail
				{
					template<typename TransportType, uint16_t LedCount, uint16_t RegionLeds, uint16_t GapLeds,
						uint8_t Lanes, uint8_t Channels, uint8_t Low, uint8_t High,
						uint8_t Red, uint8_t Green, uint8_t Blue>
					class StripFrameRenderer
					{
						static_assert(Lanes >= 1 && Lanes <= 64 && (Lanes & (Lanes - 1)) == 0, "Invalid lane count.");
						static_assert(RegionLeds > 0 && LedCount > 0, "Strip and regions must not be empty.");
						static_assert(Lanes == 1 || GapLeds > 0,
							"Multi-lane optical output requires at least one gap LED between lanes.");
						static_assert(uint32_t(RegionLeds) * Lanes + uint32_t(GapLeds) * (Lanes - 1) <= LedCount,
							"Optical regions exceed the strip.");
						static_assert(Channels == 3 || Channels == 4, "Expected RGB or RGBW pixels.");
						static_assert(Red < Channels && Green < Channels && Blue < Channels
							&& Red != Green && Red != Blue && Green != Blue, "Invalid RGB channel order.");
						static_assert(Low > 0 && Low < High, "Optical levels must be nonzero and distinct.");
						static_assert(uint32_t(LedCount) * Channels <= UINT16_MAX, "Strip frame exceeds the supported size.");
						TransportType& Transport;
						uint8_t Frame[size_t(LedCount) * Channels]{};
						bool Acquired = false;
						bool Faulted = false;

					public:
						explicit StripFrameRenderer(TransportType& transport) : Transport(transport) {}
						bool Begin()
						{
							if (Acquired || Faulted) return false;
							Acquired = true;
							return true;
						}

						bool Write(const uint8_t* masks, const uint8_t count)
						{
							if (!Acquired || Faulted || masks == nullptr || count != Lanes) return false;
							memset(Frame, 0, sizeof(Frame));
							for (uint8_t lane = 0; lane < Lanes; ++lane)
							{
								for (uint16_t led = 0; led < RegionLeds; ++led)
								{
									const size_t index = (size_t(lane) * (uint32_t(RegionLeds) + GapLeds) + led) * Channels;
									Frame[index + Red] = masks[lane] & 4 ? High : Low;
									Frame[index + Green] = masks[lane] & 2 ? High : Low;
									Frame[index + Blue] = masks[lane] & 1 ? High : Low;
								}
							}
							return Transport.Push(Frame, sizeof(Frame));
						}

						bool End()
						{
							if (!Acquired) return false;
							memset(Frame, 0, sizeof(Frame));
							const bool cleared = Transport.Push(Frame, sizeof(Frame));
							Acquired = false;
							Faulted = !cleared;
							return cleared;
						}
					};
				}

				template<typename TransportType, uint16_t LedCount, uint16_t RegionLeds, uint16_t GapLeds,
					uint8_t Lanes, uint8_t Channels, uint8_t Low, uint8_t High,
					uint8_t Red = 1, uint8_t Green = 0, uint8_t Blue = 2>
				class ParallelStripAdapter : public IParallelDriver
				{
					Detail::StripFrameRenderer<TransportType, LedCount, RegionLeds, GapLeds,
						Lanes, Channels, Low, High, Red, Green, Blue> Renderer;

				public:
					explicit ParallelStripAdapter(TransportType& transport) : Renderer(transport) {}
					bool BeginOpticalOutput() override { return Renderer.Begin(); }
					bool WriteOpticalLanes(const uint8_t* masks, uint8_t count) override { return Renderer.Write(masks, count); }
					bool EndOpticalOutput() override { return Renderer.End(); }
				};
			}
		}
	}
}
#endif
