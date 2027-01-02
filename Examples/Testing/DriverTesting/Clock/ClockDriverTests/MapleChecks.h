#ifndef _INERTIA_MAPLE_CLOCK_CHECKS_h_
#define _INERTIA_MAPLE_CLOCK_CHECKS_h_

namespace MapleClockChecks
{
	inline bool CheckLifecycle()
	{
		using namespace Inertia::Drivers::Clock;
		using namespace Inertia::Components::Clock;
		MapleTimerCounter<2> source, competing;
		CounterSample first{}, before{}, pending{}, after{};
		timer_gen_reg_map* const regs = TIMER2->regs.gen;
		const uint32_t cr1 = regs->CR1, smcr = regs->SMCR, psc = regs->PSC, arr = regs->ARR;
		if (source.ReadCounter(first) != ClockResult::NotRunning
			|| source.StartResult(0, 0) != ClockResult::InvalidConfiguration
			|| source.StartResult(65537UL) != ClockResult::InvalidConfiguration
			|| source.StartResult() != ClockResult::Success) return false;
		bool ok = source.StartResult() == ClockResult::AlreadyRunning
			&& competing.StartResult() == ClockResult::ResourceBusy
			&& source.GetTickMicrosNumerator() == 1 && source.GetTickMicrosDenominator() == 1
			&& source.ReadCounter(first) == ClockResult::Success;
		const uint32_t start = micros();
		while (ok && static_cast<uint32_t>(micros() - start) < 150000UL)
		{
			ok = source.ReadCounter(before) == ClockResult::Success;
			if (ok && before.Count >= 63536U) break;
		}
		ok = ok && before.Count >= 63536U;
		const uint32_t mask = __get_primask();
		__iCliRetVal();
		ok = ok && mask == 0 && source.ReadCounter(before) == ClockResult::Success && before.Count >= 63536U;
		delayMicroseconds(4000);
		ok = ok && source.ReadCounter(pending) == ClockResult::Success && __get_primask() == 1
			&& pending.Periods == before.Periods + 1 && pending.Count < before.Count;
		__set_primask(mask);
		delay(2);
		ok = ok && source.ReadCounter(after) == ClockResult::Success
			&& after.Periods == pending.Periods && after.Count >= pending.Count;
		source.Stop();
		ok = ok && source.ReadCounter(after) == ClockResult::NotRunning
			&& regs->CR1 == cr1 && regs->SMCR == smcr && regs->PSC == psc && regs->ARR == arr;
		if (source.StartResult(144, 9999) != ClockResult::Success) return false;
		ok = ok && source.GetTickMicrosNumerator() == 2 && source.GetTickMicrosDenominator() == 1
			&& source.ReadCounter(after) == ClockResult::Success && after.Generation != first.Generation;
		ElapsedClock<MapleTimerCounter<2>> clock(source);
		ok = ok && clock.Begin() == ClockResult::Success;
		delay(70);
		uint64_t elapsed = 0;
		ok = ok && clock.ReadExtendedMicros(elapsed) == ClockResult::Success
			&& elapsed >= 69000UL && elapsed < 80000UL;
		source.Stop();
		if (competing.StartResult(144, 9999) != ClockResult::Success) return false;
		ok = ok && competing.ReadCounter(before) == ClockResult::Success;
		delay(70);
		ok = ok && competing.ReadCounter(after) == ClockResult::Success
			&& after.Periods >= before.Periods + 3
			&& source.ReadCounter(first) == ClockResult::NotRunning;
		competing.Stop();
		if (source.StartResult(73) != ClockResult::Success) return false;
		ok = ok && source.GetTickMicrosNumerator() == 73 && source.GetTickMicrosDenominator() == 72;
		TickConverter converter;
		ok = ok && converter.Begin(source.GetTickMicrosNumerator(), source.GetTickMicrosDenominator()) == ClockResult::Success
			&& converter.Advance(71) == ClockResult::Success && converter.ExtendedMicros() == 71
			&& converter.Advance(1) == ClockResult::Success && converter.ExtendedMicros() == 73;
		source.Stop();
		return ok && regs->CR1 == cr1 && regs->SMCR == smcr && regs->PSC == psc && regs->ARR == arr;
	}
}
#endif
