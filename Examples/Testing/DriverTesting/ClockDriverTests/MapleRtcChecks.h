#ifndef _INERTIA_MAPLE_RTC_CHECKS_h_
#define _INERTIA_MAPLE_RTC_CHECKS_h_

namespace MapleRtcChecks
{
	Inertia::Components::Clock::ClockResult StartResult = Inertia::Components::Clock::ClockResult::Success;
	inline bool CheckExtension()
	{
		using namespace Inertia::Drivers::Clock;
		using namespace Inertia::Components::Clock;
		MapleRtcCounterExtension extension;
		CounterSample sample{};
		extension.Begin(0x0000FFFFUL);
		extension.Sample(0x00010000UL, 7, sample);
		if (sample.Periods != 1 || sample.Count != 0 || sample.Generation != 7) return false;
		extension.Begin(0xFFFFFFFFUL);
		extension.Sample(0, 9, sample);
		if (sample.Periods != 65536UL || sample.Count != 0 || sample.Generation != 9) return false;
		extension.Sample(0x00010002UL, 9, sample);
		return sample.Periods == 65537UL && sample.Count == 2;
	}

	inline bool CheckLifecycle()
	{
		using namespace Inertia::Drivers::Clock;
		using namespace Inertia::Components::Clock;
		MapleRtcCounter source, competing;
		CounterSample before{}, after{};
		if (source.ReadCounter(before) != ClockResult::NotRunning
			|| source.StartResult(true, 0) != ClockResult::InvalidConfiguration) return false;
		StartResult = source.StartResult(true);
		if (StartResult != ClockResult::Success) return false;
		bool ok = source.StartResult(true) == ClockResult::AlreadyRunning
			&& competing.StartResult(true) == ClockResult::ResourceBusy
			&& source.GetTickMicrosNumerator() == 1000 && source.GetTickMicrosDenominator() == 1
			&& source.ReadCounter(before) == ClockResult::Success;
		const uint32_t mask = __get_primask();
		__iCliRetVal();
		ok = ok && source.ReadCounter(after) == ClockResult::Success && __get_primask() == 1;
		__set_primask(mask);
		delay(40);
		ok = ok && source.ReadCounter(after) == ClockResult::Success
			&& (after.Periods != before.Periods || after.Count != before.Count);
		source.Stop();
		ok = ok && source.ReadCounter(after) == ClockResult::NotRunning;
		if (source.StartResult(false, 39999UL) != ClockResult::Success) return false;
		ok = ok && source.GetTickMicrosNumerator() == 40000000UL
			&& source.GetTickMicrosDenominator() == 39999UL
			&& source.ReadCounter(after) == ClockResult::Success && after.Generation != before.Generation;
		source.Stop();
		if (source.StartResult(false, 48000UL) != ClockResult::Success) return false;
		ok = ok && source.GetTickMicrosNumerator() == 2500 && source.GetTickMicrosDenominator() == 3;
		TickConverter converter;
		ok = ok && converter.Begin(source.GetTickMicrosNumerator(), source.GetTickMicrosDenominator()) == ClockResult::Success
			&& converter.Advance(1) == ClockResult::Success && converter.ExtendedMicros() == 833
			&& converter.Advance(2) == ClockResult::Success && converter.ExtendedMicros() == 2500;
		source.Stop();
		return ok && competing.StartResult() == ClockResult::ResourceBusy;
	}
}
#endif
