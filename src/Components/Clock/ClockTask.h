#ifndef _INERTIA_COMPONENTS_CLOCK_CLOCK_TASK_h_
#define _INERTIA_COMPONENTS_CLOCK_CLOCK_TASK_h_
#define _TASK_OO_CALLBACKS
#include <TSchedulerDeclarations.hpp>
#include "Model.h"

namespace Inertia
{
	namespace Components
	{
		namespace Clock
		{
			// The source's ISR preserves wraps independently of scheduler execution.
			template<typename ClockType>
			class ClockTask : public TS::Task
			{
			private:
				ClockType& Clock;
				ClockResult Result = ClockResult::NotRunning;

			public:
				ClockTask(TS::Scheduler& scheduler, ClockType& clock, uint32_t intervalMillis = 1)
					: TS::Task(intervalMillis, TASK_FOREVER, &scheduler, false), Clock(clock)
				{}

				bool Callback() override
				{
					Result = Clock.Maintain();

					if (Result != ClockResult::Success)
					{
						TS::Task::disable();
					}

					return true;
				}

				ClockResult Start()
				{

					if (TS::Task::getInterval() == 0)
					{
						return ClockResult::InvalidConfiguration;
					}

					Result = Clock.Maintain();

					if (Result == ClockResult::Success)
					{
						TS::Task::enable();
					}

					return Result;
				}

				void Stop()
				{
					TS::Task::disable();
				}

				ClockResult GetResult() const
				{
					return Result;
				}
			};
		}
	}
}
#endif
