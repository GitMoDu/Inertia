#ifndef _INERTIA_DRIVERS_CLOCK_AVR_TIMER1_INTERRUPT_COUNTER_h_
#define _INERTIA_DRIVERS_CLOCK_AVR_TIMER1_INTERRUPT_COUNTER_h_

#include "AvrTimerCounter.h"

#if defined(ARDUINO_ARCH_AVR) && defined(TIMER1_COMPA_vect) \
	&& defined(TCCR1A) && defined(TCCR1B) && defined(TCNT1) && defined(OCR1A) \
	&& defined(ICR1) && defined(TIMSK1) && defined(TIFR1) && defined(PRR) && defined(PRTIM1) \
	&& defined(WGM12) && defined(OCIE1A) && defined(OCF1A) && defined(OCF1B) \
	&& defined(ICF1) && defined(TOV1) && defined(CS10) && defined(CS11)

#define INERTIA_HAS_AVR_TIMER1_CLOCK 1

namespace Inertia
{
	namespace Drivers
	{
		namespace Clock
		{


			struct Timer1Hardware : TimerInterruptState<Timer1Hardware>
			{
				static bool Available() { return true; }
				static volatile uint8_t& A() { return TCCR1A; }
				static volatile uint8_t& B() { return TCCR1B; }
				static volatile uint8_t& Mask() { return TIMSK1; }
				static uint16_t Count() { return TCNT1; }
				static void Count(uint16_t value) { TCNT1 = value; }
				static uint16_t Top() { return OCR1A; }
				static void Top(uint16_t value) { OCR1A = value; }
				static uint16_t Capture() { return ICR1; }
				static void Capture(uint16_t value) { ICR1 = value; }
				static uint8_t Power() { return PRR & _BV(PRTIM1); }
				static void Power(uint8_t value) { PRR = (PRR & static_cast<uint8_t>(~_BV(PRTIM1))) | value; }
				static uint16_t Maximum() { return UINT16_MAX; }
				static uint8_t CtcA() { return 0; }
				static uint8_t CtcB() { return _BV(WGM12); }
				static uint8_t CompareMask() { return _BV(OCIE1A); }
				static bool Pending() { return TIFR1 & _BV(OCF1A); }
				static void ClearFlags() { TIFR1 = _BV(ICF1) | _BV(OCF1A) | _BV(OCF1B) | _BV(TOV1); }
				static Timer1Prescaler DefaultPrescaler() { return Timer1Prescaler::Divide64; }
				static uint8_t PrescalerBits(uint16_t divisor)
				{
					switch (divisor) {
					case 1: return _BV(CS10);
					case 8: return _BV(CS11);
					case 64: return _BV(CS11) | _BV(CS10);
					default: return 0;
					}
				}
			};
			using AvrTimer1InterruptCounter = AvrTimerCounter<Timer1Hardware, Timer1Prescaler, 49152>;
		}
	}
}

#endif
#endif
