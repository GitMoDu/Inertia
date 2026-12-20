#ifndef _INERTIA_SMOKE_SIGNALS_OPTICAL_PROTOCOL_LINK_MODEL_h_
#define _INERTIA_SMOKE_SIGNALS_OPTICAL_PROTOCOL_LINK_MODEL_h_

#include "Model.h"


namespace Inertia
{
	namespace Components
	{
		namespace SmokeSignals
		{
			namespace Optical
			{
				namespace ProtocolDetail
				{
					/// OpticalOutput v1 Discovery & Physical Link (Direct-NRZ balanced 4B/5B).
					///
					/// Discovery preamble (14 cells = 700 ms at T = 50000 us):
					///   - Sync + Version (7 cells for v1): `1 0 1 0` + `1 x (Version + 1)` + `0`
					///     For v1: `1 0 1 0 1 1 0` (7 cells = 350 ms). Higher versions hold `1` for
					///     one additional cell per version increment before the `0` kick edge.
					///   - Profile (5 cells = 250 ms): single balanced 4B/5B nibble:
					///     `0x0..0x6` = Mono 1..64 regions, `0x8..0xE` = RGB 1..64 regions.
					///   - Handover (2 cells = 100 ms): dark LOW (`0`), after which payload nibble 0
					///     begins immediately at `GetPayloadStartMicros()`.
					///
					/// RGB discovery cycles HIGH cells through `W(7), Y(6), C(3), M(5), G(2), R(4), B(1)`
					/// so sync pulses are >= 70% luma and every RGB profile calibrates at least
					/// `000, W, Y, C, M, G, R` (and weight-3 profiles calibrate all 8 colors including `B`).
					struct DiscoveryLink
					{
						static constexpr uint8_t Version = Protocol::Version;
						static constexpr uint32_t CellMicros = 50000UL;
						static constexpr uint32_t PayloadHandoverMicros = 100000UL;
						static constexpr uint32_t TrailingPauseMicros = 100000UL;
						static constexpr uint32_t MaxLatenessMicros = CellMicros / 4;
						static constexpr uint8_t SyncToggleCells = 4; // `1 0 1 0`
						static constexpr uint8_t VersionHoldCells = Version + 1; // `1 1` for v1
						static constexpr uint8_t KickCells = 1; // `0`
						static constexpr uint8_t PrefixCells = SyncToggleCells + VersionHoldCells + KickCells; // 7
						static constexpr uint8_t ProfileCells = 5;
						static constexpr uint8_t EncodedCells = PrefixCells + ProfileCells; // 12
						static constexpr uint8_t RgbHighMaskCount = 7;

						static uint8_t GetRgbHighMask(const uint8_t index)
						{
							static const uint8_t masks[RgbHighMaskCount] = { 7, 6, 3, 5, 2, 4, 1 };
							return masks[index % RgbHighMaskCount];
						}
					};

					constexpr uint8_t LaneCountLog2(const uint8_t lanes)
					{
						return lanes <= 1 ? 0 : uint8_t(1 + LaneCountLog2(lanes / 2));
					}

					template<uint8_t Lanes, LaneModeEnum LaneMode = LaneModeEnum::Monochrome>
					struct ParallelLink
					{
						static_assert(Lanes >= 1 && Lanes <= 64 && (Lanes & (Lanes - 1)) == 0,
							"Optical lane count must be a power of two from 1 through 64.");
						static_assert(LaneMode == LaneModeEnum::Monochrome || LaneMode == LaneModeEnum::Rgb,
							"Unsupported optical lane mode.");
						static constexpr uint8_t BlobCount = Lanes;
						static constexpr uint8_t StreamCount = LaneMode == LaneModeEnum::Rgb ? Lanes * 3 : Lanes;
						static constexpr uint8_t ProfileId = LaneCountLog2(Lanes) + (LaneMode == LaneModeEnum::Rgb ? 8 : 0);
						static constexpr uint8_t Mode = ProfileId;
						static constexpr uint8_t CellsPerGroup = 5;
						static constexpr uint8_t BitsPerGroupPerLane = 4;
						static constexpr uint32_t CellMicros = DiscoveryLink::CellMicros;
						static constexpr uint32_t MaxLatenessMicros = DiscoveryLink::MaxLatenessMicros;
						static constexpr uint32_t TrailingPauseMicros = DiscoveryLink::TrailingPauseMicros;

						static constexpr uint32_t TotalGroups(const uint16_t frameBytes)
						{
							return (uint32_t(frameBytes) * 2) / StreamCount + 1;
						}
					};
				}
			}
		}
	}
}
#endif