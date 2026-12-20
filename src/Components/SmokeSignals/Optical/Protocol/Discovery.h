#ifndef _INERTIA_SMOKE_SIGNALS_OPTICAL_PROTOCOL_DISCOVERY_h_
#define _INERTIA_SMOKE_SIGNALS_OPTICAL_PROTOCOL_DISCOVERY_h_

#include "LinkModel.h"
#include "FourBFiveB.h"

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
					/// Shared global-brightness v1 discovery preamble (Direct-NRZ).
					/// Emits Sync+Version (`1 0 1 0 1 1 0` for v1), 5-cell balanced 4B/5B Profile,
					/// then a 2-cell (100 ms) dark LOW handover.
					class DiscoverySequence
					{
						uint8_t ProfileCode = 0;
						uint32_t LastMicros = 0;
						uint8_t Cell = 0;
						uint8_t Stage = 0; // 0 awaiting first Step, 1 discovery, 2 handover, 3 ready.
						uint8_t ColorIndex = 0;
						uint8_t ColorMask = 0;
						bool HasTimestamp = false;
						bool Failed = false;
						bool Level = false;

					public:
						void Start(const uint8_t profileId)
						{
							ProfileCode = FourBFiveB::Encode(profileId & 0x0F);
							Cell = Stage = ColorIndex = ColorMask = 0;
							HasTimestamp = Failed = Level = false;
						}

						bool IsReady() const { return Stage == 3 && !Failed; }
						bool HasFailed() const { return Failed; }
						uint32_t GetPayloadStartMicros() const { return LastMicros; }
						bool IsStepDue(const uint32_t timestamp) const
						{
							if (IsReady() || Failed) { return false; }
							if (!HasTimestamp) { return true; }
							const uint32_t duration = Stage == 1 ? DiscoveryLink::CellMicros : DiscoveryLink::PayloadHandoverMicros;
							return timestamp - LastMicros >= duration;
						}
						bool IsHigh() const
						{
							return Stage == 1 && !Failed && Level;
						}
						uint8_t GetColorMask() const { return IsHigh() ? ColorMask : 0; }

						void Step(const uint32_t timestamp)
						{
							if (IsReady() || Failed) { return; }
							if (!HasTimestamp)
							{
								LastMicros = timestamp;
								HasTimestamp = true;
								Stage = 1;
								ApplyCell();
								return;
							}
							const uint32_t duration = Stage == 1 ? DiscoveryLink::CellMicros : DiscoveryLink::PayloadHandoverMicros;
							const uint32_t elapsed = timestamp - LastMicros;
							if (elapsed < duration) { return; }
							if (elapsed - duration > DiscoveryLink::MaxLatenessMicros)
							{
								Failed = true;
								return;
							}
							LastMicros += duration;
							if (Stage == 1)
							{
								if (++Cell == DiscoveryLink::EncodedCells)
								{
									Stage = 2;
									Level = false;
									ColorMask = 0;
								}
								else { ApplyCell(); }
							}
							else { Stage = 3; }
						}

					private:
						void ApplyCell()
						{
							if (Cell < DiscoveryLink::SyncToggleCells)
							{
								Level = (Cell & 1) == 0; // `1 0 1 0`
							}
							else if (Cell < DiscoveryLink::SyncToggleCells + DiscoveryLink::VersionHoldCells)
							{
								Level = true; // `1 x (Version + 1)`
							}
							else if (Cell < DiscoveryLink::PrefixCells)
							{
								Level = false; // `0` kick edge
							}
							else
							{
								const uint8_t bitIndex = Cell - DiscoveryLink::PrefixCells;
								Level = (ProfileCode & (uint8_t(0x10) >> bitIndex)) != 0;
							}

							if (Level)
							{
								ColorMask = DiscoveryLink::GetRgbHighMask(ColorIndex);
								ColorIndex = (ColorIndex + 1) % DiscoveryLink::RgbHighMaskCount;
							}
							else
							{
								ColorMask = 0;
							}
						}
					};
				}
			}
		}
	}
}
#endif
