#ifndef _INERTIA_COMPONENTS_SMOKE_SIGNALS_OPTICAL_MONOCHROME_OUTPUT_h_
#define _INERTIA_COMPONENTS_SMOKE_SIGNALS_OPTICAL_MONOCHROME_OUTPUT_h_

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
					template<uint16_t MaxPayloadBytes>
					class MonochromeSignal
					{
						IMonochromeDriver& DriverRef;
						ProtocolDetail::ParallelTransmitter<1, MaxPayloadBytes, LaneModeEnum::Monochrome> Sender;
						bool HasLevel = false;
						bool LastLevel = false;

					public:
						using Driver = IMonochromeDriver;
						explicit MonochromeSignal(Driver& driver) : DriverRef(driver) {}
						bool Begin() { return DriverRef.BeginOpticalOutput(); }
						bool End() { return DriverRef.EndOpticalOutput(); }

						ProtocolDetail::ErrorEnum Start(const uint8_t* bytes, uint16_t size)
						{
							HasLevel = false;
							return Sender.Start(bytes, size);
						}
						void Step(uint32_t nowMicros) { Sender.Step(nowMicros); }
						void Cancel() { Sender.Cancel(); }
						bool IsComplete() const { return Sender.IsComplete(); }
						ProtocolDetail::ErrorEnum GetLastError() const { return Sender.GetLastError(); }

						bool Write()
						{
							const bool level = Sender.IsHigh(0);
							if ((!HasLevel || level != LastLevel) && !DriverRef.WriteOpticalLevel(level)) return false;
							HasLevel = true;
							LastLevel = level;
							return true;
						}
					};
				}

				template<uint16_t MaxPayloadBytes>
				using MonochromeOutput = Output<Detail::MonochromeSignal<MaxPayloadBytes>>;
			}
		}
	}
}
#endif
