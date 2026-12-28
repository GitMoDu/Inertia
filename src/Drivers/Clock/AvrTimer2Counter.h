#ifndef _INERTIA_DRIVERS_CLOCK_AVR_TIMER2_COUNTER_h_
#define _INERTIA_DRIVERS_CLOCK_AVR_TIMER2_COUNTER_h_

#include "AvrTimerCounter.h"

#if defined(ARDUINO_ARCH_AVR) && defined(TIMER2_COMPA_vect) \
	&& defined(TCCR2A) && defined(TCCR2B) && defined(TCNT2) && defined(OCR2A) \
	&& defined(TIMSK2) && defined(TIFR2) && defined(PRR) && defined(PRTIM2) \
	&& defined(ASSR) && defined(AS2) && defined(EXCLK) && defined(WGM21) \
	&& defined(OCIE2A) && defined(OCF2A) && defined(OCF2B) && defined(TOV2) \
	&& defined(CS20) && defined(CS21) && defined(CS22)

#define INERTIA_HAS_AVR_TIMER2_CLOCK 1

namespace Inertia
{
	namespace Drivers
	{
		namespace Clock
		{



			struct Timer2Hardware : TimerInterruptState<Timer2Hardware>
			{
				static bool Available() { return (ASSR & (_BV(AS2) | _BV(EXCLK))) == 0; }
				static volatile uint8_t& A() { return TCCR2A; }
				static volatile uint8_t& B() { return TCCR2B; }
				static volatile uint8_t& Mask() { return TIMSK2; }
				static uint16_t Count() { return TCNT2; }
				static void Count(uint16_t value) { TCNT2 = static_cast<uint8_t>(value); }
				static uint16_t Top() { return OCR2A; }
				static void Top(uint16_t value) { OCR2A = static_cast<uint8_t>(value); }
				static uint16_t Capture() { return 0; }
				static void Capture(uint16_t) {}
				static uint8_t Power() { return PRR & _BV(PRTIM2); }
				static void Power(uint8_t value) { PRR = (PRR & static_cast<uint8_t>(~_BV(PRTIM2))) | value; }
				static uint16_t Maximum() { return UINT8_MAX; }
				static uint8_t CtcA() { return _BV(WGM21); }
				static uint8_t CtcB() { return 0; }
				static uint8_t CompareMask() { return _BV(OCIE2A); }
				static bool Pending() { return TIFR2 & _BV(OCF2A); }
				static void ClearFlags() { TIFR2 = _BV(OCF2A) | _BV(OCF2B) | _BV(TOV2); }
				static Timer2Prescaler DefaultPrescaler() { return Timer2Prescaler::Divide1024; }
				static uint8_t PrescalerBits(uint16_t divisor)
				{
					switch (divisor) {
					case 1: return _BV(CS20);
					case 8: return _BV(CS21);
					case 32: return _BV(CS21) | _BV(CS20);
					case 64: return _BV(CS22);
					case 128: return _BV(CS22) | _BV(CS20);
					case 256: return _BV(CS22) | _BV(CS21);
					case 1024: return _BV(CS22) | _BV(CS21) | _BV(CS20);
					default: return 0;
					}
				}
			};
			using AvrTimer2Counter = AvrTimerCounter<Timer2Hardware, Timer2Prescaler, 192>;
		}
	}
}
#endif
#endif
