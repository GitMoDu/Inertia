#ifndef _INERTIA_ELAPSED_CLOCK_HARDWARE_CHECKS_h_
#define _INERTIA_ELAPSED_CLOCK_HARDWARE_CHECKS_h_
#include <Drivers/Clock/AvrTimerCounter.h>

namespace ElapsedClockChecks
{
	using namespace Inertia::Drivers::Clock;
	struct TestTimer : TimerInterruptState<TestTimer>
	{
		struct Registers
		{
			uint8_t A = 1, B = 2, Mask = 3, Power = 4;
			uint16_t Top = 5, Count = 6, Capture = 7;
			bool Pending = false, Available = true, RollOnFlag = false;
		};
		static Registers& Data() { static Registers data; return data; }
		static uint8_t& A() { return Data().A; }
		static uint8_t& B() { return Data().B; }
		static uint8_t& Mask() { return Data().Mask; }
		static uint16_t Top() { return Data().Top; }
		static void Top(uint16_t value) { Data().Top = value; }
		static uint16_t Count() { return Data().Count; }
		static void Count(uint16_t value) { Data().Count = value; }
		static uint16_t Capture() { return Data().Capture; }
		static void Capture(uint16_t value) { Data().Capture = value; }
		static uint8_t Power() { return Data().Power; }
		static void Power(uint8_t value) { Data().Power = value; }
		static bool Available() { return Data().Available; }
		static uint16_t Maximum() { return UINT16_MAX; }
		static uint8_t PrescalerBits(uint16_t divisor) { return divisor == 64 ? 3 : 0; }
		static Timer1Prescaler DefaultPrescaler() { return Timer1Prescaler::Divide64; }
		static uint8_t CtcA() { return 0; }
		static uint8_t CtcB() { return 8; }
		static uint8_t CompareMask() { return 2; }
		static void ClearFlags() { Data().Pending = false; }
		static bool Pending()
		{
			if (Data().RollOnFlag) { Data().Count = 1; Data().Pending = true; Data().RollOnFlag = false; }
			return Data().Pending;
		}
	};

	inline bool CheckInterruptState()
	{
		using Driver = AvrTimerCounter<TestTimer, Timer1Prescaler, 49152>;
		using DifferentPeriod = AvrTimerCounter<TestTimer, Timer1Prescaler, 192>;
		TestTimer::Data() = TestTimer::Registers{};
		Driver driver, competing;
		DifferentPeriod different;
		CounterSample sample{};
		const uint8_t interruptMask = 0x80;
		const uint8_t savedInterrupt = SREG & interruptMask;
		if (driver.ReadCounter(sample) != ClockResult::NotRunning || !driver.Start() || (SREG & interruptMask) != savedInterrupt
			|| competing.StartResult(Timer1Prescaler::Divide64) != ClockResult::ResourceBusy
			|| different.StartResult(Timer1Prescaler::Divide64) != ClockResult::ResourceBusy) return false;
		different.Stop();
		if (different.StartResult(Timer1Prescaler::Divide64) != ClockResult::ResourceBusy) return false;
		TestTimer::OnCompare(); TestTimer::OnCompare();
		TestTimer::Data().Count = 49151;
		if (driver.ReadCounter(sample) != ClockResult::Success || sample.Periods != 2 || sample.Count != 49151) return false;
		TestTimer::Data().Count = 0; TestTimer::Data().Pending = true;
		if (driver.ReadCounter(sample) != ClockResult::Success || sample.Periods != 3 || sample.Count != 0
			|| !TestTimer::Data().Pending) return false;
		TestTimer::Data().Pending = false;
		if (driver.ReadCounter(sample) != ClockResult::Success || sample.Periods != 2) return false;
		TestTimer::OnCompare();
		if (driver.ReadCounter(sample) != ClockResult::Success || sample.Periods != 3) return false;
		const uint8_t beforeDisabledRead = SREG;
		cli();
		const ClockResult disabledResult = driver.ReadCounter(sample);
		const uint8_t afterDisabledRead = SREG;
		SREG = beforeDisabledRead;
		if (disabledResult != ClockResult::Success || (afterDisabledRead & interruptMask) != 0) return false;
		TestTimer::Data().Count = 49151; TestTimer::Data().RollOnFlag = true;
		if (driver.ReadCounter(sample) != ClockResult::Success || sample.Periods != 4 || sample.Count != 1) return false;
		driver.Stop();
		if (TestTimer::Data().A != 1 || TestTimer::Data().B != 2 || TestTimer::Data().Mask != 3
			|| TestTimer::Data().Power != 4 || TestTimer::Data().Top != 5 || TestTimer::Data().Count != 6
			|| TestTimer::Data().Capture != 7 || (SREG & interruptMask) != savedInterrupt) return false;
		if (!different.Start()) return false;
		if (different.ReadCounter(sample) != ClockResult::Success || sample.Periods != 0) return false;
		TestTimer::OnCompare();
		return different.ReadCounter(sample) == ClockResult::Success && sample.Periods == 1;
	}
}
#endif
