#ifndef _INERTIA_COMPONENTS_CLOCK_ELAPSED_CLOCK_h_
#define _INERTIA_COMPONENTS_CLOCK_ELAPSED_CLOCK_h_
#include "ExtendedCounter.h"

namespace Inertia
{
	namespace Components
	{
		namespace Clock
		{
			template<typename SourceType>
			class ElapsedClock
			{
			private:
				SourceType& Source;
				ExtendedCounter<SourceType> Counter;
				TickConverter Converter;
				uint64_t LastTicks = 0;
				ClockState State = ClockState::Stopped;
			public:
				explicit ElapsedClock(SourceType& source) : Source(source), Counter(source) {}
				ClockResult Begin()
				{
					ClockResult result = Counter.Begin();
					if (result == ClockResult::Success)
						result = Converter.Begin(Source.GetTickMicrosNumerator(), Source.GetTickMicrosDenominator());
					LastTicks = 0;
					State = result == ClockResult::Success ? ClockState::Running : ClockState::Faulted;
					return result;
				}
				void Stop() { Counter.Stop(); State = ClockState::Stopped; }
				ClockState GetState() const { return State; }
				ClockResult Update()
				{
					if (State != ClockState::Running) return ClockResult::NotRunning;
					uint64_t ticks = 0;
					ClockResult result = Counter.Read(ticks);
					if (result == ClockResult::Success) result = Converter.Advance(ticks - LastTicks);
					if (result == ClockResult::Success) LastTicks = ticks;
					else State = ClockState::Faulted;
					return result;
				}
				uint32_t Millis() const { return Converter.Millis(); }
				uint32_t Micros() const { return Converter.Micros(); }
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
					if (result == ClockResult::Success) value = Converter.ExtendedMicros();
					return result;
				}
				ClockResult Read(ClockSnapshot& snapshot)
				{
					const ClockResult result = Update();
					if (result == ClockResult::Success) snapshot = Converter.Snapshot();
					return result;
				}
			};
		}
	}
}
#endif
