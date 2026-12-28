#ifndef _INERTIA_COMPONENTS_CLOCK_SMOOTHED_CLOCK_h_
#define _INERTIA_COMPONENTS_CLOCK_SMOOTHED_CLOCK_h_
#include "ClockAccumulator.h"

namespace Inertia
{
	namespace Components
	{
		namespace Clock
		{
			// Read advances time and pays existing negative correction debt. Only Maintain
			// schedules new correction events; it never runs a loop for overdue events.
			template<typename SourceType>
			class SmoothedClock
			{
			private:
				SourceType& Source;
				uint64_t Last = 0, LastMaintenance = 0, Debt = 0;
				ClockAccumulator Time;
				int32_t Rate = 0;
				uint32_t Phase = 0;
				ClockState State = ClockState::Stopped;
				ClockResult Fail(ClockResult result) { State = ClockState::Faulted; return result; }
				ClockResult AdvanceRaw(uint64_t rawMicros)
				{
					if (rawMicros < Last) return Fail(ClockResult::SourceChanged);
					uint64_t elapsed = rawMicros - Last;
					const uint64_t withheld = elapsed < Debt ? elapsed : Debt;
					elapsed -= withheld;
					const ClockResult result = Time.AdvanceExtended(elapsed);
					if (result != ClockResult::Success) return Fail(result);
					Debt -= withheld; Last = rawMicros;
					return ClockResult::Success;
				}
			public:
				explicit SmoothedClock(SourceType& source) : Source(source) {}
				ClockResult Begin()
				{
					uint64_t sample = 0;
					const ClockResult result = Source.ReadExtendedMicros(sample);
					if (result != ClockResult::Success) return Fail(result);
					Last = LastMaintenance = sample;
					Time = ClockAccumulator{}; Debt = 0; Phase = 0; State = ClockState::Running;
					return ClockResult::Success;
				}
				void Stop() { State = ClockState::Stopped; }
				ClockState GetState() const { return State; }
				ClockResult Update()
				{
					if (State != ClockState::Running) return ClockResult::NotRunning;
					uint64_t raw = 0;
					const ClockResult result = Source.ReadExtendedMicros(raw);
					return result == ClockResult::Success ? AdvanceRaw(raw) : Fail(result);
				}
				uint32_t Millis() const { return Time.Millis(); }
				uint32_t Micros() const { return Time.Micros(); }
				ClockResult ReadMillis(uint32_t& value)
				{
					const ClockResult result = Update();
					if (result == ClockResult::Success) value = Millis();
					return result;
				}
				ClockResult ReadMicros(uint32_t& value)
				{
					const ClockResult result = Update();
					if (result == ClockResult::Success) value = Micros();
					return result;
				}
				ClockResult ReadExtendedMicros(uint64_t& value)
				{
					const ClockResult result = Update();
					if (result == ClockResult::Success) value = Time.ExtendedMicros();
					return result;
				}
				ClockResult Read(ClockSnapshot& snapshot)
				{
					const ClockResult result = Update();
					if (result == ClockResult::Success) snapshot = Time.Snapshot();
					return result;
				}
				ClockResult ReadPair(ClockSnapshot& rawSnapshot, ClockSnapshot& snapshot)
				{
					if (State != ClockState::Running) return ClockResult::NotRunning;
					ClockSnapshot raw{};
					const ClockResult result = Source.Read(raw);
					if (result != ClockResult::Success) return Fail(result);
					const ClockResult advanced = AdvanceRaw(raw.ExtendedMicros());
					if (advanced != ClockResult::Success) return advanced;
					rawSnapshot = raw;
					snapshot = Time.Snapshot();
					return ClockResult::Success;
				}
				ClockResult Maintain()
				{
					const ClockResult result = Update();
					if (result != ClockResult::Success) return result;
					const uint64_t elapsed = Last - LastMaintenance;
					const uint32_t magnitude = Rate < 0 ? static_cast<uint32_t>(-Rate) : static_cast<uint32_t>(Rate);
					const uint64_t fraction = (elapsed % 1000000000ULL) * magnitude + Phase;
					const uint64_t events = (elapsed / 1000000000ULL) * magnitude + fraction / 1000000000ULL;
					if (Rate < 0)
					{
						if (events > UINT64_MAX - Debt) return Fail(ClockResult::Overflow);
						Debt += events;
					}
					else
					{
						const ClockResult advanced = Time.AdvanceExtended(events);
						if (advanced != ClockResult::Success) return Fail(advanced);
					}
					Phase = static_cast<uint32_t>(fraction % 1000000000ULL); LastMaintenance = Last;
					return ClockResult::Success;
				}
				ClockResult SetRatePpb(int32_t rate)
				{
					if (rate <= -1000000000L || rate >= 1000000000L) return ClockResult::InvalidConfiguration;
					const ClockResult result = Maintain();
					if (result != ClockResult::Success) return result;
					if ((rate < 0) != (Rate < 0)) Phase = 0;
					Rate = rate;
					return ClockResult::Success;
				}
				int32_t GetRatePpb() const { return Rate; }
			};
		}
	}
}
#endif
