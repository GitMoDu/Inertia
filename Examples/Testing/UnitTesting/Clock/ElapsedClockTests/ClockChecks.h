#ifndef _INERTIA_ELAPSED_CLOCK_CLOCK_CHECKS_h_
#define _INERTIA_ELAPSED_CLOCK_CLOCK_CHECKS_h_
#include <Components/Clock/ElapsedClock.h>
#include <Components/Clock/SmoothedClock.h>

namespace ElapsedClockChecks
{
	using namespace Inertia::Components::Clock;
	struct CounterSource
	{
		CounterSample Sample{0, 0, 1};
		ClockResult Result = ClockResult::Success;
		ClockResult ReadCounter(CounterSample& value)
		{
			if (Result == ClockResult::Success) value = Sample;
			return Result;
		}
		uint32_t GetMaxCount() const { return 191; }
		uint32_t GetTickMicrosNumerator() const { return 64; }
		uint32_t GetTickMicrosDenominator() const { return 1; }
	};
	struct TimeSource
	{
		uint64_t Time = 0;
		uint16_t SnapshotReads = 0;
		ClockResult Result = ClockResult::Success;
		ClockResult ReadExtendedMicros(uint64_t& value)
		{
			if (Result == ClockResult::Success) value = Time;
			return Result;
		}
		ClockResult Read(ClockSnapshot& value)
		{
			++SnapshotReads;
			if (Result != ClockResult::Success) return Result;
			ClockAccumulator state;
			const ClockResult result = state.AdvanceExtended(Time);
			if (result == ClockResult::Success) value = state.Snapshot();
			return result;
		}
	};

	inline bool CheckSnapshots()
	{
		ClockResult (ClockAccumulator::*advance)(uint32_t) = &ClockAccumulator::Advance;
		ClockAccumulator state;
		if ((state.*advance)(0) != ClockResult::Success) return false;
		if (state.AdvanceExtended((1ULL << 32) * 1000 - 1) != ClockResult::Success) return false;
		const ClockSnapshot before = state.Snapshot();
		if (state.Advance(1) != ClockResult::Success) return false;
		const ClockSnapshot after = state.Snapshot();
		if (before.Millis() != UINT32_MAX || before.SubMillisMicros() != 999 || before.Timestamp().overflows != 0
			|| after.Millis() != 0 || after.SubMillisMicros() != 0 || after.Timestamp().overflows != 1) return false;
		state = ClockAccumulator{};
		if (state.AdvanceExtended(((1ULL << 48) - 1) * 1000) != ClockResult::Success
			|| state.Snapshot().Timestamp().GetFullTimestamp() != (1ULL << 48) - 1
			|| state.Advance(1000) != ClockResult::Success
			|| state.Snapshot().Timestamp().GetFullTimestamp() != 0
			|| state.ExtendedMicros() != (1ULL << 48) * 1000) return false;
		state = ClockAccumulator{};
		uint64_t reference = 0;
		for (uint16_t i = 0; i < 1000; ++i)
		{
			const uint32_t delta = (i * 7919UL) % 2001UL;
			reference += delta;
			if (state.Advance(delta) != ClockResult::Success) return false;
			const ClockSnapshot value = state.Snapshot();
			if (value.ExtendedMicros() != reference || value.Micros() != static_cast<uint32_t>(reference)
				|| value.Millis() != reference / 1000 || value.Seconds() != reference / 1000000
				|| value.SubMillisMicros() != reference % 1000) return false;
		}
		state = ClockAccumulator{};
		if (state.Advance(UINT32_MAX) != ClockResult::Success || state.Micros() != UINT32_MAX
			|| state.Advance(1) != ClockResult::Success || state.Micros() != 0 || state.Snapshot().Micros() != 0) return false;
		state = ClockAccumulator{};
		uint64_t mixed = 0;
		for (uint8_t i = 0; i < 32; ++i)
		{
			const uint32_t delta = UINT32_MAX - i * 7919UL;
			mixed += delta;
			if (state.Advance(delta) != ClockResult::Success) return false;
			const uint64_t large = (1ULL << 32) + i * 123456UL;
			mixed += large;
			if (state.AdvanceExtended(large) != ClockResult::Success) return false;
			const ClockSnapshot value = state.Snapshot();
			if (state.ExtendedMicros() != mixed || state.Millis() != static_cast<uint32_t>(mixed / 1000)
				|| value.ExtendedMicros() != mixed || value.SubMillisMicros() != mixed % 1000) return false;
		}
		state = ClockAccumulator{};
		if (state.AdvanceExtended(UINT64_MAX - UINT32_MAX) != ClockResult::Success
			|| state.Advance(UINT32_MAX) != ClockResult::Success
			|| state.Advance(0) != ClockResult::Success || state.Advance(1) != ClockResult::Overflow
			|| state.AdvanceExtended(1ULL << 32) != ClockResult::Overflow) return false;
		const ClockSnapshot maximum = state.Snapshot();
		return maximum.ExtendedMicros() == UINT64_MAX && maximum.Micros() == UINT32_MAX
			&& maximum.Seconds() == UINT64_MAX / 1000000UL;
	}

	inline bool CheckConversion()
	{
		TickConverter converter;
		for (uint8_t denominator = 1; denominator <= 17; ++denominator)
		{
			if (converter.Begin(7, denominator) != ClockResult::Success) return false;
			uint64_t ticks = 0;
			for (uint8_t i = 0; i < 100; ++i)
			{
				const uint64_t delta = i % 2 ? UINT32_MAX : i * 7919UL;
				ticks += delta;
				if (converter.Advance(delta) != ClockResult::Success || converter.ExtendedMicros() != ticks * 7 / denominator
					|| converter.Micros() != static_cast<uint32_t>(ticks * 7 / denominator)) return false;
			}
		}
		ClockSnapshot value;
		if (converter.Begin(UINT32_MAX, UINT32_MAX) != ClockResult::Success
			|| converter.Advance(UINT64_MAX, value) != ClockResult::Success) return false;
		return converter.Advance(1, value) == ClockResult::Overflow && value.ExtendedMicros() == UINT64_MAX;
	}

	inline bool CheckScalarReads()
	{
		CounterSource source;
		ElapsedClock<CounterSource> clock(source);
		uint32_t scalar = 123;
		uint64_t extended = 123;
		if (clock.ReadMillis(scalar) != ClockResult::NotRunning || scalar != 123
			|| clock.ReadMicros(scalar) != ClockResult::NotRunning || scalar != 123
			|| clock.ReadExtendedMicros(extended) != ClockResult::NotRunning || extended != 123
			|| clock.Begin() != ClockResult::Success) return false;
		source.Sample = CounterSample{1000, 7, 1};
		const uint64_t expected = (1000ULL * 192 + 7) * 64;
		if (clock.ReadMillis(scalar) != ClockResult::Success || scalar != expected / 1000
			|| clock.ReadMicros(scalar) != ClockResult::Success || scalar != expected
			|| clock.ReadExtendedMicros(extended) != ClockResult::Success || extended != expected) return false;
		ClockSnapshot snapshot;
		if (clock.Read(snapshot) != ClockResult::Success || snapshot.ExtendedMicros() != expected) return false;
		++source.Sample.Count;
		if (clock.Update() != ClockResult::Success || clock.Micros() != expected + 64
			|| clock.Millis() != (expected + 64) / 1000 || snapshot.ExtendedMicros() != expected) return false;
		++source.Sample.Generation;
		if (clock.ReadMicros(scalar) != ClockResult::SourceChanged || scalar != expected
			|| clock.GetState() != ClockState::Faulted) return false;
		if (clock.Begin() != ClockResult::Success) return false;
		source.Result = ClockResult::ReadFailed;
		return clock.ReadMillis(scalar) == ClockResult::ReadFailed && scalar == expected;
	}

	inline bool CheckCorrection()
	{
		TimeSource source;
		SmoothedClock<TimeSource> clock(source);
		if (clock.Begin() != ClockResult::Success || clock.SetRatePpb(-1000) != ClockResult::Success) return false;
		source.Time = 1000000;
		uint32_t scalar = 0;
		if (clock.ReadMicros(scalar) != ClockResult::Success || scalar != 1000000
			|| clock.Maintain() != ClockResult::Success) return false;
		source.Time += 4;
		if (clock.ReadMicros(scalar) != ClockResult::Success || scalar != 1000003) return false;
		source.Time += 100000000;
		if (clock.Maintain() != ClockResult::Success) return false;
		const uint32_t published = clock.Micros();
		source.Time += 50;
		if (clock.ReadMicros(scalar) != ClockResult::Success || scalar != published) return false;
		source.Time += 54;
		if (clock.ReadMicros(scalar) != ClockResult::Success || scalar != published + 4
			|| clock.SetRatePpb(1000) != ClockResult::Success) return false;
		source.Time += 1000000;
		if (clock.Maintain() != ClockResult::Success || clock.ReadMicros(scalar) != ClockResult::Success
			|| scalar != published + 1000005 || clock.ReadMillis(scalar) != ClockResult::Success
			|| scalar != (published + 1000005) / 1000) return false;
		uint64_t extended = 0;
		if (clock.ReadExtendedMicros(extended) != ClockResult::Success || extended != published + 1000005
			|| source.SnapshotReads != 0) return false;
		ClockSnapshot raw, corrected;
		if (clock.ReadPair(raw, corrected) != ClockResult::Success || source.SnapshotReads != 1
			|| raw.ExtendedMicros() != source.Time || corrected.ExtendedMicros() != extended) return false;
		source.Result = ClockResult::ReadFailed;
		const uint32_t unchanged = scalar;
		return clock.ReadMicros(scalar) == ClockResult::ReadFailed && scalar == unchanged
			&& clock.GetState() == ClockState::Faulted;
	}
}
#endif
