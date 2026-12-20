#ifndef _INERTIA_COMPONENTS_SMOKE_SIGNALS_OUTPUT_TASK_h_
#define _INERTIA_COMPONENTS_SMOKE_SIGNALS_OUTPUT_TASK_h_

#ifndef _TASK_OO_CALLBACKS
#define _TASK_OO_CALLBACKS
#endif
#include <TScheduler.hpp>
#include "Model.h"

namespace Inertia
{
	namespace Components
	{
		namespace SmokeSignals
		{
			template<typename OutputType>
			class OutputTask : private TS::Task
			{
				OutputType& Output;

			public:
				using ErrorType = typename OutputType::ErrorType;

				explicit OutputTask(TS::Scheduler& scheduler, OutputType& output)
					: TS::Task(TASK_MILLISECOND, TASK_FOREVER, &scheduler, false), Output(output)
				{}

				StartResultEnum Start(const uint8_t* bytes, const uint16_t size)
				{
					const StartResultEnum result = Output.Start(bytes, size);

					if (result == StartResultEnum::Accepted)
					{
						TS::Task::enableDelayed(0);
					}

					return result;
				}

				void Cancel() { Output.Cancel(); }

				StateEnum GetState() const { return Output.GetState(); }

				ErrorType GetLastError() const { return Output.GetLastError(); }

				bool IsScheduled() { return TS::Task::isEnabled(); }

			private:
				bool Callback() final
				{
					Output.Update(static_cast<uint32_t>(micros()));
					const StateEnum state = Output.GetState();
					if (state != StateEnum::Active && state != StateEnum::Cancelling) TS::Task::disable();
					return true;
				}
			};
		}
	}
}
#endif
