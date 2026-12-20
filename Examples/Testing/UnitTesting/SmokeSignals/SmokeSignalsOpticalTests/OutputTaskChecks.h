#ifndef _SMOKE_SIGNALS_OUTPUT_TASK_CHECKS_h_
#define _SMOKE_SIGNALS_OUTPUT_TASK_CHECKS_h_

#include <Components/SmokeSignals/OutputTask.h>

#define CHECK_TASK(condition) do { if (!(condition)) { FailedLine = __LINE__; return false; } } while (false)

struct TaskTestOutput
{
	using ErrorType = uint8_t;

	StateEnum State = StateEnum::Idle;
	uint8_t Updates = 0;
	uint8_t CleanupCalls = 0;
	uint8_t Error = 0;
	bool Fail = false;

	StartResultEnum Start(const uint8_t* bytes, uint16_t size)
	{
		if (State == StateEnum::Active || State == StateEnum::Cancelling) return StartResultEnum::Busy;
		if (bytes == nullptr || size == 0) { Error = 1; return StartResultEnum::Rejected; }
		State = StateEnum::Active;
		Updates = 0;
		Error = 0;
		return StartResultEnum::Accepted;
	}

	void Update(uint32_t)
	{
		++Updates;
		if (State == StateEnum::Cancelling) { ++CleanupCalls; State = StateEnum::Cancelled; }
		else if (Fail) { ++CleanupCalls; Error = 2; State = StateEnum::Failed; }
		else if (Updates == 2) { ++CleanupCalls; State = StateEnum::Completed; }
	}
	void Cancel() { if (State == StateEnum::Active) State = StateEnum::Cancelling; }
	StateEnum GetState() const { return State; }
	uint8_t GetLastError() const { return Error; }
};

template<typename OutputType>
static bool RunScheduledOutput(TS::Scheduler& scheduler, OutputTask<OutputType>& task, uint32_t timeoutMicros = 100000UL)
{
	const uint32_t started = micros();
	while (task.IsScheduled() && static_cast<uint32_t>(micros() - started) < timeoutMicros) scheduler.execute();
	return !task.IsScheduled();
}

static bool TestOutputTask()
{
	TS::Scheduler scheduler;
	TaskTestOutput output;
	OutputTask<TaskTestOutput> task(scheduler, output);
	const uint8_t payload[] = { 0xA5 };
	CHECK_TASK(!task.IsScheduled());
	CHECK_TASK(task.Start(nullptr, 1) == StartResultEnum::Rejected && task.GetLastError() == 1);
	CHECK_TASK(!task.IsScheduled());
	CHECK_TASK(task.Start(payload, 1) == StartResultEnum::Accepted && task.IsScheduled());
	CHECK_TASK(task.Start(payload, 1) == StartResultEnum::Busy && task.IsScheduled());
	CHECK_TASK(RunScheduledOutput(scheduler, task));
	CHECK_TASK(task.GetState() == StateEnum::Completed && output.Updates == 2 && output.CleanupCalls == 1);
	CHECK_TASK(task.Start(payload, 1) == StartResultEnum::Accepted);
	task.Cancel();
	CHECK_TASK(task.GetState() == StateEnum::Cancelling && task.IsScheduled());
	CHECK_TASK(RunScheduledOutput(scheduler, task));
	CHECK_TASK(task.GetState() == StateEnum::Cancelled && output.CleanupCalls == 2);
	output.Fail = true;
	CHECK_TASK(task.Start(payload, 1) == StartResultEnum::Accepted);
	CHECK_TASK(RunScheduledOutput(scheduler, task));
	CHECK_TASK(task.GetState() == StateEnum::Failed && task.GetLastError() == 2 && output.CleanupCalls == 3);
	return true;
}

static bool TestScheduledOpticalOutput()
{
	TS::Scheduler scheduler;
	TestDriver driver;
	MonochromeOutput<1> output(driver);
	OutputTask<MonochromeOutput<1>> task(scheduler, output);
	const uint8_t payload[] = { 0xA5 };
	CHECK_TASK(task.Start(payload, sizeof(payload)) == StartResultEnum::Accepted);
	CHECK_TASK(RunScheduledOutput(scheduler, task, 5000000UL));
	CHECK_TASK(task.GetState() == StateEnum::Completed && driver.Ends == 1 && !driver.Acquired);
	CHECK_TASK(task.Start(payload, sizeof(payload)) == StartResultEnum::Accepted);
	driver.EndOk = false;
	task.Cancel();
	CHECK_TASK(RunScheduledOutput(scheduler, task));
	CHECK_TASK(task.GetState() == StateEnum::Failed && task.GetLastError() == OpticalError::CleanupFailed);
	CHECK_TASK(output.HasCleanupFailed() && driver.Ends == 2 && !driver.Acquired);
	return true;
}

#undef CHECK_TASK
#endif
