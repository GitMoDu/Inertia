#ifndef _INERTIA_COMPONENTS_SMOKE_SIGNALS_OPTICAL_PARALLEL_OUTPUT_h_
#define _INERTIA_COMPONENTS_SMOKE_SIGNALS_OPTICAL_PARALLEL_OUTPUT_h_

#include "Output.h"
#include "Protocol/ParallelTransmitter.h"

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
					template<uint8_t Lanes, uint16_t MaxPayloadBytes, LaneModeEnum LaneMode>
					class ParallelSignal
					{
						IParallelDriver& DriverRef;
						ProtocolDetail::ParallelTransmitter<Lanes, MaxPayloadBytes, LaneMode> Sender;
						uint8_t Levels[Lanes]{};
						bool HasLevels = false;

					public:
						using Driver = IParallelDriver;
						explicit ParallelSignal(Driver& driver) : DriverRef(driver) {}
						bool Begin() { return DriverRef.BeginOpticalOutput(); }
						bool End() { return DriverRef.EndOpticalOutput(); }

						ProtocolDetail::ErrorEnum Start(const uint8_t* bytes, uint16_t size)
						{
							HasLevels = false;
							return Sender.Start(bytes, size);
						}

						void Step(uint32_t nowMicros)
						{
							Sender.Step(nowMicros);
						}

						void Cancel()
						{
							Sender.Cancel();
						}

						bool IsComplete() const
						{
							return Sender.IsComplete();
						}

						ProtocolDetail::ErrorEnum GetLastError() const
						{
							return Sender.GetLastError();
						}

						bool Write()
						{
							bool changed = !HasLevels;
							for (uint8_t lane = 0; lane < Lanes; ++lane)
							{
								const uint8_t level = Sender.GetColorMask(lane);
								changed |= Levels[lane] != level;
								Levels[lane] = level;
							}

							if (changed && !DriverRef.WriteOpticalLanes(Levels, Lanes))
								return false;

							HasLevels = true;

							return true;
						}
					};
				}

				template<uint8_t Lanes, uint16_t MaxPayloadBytes, LaneModeEnum LaneMode = LaneModeEnum::Monochrome>
				using ParallelOutput = Output<Detail::ParallelSignal<Lanes, MaxPayloadBytes, LaneMode>>;
			}
		}
	}
}
#endif
