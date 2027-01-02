#ifndef _INERTIA_MAPLE_LONG_CLOCK_CHECKS_h_
#define _INERTIA_MAPLE_LONG_CLOCK_CHECKS_h_

namespace MapleLongChecks
{
	using namespace Inertia::Components::Clock;
	static const uint32_t DurationMs = 100000UL;
	struct Snapshot
	{
		CounterSample counter{};
		uint64_t elapsed = 0;
		uint32_t reference = 0;
	};

	template<typename SourceType>
	bool Capture(SourceType& source, Snapshot& snapshot)
	{
		if (!source.started || source.timer.ReadCounter(snapshot.counter) != ClockResult::Success) return false;
		snapshot.reference = micros();
		return source.clock.ReadExtendedMicros(snapshot.elapsed) == ClockResult::Success;
	}

	bool Ready(const char* name)
	{
		for (Entry* entry = Sources; entry->name; entry++)
			if (strcmp(entry->name, name) == 0) return entry->ready;
		return false;
	}

	void CheckLong(const char* name, bool captured, const Snapshot& before, const Snapshot& after, bool rtc)
	{
		const uint32_t reference = after.reference - before.reference;
		const uint32_t periods = after.counter.Periods - before.counter.Periods;
		const uint64_t ticks = static_cast<uint64_t>(periods) * 65536UL + after.counter.Count;
		bool ok = captured && ticks >= before.counter.Count && after.elapsed >= before.elapsed;
		const uint64_t elapsed = ok ? after.elapsed - before.elapsed : 0;
		const uint64_t counterDelta = ok ? ticks - before.counter.Count : 0;
		ok = ok && reference >= 99900000UL && reference < 100500000UL;
		if (rtc)
			ok = ok && periods >= 1 && elapsed >= static_cast<uint64_t>(reference) * 3 / 4 - 20000UL
				&& elapsed < static_cast<uint64_t>(reference) * 3 / 2 + 20000UL;
		else
			ok = ok && periods >= 1500 && elapsed + 25000UL >= reference && elapsed < reference + 25000UL;
		const uint64_t counterMicros = counterDelta * (rtc ? 1000UL : 1UL);
		ok = ok && elapsed + 3000UL >= counterMicros && counterMicros + 3000UL >= elapsed;
		Serial.print(F("LONG DATA ")); Serial.print(name); Serial.print(' ');
		Serial.print(static_cast<uint32_t>(elapsed)); Serial.print(' '); Serial.print(reference); Serial.print(' '); Serial.println(periods);
		Report("long interval", name, ok);
	}

	template<typename SourceType>
	bool CheckMaskedRollover(SourceType& source)
	{
		if (!source.started || __get_primask()) return false;
		CounterSample before{}, pending{}, after{};
		uint64_t first = 0, second = 0;
		const uint32_t start = micros();
		while (static_cast<uint32_t>(micros() - start) < 200000UL)
		{
			if (source.timer.ReadCounter(before) != ClockResult::Success) return false;
			if (before.Count < 61000U || before.Count > 62000U) continue;
			const uint32_t mask = __get_primask();
			__iCliRetVal();
			bool ok = source.timer.ReadCounter(before) == ClockResult::Success && before.Count >= 61000U
				&& before.Count <= 62000U && source.clock.ReadExtendedMicros(first) == ClockResult::Success;
			if (ok)
			{
				delayMicroseconds(5000);
				ok = source.timer.ReadCounter(pending) == ClockResult::Success
					&& source.clock.ReadExtendedMicros(second) == ClockResult::Success
					&& __get_primask() == 1 && pending.Periods == before.Periods + 1
					&& pending.Count < before.Count && second >= first
					&& second - first >= 4900UL && second - first < 6500UL;
			}
			__set_primask(mask);
			if (!ok) return false;
			delay(2);
			uint64_t third = 0;
			return source.timer.ReadCounter(after) == ClockResult::Success
				&& after.Periods == pending.Periods && after.Count >= pending.Count
				&& source.clock.ReadExtendedMicros(third) == ClockResult::Success
				&& third >= second && third - second >= 1900UL && third - second < 5000UL;
		}
		return false;
	}

	void Run()
	{
		Snapshot before[5]{}, after[5]{};
		bool valid[5] = { Ready("TIM1"), Ready("TIM2"), Ready("TIM3"), Ready("TIM4"), Ready("RTC") };
		Serial.println(F("LONG BEGIN")); Serial.flush();
		valid[0] = valid[0] && Capture(Maple1, before[0]);
		valid[1] = valid[1] && Capture(Maple2, before[1]);
		valid[2] = valid[2] && Capture(Maple3, before[2]);
		valid[3] = valid[3] && Capture(Maple4, before[3]);
		valid[4] = valid[4] && Capture(MapleRtc, before[4]);
		delay(DurationMs);
		valid[0] = valid[0] && Capture(Maple1, after[0]);
		valid[1] = valid[1] && Capture(Maple2, after[1]);
		valid[2] = valid[2] && Capture(Maple3, after[2]);
		valid[3] = valid[3] && Capture(Maple4, after[3]);
		valid[4] = valid[4] && Capture(MapleRtc, after[4]);
		CheckLong("TIM1", valid[0], before[0], after[0], false);
		CheckLong("TIM2", valid[1], before[1], after[1], false);
		CheckLong("TIM3", valid[2], before[2], after[2], false);
		CheckLong("TIM4", valid[3], before[3], after[3], false);
		CheckLong("RTC", valid[4], before[4], after[4], true);
		Report("masked rollover", "TIM1", valid[0] && CheckMaskedRollover(Maple1));
		Report("masked rollover", "TIM2", valid[1] && CheckMaskedRollover(Maple2));
		Report("masked rollover", "TIM3", valid[2] && CheckMaskedRollover(Maple3));
		Report("masked rollover", "TIM4", valid[3] && CheckMaskedRollover(Maple4));
		Serial.println(F("LONG DONE"));
	}
}
#endif
