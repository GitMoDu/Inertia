#ifndef _INERTIA_COMPONENTS_SMOKE_SIGNALS_OPTICAL_PARALLEL_LANE_RENDERER_h_
#define _INERTIA_COMPONENTS_SMOKE_SIGNALS_OPTICAL_PARALLEL_LANE_RENDERER_h_

#include <stdint.h>
#include "Protocol/ParallelTransmitter.h"

namespace Inertia
{
	namespace Components
	{
		namespace SmokeSignals
		{
			namespace Optical
			{
				/**
				 * Pure abstract pixel sink for rendering optical SmokeSignals lanes onto any
				 * strip or pixel buffer without coupling to a specific rendering engine.
				 *
				 * When active is false, the pixel is outside an active lane (or idle) and should
				 * be rendered off/black. When active is true, colorMask bits 2/1/0 encode high vs
				 * low levels for R/G/B (in Monochrome mode, 7 = high and 0 = low).
				 */
				struct IOpticalPixelSink
				{
					virtual uint16_t GetPixelCount() const = 0;
					virtual void SetPixel(const uint16_t index, const bool active, const uint8_t colorMask) = 0;

				protected:
					~IOpticalPixelSink() = default;
				};

				/**
				 * Engine-independent parallel optical lane renderer backed by ParallelTransmitter.
				 * Steps the optical protocol and maps lane geometry (BlobLeds + GapLeds) onto an
				 * IOpticalPixelSink.
				 */
				template<uint16_t BlobLeds, uint16_t MaxPayloadBytes, uint16_t GapLeds, uint8_t Lanes,
					LaneModeEnum LaneMode = LaneModeEnum::Monochrome, uint16_t MaxLedCount = 0>
				class ParallelLaneRenderer
				{
				public:
					static_assert(Lanes >= 1 && Lanes <= 64 && (Lanes & (Lanes - 1)) == 0,
						"Optical lane count must be a power of two from 1 through 64.");
					static_assert(LaneMode == LaneModeEnum::Monochrome || LaneMode == LaneModeEnum::Rgb,
						"Unsupported optical lane mode.");
					static_assert(BlobLeds > 0, "Optical blob width must be greater than zero.");
					static_assert(Lanes == 1 || GapLeds > 0,
						"Multi-lane optical output requires at least one gap LED between lanes.");
					static_assert(MaxPayloadBytes > 0
						&& uint32_t(MaxPayloadBytes) + ProtocolDetail::Protocol::ChecksumSize <= UINT16_MAX,
						"Optical payload capacity must be non-zero and fit within 16-bit packet size.");

					using SenderType = ProtocolDetail::ParallelTransmitter<Lanes, MaxPayloadBytes, LaneMode>;
					using ErrorEnum = ProtocolDetail::ErrorEnum;

					static constexpr uint8_t LaneCount = Lanes;
					static constexpr uint32_t RequiredLedCount = uint32_t(BlobLeds) * Lanes + uint32_t(GapLeds) * (Lanes - 1);
					static_assert(RequiredLedCount <= UINT16_MAX,
						"Optical lane layout exceeds maximum addressable LED count.");
					static_assert(MaxLedCount == 0 || RequiredLedCount <= MaxLedCount,
						"Optical lane layout exceeds the configured LED count.");

				private:
					SenderType Sender{};

				public:
					ErrorEnum Start(const uint8_t* payload, const uint16_t size)
					{
						return Sender.Start(payload, size);
					}

					void Cancel()
					{
						Sender.Cancel();
					}

					bool IsActive() const
					{
						return Sender.IsActive();
					}

					ErrorEnum GetLastError() const
					{
						return Sender.GetLastError();
					}

					bool Render(IOpticalPixelSink& sink, const uint32_t timestamp)
					{
						const uint16_t count = sink.GetPixelCount();
						if (Sender.IsActive())
						{
							if (count < RequiredLedCount)
							{
								Sender.Fail(ErrorEnum::InvalidPayload);
							}
							else if (!Sender.IsStepDue(timestamp))
							{
								return false;
							}
							else
							{
								Sender.Step(timestamp);
							}
						}

						const bool active = Sender.IsActive();
						const uint32_t stride = uint32_t(BlobLeds) + GapLeds;
						for (uint16_t index = 0; index < count; ++index)
						{
							if (active && index < RequiredLedCount && index % stride < BlobLeds)
							{
								const uint8_t lane = static_cast<uint8_t>(index / stride);
								sink.SetPixel(index, true, Sender.GetColorMask(lane));
							}
							else
							{
								sink.SetPixel(index, false, 0);
							}
						}

						return true;
					}
				};
			}
		}
	}
}

#endif
