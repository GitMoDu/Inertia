#ifndef _INERTIA_COMPONENTS_DATE_TIME_MILLISECOND_ACCUMULATOR_h_
#define _INERTIA_COMPONENTS_DATE_TIME_MILLISECOND_ACCUMULATOR_h_

#include "Model.h"

namespace Inertia
{
	namespace Components
	{
		namespace DateTime
		{
			/// <summary>
			/// Accumulates elapsed milliseconds and consumes whole requested time units.
			/// </summary>
			class MillisecondAccumulator
			{
			private:
				static constexpr uint64_t AccumulateMax = UINT64_MAX;

			private:
				uint64_t AccumulatedMillis = 0;

			public:
				/// <summary>
				/// Adds elapsed milliseconds to the accumulator, saturating at its maximum value.
				/// Negative values are ignored, and do not affect the accumulated value.
				/// </summary>
				/// <param name="elapsedMillis">The elapsed milliseconds to accumulate.</param>
				template<typename elapsed_t>
				void Accumulate(const elapsed_t elapsedMillis)
				{
					static_assert(IntegerSignal::TypeTraits::TypeSign::is_unsigned<elapsed_t>::value
						|| IntegerSignal::TypeTraits::TypeSign::is_signed<elapsed_t>::value,
						"Elapsed milliseconds must be an integer type.");

					using UsingUnsignedType = typename IntegerSignal::TypeTraits::TypeSign::IsUnsignedType<elapsed_t>::type;

					AccumulateValue(elapsedMillis, UsingUnsignedType{});
				}

				uint64_t ConsumeMilliseconds() { return Consume<1>(); }
				uint64_t ConsumeSeconds() { return Consume<MillisecondsPerSecond>(); }
				uint64_t ConsumeHours() { return Consume<MillisecondsPerHour>(); }
				uint64_t ConsumeDays() { return Consume<MillisecondsPerDay>(); }
				uint64_t GetAccumulatedMillis() const { return AccumulatedMillis; }

				void Reset()
				{
					AccumulatedMillis = 0;
				}

			private:
				template<typename T>
				void AccumulateValue(const T elapsedMillis, IntegerSignal::TypeTraits::TypeDispatch::TrueType)
				{
					using unsigned_t = typename IntegerSignal::TypeTraits::TypeSign::make_unsigned<T>::type;
					AccumulateUnsigned(static_cast<unsigned_t>(elapsedMillis));
				}

				template<typename T>
				void AccumulateValue(const T elapsedMillis, IntegerSignal::TypeTraits::TypeDispatch::FalseType)
				{
					if (elapsedMillis > 0)
					{
						using unsigned_t = typename IntegerSignal::TypeTraits::TypeSign::make_unsigned<T>::type;
						AccumulateUnsigned(static_cast<unsigned_t>(elapsedMillis));
					}
				}

				template<typename T>
				void AccumulateUnsigned(const T elapsedMillis)
				{
					AccumulatedMillis = elapsedMillis > AccumulateMax - AccumulatedMillis
						? AccumulateMax
						: AccumulatedMillis + elapsedMillis;
				}

				template<uint64_t UnitMillis>
				uint64_t Consume()
				{
					static_assert(UnitMillis > 0, "Consumed time unit must be greater than zero.");
					const uint64_t units = AccumulatedMillis / UnitMillis;
					AccumulatedMillis %= UnitMillis;
					return units;
				}
			};
		}
	}
}
#endif
