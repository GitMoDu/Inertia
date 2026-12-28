#ifndef _INERTIA_COMPONENTS_CLOCK_EXTENDED_COUNTER_h_
#define _INERTIA_COMPONENTS_CLOCK_EXTENDED_COUNTER_h_
#include "ClockAccumulator.h"

namespace Inertia
{
	namespace Components
	{
		namespace Clock
		{
			template<typename SourceType>
			class ExtendedCounter
			{
			private:
				SourceType& Source;
				CounterSample Last{};
				uint64_t Ticks = 0;
				uint32_t Period = 0;
				ClockState State = ClockState::Stopped;
				ClockResult Fail(ClockResult result) { State = ClockState::Faulted; return result; }
			public:
				explicit ExtendedCounter(SourceType& source) : Source(source) {}
				ClockResult Begin()
				{
					const uint32_t maximum = Source.GetMaxCount();
					if (maximum == 0 || maximum > UINT16_MAX) return Fail(ClockResult::InvalidConfiguration);
					CounterSample sample{};
					const ClockResult result = Source.ReadCounter(sample);
					if (result != ClockResult::Success) return Fail(result);
					if (sample.Count > maximum) return Fail(ClockResult::ReadFailed);
					Last = sample; Period = maximum + 1UL; Ticks = 0; State = ClockState::Running;
					return ClockResult::Success;
				}
				void Stop() { State = ClockState::Stopped; }
				ClockState GetState() const { return State; }
				ClockResult Read(uint64_t& ticks)
				{
					if (State != ClockState::Running) return ClockResult::NotRunning;
					CounterSample sample{};
					const ClockResult result = Source.ReadCounter(sample);
					if (result != ClockResult::Success) return Fail(result);
					if (sample.Generation != Last.Generation || Source.GetMaxCount() + 1UL != Period)
						return Fail(ClockResult::SourceChanged);
					if (sample.Count >= Period) return Fail(ClockResult::ReadFailed);
					const uint32_t periods = sample.Periods - Last.Periods;
					uint64_t delta = static_cast<uint64_t>(periods) * Period + sample.Count;
					if (delta < Last.Count) return Fail(ClockResult::ReadFailed);
					delta -= Last.Count;
					if (delta > UINT64_MAX - Ticks) return Fail(ClockResult::Overflow);
					Ticks += delta; Last = sample; ticks = Ticks;
					return ClockResult::Success;
				}
			};

			class TickConverter
			{
			private:
				uint32_t Numerator = 0, Denominator = 0, Remainder = 0, FastLimit = 0;
				ClockAccumulator Time;
			public:
				ClockResult Begin(uint32_t numerator, uint32_t denominator)
				{
					if (!numerator || !denominator) return ClockResult::InvalidConfiguration;
					Numerator = numerator; Denominator = denominator; Remainder = 0; Time = ClockAccumulator{};
					FastLimit = (UINT32_MAX - (denominator - 1UL)) / numerator;
					return ClockResult::Success;
				}
				ClockResult Advance(uint64_t ticks)
				{
					if (!Denominator) return ClockResult::NotRunning;
					if (ticks <= FastLimit)
					{
						const uint32_t scaled = static_cast<uint32_t>(ticks) * Numerator + Remainder;
						if (Denominator == 1) return Time.Advance(scaled);
						const ClockResult result = Time.Advance(scaled / Denominator);
						if (result != ClockResult::Success) return result;
						Remainder = scaled % Denominator;
						return ClockResult::Success;
					}
					const uint64_t quotient = ticks / Denominator;
					const uint64_t fraction = (ticks % Denominator) * Numerator + Remainder;
					if (quotient > UINT64_MAX / Numerator) return ClockResult::Overflow;
					const uint64_t whole = quotient * Numerator;
					const uint64_t extra = fraction / Denominator;
					if (extra > UINT64_MAX - whole) return ClockResult::Overflow;
					const ClockResult result = Time.AdvanceExtended(whole + extra);
					if (result != ClockResult::Success) return result;
					Remainder = static_cast<uint32_t>(fraction % Denominator);
					return ClockResult::Success;
				}
				ClockResult Advance(uint64_t ticks, ClockSnapshot& snapshot)
				{
					const ClockResult result = Advance(ticks);
					if (result == ClockResult::Success) snapshot = Snapshot();
					return result;
				}
				uint32_t Millis() const { return Time.Millis(); }
				uint32_t Micros() const { return Time.Micros(); }
				uint64_t ExtendedMicros() const { return Time.ExtendedMicros(); }
				ClockSnapshot Snapshot() const { return Time.Snapshot(); }
			};
		}
	}
}
#endif
