#ifndef _SMOKE_SIGNALS_OPTICAL_CHECKS_h_
#define _SMOKE_SIGNALS_OPTICAL_CHECKS_h_

#include <Components/SmokeSignals/Optical/MonochromeOutput.h>

using namespace Inertia::Components::SmokeSignals;
using Inertia::Components::SmokeSignals::Optical::MonochromeOutput;
using OpticalError = Inertia::Components::SmokeSignals::Optical::ErrorEnum;

static unsigned FailedLine = 0;
#define CHECK(condition) do { if (!(condition)) { FailedLine = __LINE__; return false; } } while (false)

struct TestDriver : Inertia::Components::SmokeSignals::Optical::IMonochromeDriver
{
	bool AcquireOk = true;
	bool WriteOk = true;
	bool EndOk = true;
	bool Acquired = false;
	bool Level = false;
	uint16_t Writes = 0;
	uint8_t Ends = 0;

	bool BeginOpticalOutput() override { if (!AcquireOk || Acquired) return false; Acquired = true; return true; }
	bool WriteOpticalLevel(const bool high) override { ++Writes; if (!WriteOk) return false; Level = high; return true; }
	bool EndOpticalOutput() override { ++Ends; Acquired = false; if (!EndOk) return false; Level = false; return true; }
};

struct OtherDriverInterface
{
	virtual void Begin() = 0;
	virtual void Write(bool high) = 0;
	virtual void End() = 0;
};

struct CombinedTestDriver : TestDriver, OtherDriverInterface
{
	uint8_t OtherCalls = 0;
	void Begin() override { ++OtherCalls; }
	void Write(bool) override { ++OtherCalls; }
	void End() override { ++OtherCalls; }
};

static bool TestMultipleInterfaces()
{
	CombinedTestDriver driver;
	MonochromeOutput<1> output(driver);
	const uint8_t payload[] = { 0xA5 };
	CHECK(output.Start(payload, sizeof(payload)) == StartResultEnum::Accepted);
	CHECK(driver.Acquired && driver.OtherCalls == 0);
	output.Update(0);
	CHECK(driver.Level && driver.Writes == 1 && driver.OtherCalls == 0);
	output.Cancel();
	output.Update(1);
	CHECK(output.GetState() == StateEnum::Cancelled && driver.Ends == 1 && driver.OtherCalls == 0);
	OtherDriverInterface& other = driver;
	other.Begin();
	other.Write(true);
	other.End();
	CHECK(driver.OtherCalls == 3 && driver.Writes == 1 && driver.Ends == 1);
	return true;
}

static bool TestWaveform()
{
	TestDriver sink;
	Inertia::Components::SmokeSignals::Optical::IMonochromeDriver& driver = sink;
	MonochromeOutput<1> output(driver);
	const uint8_t bytes[] = { 0xA5 };
	static const char discovery[] = "101011000101";
	static const char encoded[] = "10011011001001101101100110110100111";
	CHECK(output.Start(bytes, sizeof(bytes)) == StartResultEnum::Accepted);
	CHECK(sink.Acquired);
	uint32_t now = UINT32_MAX - 100000UL;
	for (uint8_t i = 0; i < 12; ++i)
	{
		output.Update(now);
		CHECK(output.GetState() == StateEnum::Active);
		CHECK(sink.Level == (discovery[i] == '1'));
		now += 50000UL;
	}
	output.Update(now);
	CHECK(!sink.Level);
	now += 100000UL;
	for (uint8_t i = 0; i < 35; ++i)
	{
		output.Update(now);
		CHECK(output.GetState() == StateEnum::Active);
		CHECK(sink.Level == (encoded[i] == '1'));
		now += 50000UL;
	}
	output.Update(now);
	CHECK(output.GetState() == StateEnum::Active);
	CHECK(!sink.Level);
	now += 100000UL;
	output.Update(now);
	CHECK(output.GetState() == StateEnum::Completed);
	CHECK(output.GetLastError() == OpticalError::None);
	CHECK(!output.HasCleanupFailed());
	CHECK(!sink.Acquired && !sink.Level && sink.Ends == 1);
	return true;
}

static bool TestStartsAndCancellation()
{
	TestDriver sink;
	MonochromeOutput<2> output(sink);
	const uint8_t bytes[] = { 1, 2, 3 };
	CHECK(output.Start(nullptr, 1) == StartResultEnum::Rejected);
	CHECK(output.GetState() == StateEnum::Idle && output.GetLastError() == OpticalError::InvalidPayload);
	CHECK(output.Start(bytes, 0) == StartResultEnum::Rejected);
	CHECK(output.Start(bytes, 3) == StartResultEnum::Rejected);
	CHECK(output.GetLastError() == OpticalError::PayloadTooLarge);
	sink.AcquireOk = false;
	CHECK(output.Start(bytes, 2) == StartResultEnum::Rejected);
	CHECK(output.GetLastError() == OpticalError::AcquireFailed && !sink.Acquired);
	sink.AcquireOk = true;
	CHECK(output.Start(bytes, 2) == StartResultEnum::Accepted);
	CHECK(output.GetLastError() == OpticalError::None);
	CHECK(output.Start(nullptr, 0) == StartResultEnum::Busy);
	CHECK(output.GetLastError() == OpticalError::None && sink.Acquired);
	output.Update(0);
	CHECK(sink.Level);
	const uint16_t writes = sink.Writes;
	output.Update(1);
	CHECK(sink.Writes == writes);
	output.Cancel();
	output.Cancel();
	CHECK(output.GetState() == StateEnum::Cancelling && sink.Acquired);
	CHECK(output.Start(bytes, 1) == StartResultEnum::Busy);
	output.Update(2);
	CHECK(output.GetState() == StateEnum::Cancelled && !sink.Acquired && !sink.Level);
	CHECK(sink.Ends == 1);
	CHECK(output.Start(nullptr, 1) == StartResultEnum::Rejected);
	CHECK(output.GetState() == StateEnum::Cancelled && output.GetLastError() == OpticalError::InvalidPayload);
	CHECK(output.Start(bytes, 1) == StartResultEnum::Accepted);
	CHECK(output.GetLastError() == OpticalError::None);
	output.Cancel();
	output.Update(3);
	CHECK(output.GetState() == StateEnum::Cancelled && sink.Ends == 2);
	return true;
}

static bool TestFailures()
{
	TestDriver sink;
	MonochromeOutput<1> output(sink);
	const uint8_t bytes[] = { 1 };
	CHECK(output.Start(bytes, 1) == StartResultEnum::Accepted);
	output.Update(0);
	output.Update(62500UL);
	CHECK(output.GetState() == StateEnum::Active && output.GetLastError() == OpticalError::None);
	output.Update(112501UL);
	CHECK(output.GetState() == StateEnum::Failed && output.GetLastError() == OpticalError::TimingOverrun);
	CHECK(!sink.Acquired && !output.HasCleanupFailed());

	CHECK(output.Start(bytes, 1) == StartResultEnum::Accepted);
	sink.WriteOk = false;
	sink.EndOk = false;
	output.Update(0);
	CHECK(output.GetState() == StateEnum::Failed && output.GetLastError() == OpticalError::WriteFailed);
	CHECK(output.HasCleanupFailed() && !sink.Acquired);
	sink.WriteOk = true;
	CHECK(output.Start(bytes, 1) == StartResultEnum::Accepted);
	CHECK(!output.HasCleanupFailed() && output.GetLastError() == OpticalError::None);
	output.Cancel();
	output.Update(0);
	CHECK(output.GetState() == StateEnum::Failed && output.GetLastError() == OpticalError::CleanupFailed);
	CHECK(output.HasCleanupFailed());
	return true;
}

#undef CHECK
#endif
