#ifndef _INERTIA_COMPONENTS_OPTICAL_OUTPUT_FOUR_B_FIVE_B_h_
#define _INERTIA_COMPONENTS_OPTICAL_OUTPUT_FOUR_B_FIVE_B_h_

#include <stdint.h>

namespace Inertia
{
	namespace Components
	{
		namespace OpticalOutput
		{
			/// Direct-NRZ (OOK: 1 = HIGH, 0 = LOW) DC-balanced 4B/5B line coding.
			/// All 16 data symbols have Hamming weight 2 or 3 (40-60% duty cycle),
			/// no leading or trailing 000/111, >= 2 transitions per symbol, max flat run
			/// <= 4 cells across any boundary, and exact complement symmetry:
			/// Encode(n ^ 0xF) == (Encode(n) ^ 0x1F).
			/// Out-of-band Terminate ('T' = 00111) marks end-of-frame with a sharp
			/// falling edge into the trailing dark pause.
			struct FourBFiveB
			{
				static constexpr uint8_t TerminateCode = 0x07; // 00111

				static uint8_t Encode(const uint8_t nibble)
				{
					static const uint8_t codes[16] = {
						0x05, 0x06, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E,
						0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x19, 0x1A
					};
					return codes[nibble & 0x0F];
				}
			};
		}
	}
}
#endif
