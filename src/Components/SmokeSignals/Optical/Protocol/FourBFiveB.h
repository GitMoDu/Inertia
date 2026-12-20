#ifndef _INERTIA_SMOKE_SIGNALS_OPTICAL_PROTOCOL_FOUR_B_FIVE_B_h_
#define _INERTIA_SMOKE_SIGNALS_OPTICAL_PROTOCOL_FOUR_B_FIVE_B_h_

#include <MicroPrimitive.h>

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
					struct BalancedCodebook
					{
						static uint8_t EncodeSymbol(const uint8_t nibble)
						{
							static const uint8_t symbols[16] = {
								0x05, 0x06, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E,
								0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x19, 0x1A
							};
							return symbols[nibble];
						}
					};

					struct FourBFiveB : MicroPrimitive::LineCoding::FourBFiveB::Codec<BalancedCodebook>
					{
						static constexpr uint8_t TerminateCode = 0x07;
					};
				}
			}
		}
	}
}
#endif
