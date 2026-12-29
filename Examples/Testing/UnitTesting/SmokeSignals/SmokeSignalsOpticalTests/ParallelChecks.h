#ifndef _SMOKE_SIGNALS_PARALLEL_CHECKS_h_
#define _SMOKE_SIGNALS_PARALLEL_CHECKS_h_

#include <Components/SmokeSignals/Optical/ParallelStripAdapter.h>
#include <string.h>

#define CHECK_PARALLEL(condition) do { if (!(condition)) { FailedLine = __LINE__; return false; } } while (false)

using OpticalLaneMode = Inertia::Components::SmokeSignals::Optical::LaneModeEnum;

struct ParallelTestDriver : Inertia::Components::SmokeSignals::Optical::IParallelDriver
{
	uint8_t Masks[64]{};
	bool Acquired = false;
	bool FailWrite = false;
	bool FailEnd = false;
	uint16_t Writes = 0;
	uint8_t Ends = 0;
	bool BeginOpticalOutput() override { if (Acquired) return false; Acquired = true; return true; }
	bool WriteOpticalLanes(const uint8_t* masks, uint8_t count) override
	{
		++Writes;
		if (FailWrite) return false;
		memcpy(Masks, masks, count);
		return true;
	}
	bool EndOpticalOutput() override { ++Ends; Acquired = false; memset(Masks, 0, sizeof(Masks)); return !FailEnd; }
};

static bool TestMonochromeParallelEquivalence()
{
	TestDriver monoDriver;
	ParallelTestDriver parallelDriver;
	MonochromeOutput<3> mono(monoDriver);
	Inertia::Components::SmokeSignals::Optical::ParallelOutput<1, 3> parallel(parallelDriver);
	const uint8_t payload[] = { 0x00, 0xFF, 0xA5 };
	for (uint8_t size = 1; size <= sizeof(payload); ++size)
	{
		CHECK_PARALLEL(mono.Start(payload, size) == StartResultEnum::Accepted);
		CHECK_PARALLEL(parallel.Start(payload, size) == StartResultEnum::Accepted);
		uint32_t now = UINT32_MAX - 100000UL;
		const uint16_t dataCells = static_cast<uint16_t>((2 * (size + 2) + 1) * 5);
		for (uint16_t cell = 0; cell < 12 + 1 + dataCells; ++cell)
		{
			mono.Update(now);
			parallel.Update(now);
			CHECK_PARALLEL(mono.GetState() == StateEnum::Active && parallel.GetState() == StateEnum::Active);
			CHECK_PARALLEL(parallelDriver.Masks[0] == (monoDriver.Level ? 7 : 0));
			CHECK_PARALLEL(monoDriver.Writes == parallelDriver.Writes);
			now += cell == 12 ? 50000UL : 25000UL;
		}
		mono.Update(now);
		parallel.Update(now);
		CHECK_PARALLEL(!monoDriver.Level && parallelDriver.Masks[0] == 0);
		now += 50000UL;
		mono.Update(now);
		parallel.Update(now);
		CHECK_PARALLEL(mono.GetState() == StateEnum::Completed && parallel.GetState() == StateEnum::Completed);
		CHECK_PARALLEL(monoDriver.Ends == size && parallelDriver.Ends == size);
	}
	return true;
}

template<uint8_t Lanes, OpticalLaneMode LaneMode>
static bool TestParallelWaveform()
{
	using Output = Inertia::Components::SmokeSignals::Optical::ParallelOutput<Lanes, 1, LaneMode>;
	constexpr bool Rgb = LaneMode == OpticalLaneMode::Rgb;
	ParallelTestDriver driver;
	Inertia::Components::SmokeSignals::Optical::IParallelDriver& driverInterface = driver;
	Output output(driverInterface);
	const uint8_t payload[] = { 0xA5 };
	const uint8_t codes[] = { 0x05, 0x06, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E,
		0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x19, 0x1A };
	const uint8_t nibbles[] = { 10, 5, 10, 6, 10, 6 };
	const uint8_t colors[] = { 7, 6, 3, 5, 2, 4, 1 };
	uint8_t exponent = 0;
	for (uint8_t n = Lanes; n > 1; n /= 2) ++exponent;
	const uint8_t profile = exponent + (Rgb ? 8 : 0);
	const uint8_t profileCode = codes[profile];
	CHECK_PARALLEL(output.Start(payload, sizeof(payload)) == StartResultEnum::Accepted);
	uint32_t now = UINT32_MAX - 100000UL;
	uint8_t highIndex = 0;
	for (uint8_t cell = 0; cell < 12; ++cell)
	{
		const bool high = cell < 4 ? (cell % 2 == 0) : cell < 6 ? true : cell == 6 ? false
			: (profileCode & (0x10U >> (cell - 7))) != 0;
		const uint8_t expected = high ? (Rgb ? colors[highIndex % 7] : 7) : 0;
		if (high) ++highIndex;
		output.Update(now);
		CHECK_PARALLEL(output.GetState() == StateEnum::Active);
		for (uint8_t lane = 0; lane < Lanes; ++lane) CHECK_PARALLEL(driver.Masks[lane] == expected);
		now += 25000UL;
	}
	output.Update(now);
	for (uint8_t lane = 0; lane < Lanes; ++lane) CHECK_PARALLEL(driver.Masks[lane] == 0);
	now += 50000UL;
	const uint16_t streams = Rgb ? Lanes * 3 : Lanes;
	const uint16_t groups = 6 / streams + 1;
	for (uint16_t group = 0; group < groups; ++group)
	{
		for (uint8_t cell = 0; cell < 5; ++cell)
		{
			output.Update(now);
			CHECK_PARALLEL(output.GetState() == StateEnum::Active);
			for (uint8_t lane = 0; lane < Lanes; ++lane)
			{
				uint8_t mask = 0;
				for (uint8_t channel = 0; channel < (Rgb ? 3 : 1); ++channel)
				{
					const uint16_t index = group * streams + lane * (Rgb ? 3 : 1) + channel;
					const uint8_t code = index < 6 ? codes[nibbles[index]] : 0x07;
					if (code & (0x10U >> cell)) mask |= Rgb ? (4U >> channel) : 7;
				}
				CHECK_PARALLEL(driver.Masks[lane] == mask);
			}
			now += 25000UL;
		}
	}
	output.Update(now);
	for (uint8_t lane = 0; lane < Lanes; ++lane) CHECK_PARALLEL(driver.Masks[lane] == 0);
	now += 50000UL;
	output.Update(now);
	CHECK_PARALLEL(output.GetState() == StateEnum::Completed && driver.Ends == 1 && !driver.Acquired);
	return true;
}

static bool TestParallelFailures()
{
	using Output = Inertia::Components::SmokeSignals::Optical::ParallelOutput<4, 1, OpticalLaneMode::Rgb>;
	ParallelTestDriver driver;
	Output output(driver);
	const uint8_t payload[] = { 1 };
	CHECK_PARALLEL(output.Start(nullptr, 1) == StartResultEnum::Rejected);
	CHECK_PARALLEL(output.Start(payload, 1) == StartResultEnum::Accepted);
	CHECK_PARALLEL(output.Start(payload, 1) == StartResultEnum::Busy);
	output.Update(0);
	const uint16_t writes = driver.Writes;
	output.Update(1);
	CHECK_PARALLEL(driver.Writes == writes);
	output.Cancel();
	CHECK_PARALLEL(output.GetState() == StateEnum::Cancelling);
	output.Update(2);
	CHECK_PARALLEL(output.GetState() == StateEnum::Cancelled && driver.Ends == 1);
	CHECK_PARALLEL(output.Start(payload, 1) == StartResultEnum::Accepted);
	output.Update(0);
	output.Update(31251);
	CHECK_PARALLEL(output.GetState() == StateEnum::Failed && output.GetLastError() == OpticalError::TimingOverrun);
	CHECK_PARALLEL(output.Start(payload, 1) == StartResultEnum::Accepted);
	driver.FailWrite = true;
	driver.FailEnd = true;
	output.Update(0);
	CHECK_PARALLEL(output.GetState() == StateEnum::Failed && output.GetLastError() == OpticalError::WriteFailed);
	CHECK_PARALLEL(output.HasCleanupFailed());
	CHECK_PARALLEL(output.Start(nullptr, 1) == StartResultEnum::Rejected);
	CHECK_PARALLEL(output.HasCleanupFailed() && output.GetState() == StateEnum::Failed);
	return true;
}

static bool TestParallelStripAdapter()
{
	struct Transport
	{
		uint8_t Frame[32]{};
		bool Fail = false;
		bool Push(const uint8_t* data, size_t size) { if (Fail || size != sizeof(Frame)) return false; memcpy(Frame, data, size); return true; }
	} transport;
	using Adapter = Inertia::Components::SmokeSignals::Optical::ParallelStripAdapter<Transport, 8, 1, 1, 4, 4, 5, 40>;
	Adapter driver(transport);
	const uint8_t masks[] = { 4, 2, 1, 7 };
	CHECK_PARALLEL(driver.BeginOpticalOutput());
	CHECK_PARALLEL(!driver.WriteOpticalLanes(nullptr, 4));
	CHECK_PARALLEL(!driver.WriteOpticalLanes(masks, 3));
	CHECK_PARALLEL(driver.WriteOpticalLanes(masks, 4));
	const uint8_t expected[] = { 5, 40, 5, 0, 0, 0, 0, 0, 40, 5, 5, 0, 0, 0, 0, 0,
		5, 5, 40, 0, 0, 0, 0, 0, 40, 40, 40, 0, 0, 0, 0, 0 };
	CHECK_PARALLEL(memcmp(transport.Frame, expected, sizeof(expected)) == 0);
	CHECK_PARALLEL(driver.EndOpticalOutput());
	for (uint8_t i = 0; i < sizeof(transport.Frame); ++i) CHECK_PARALLEL(transport.Frame[i] == 0);
	Inertia::Components::SmokeSignals::Optical::IParallelDriver& driverInterface = driver;
	Inertia::Components::SmokeSignals::Optical::ParallelOutput<4, 1, OpticalLaneMode::Rgb> output(driverInterface);
	const uint8_t payload[] = { 0xA5 };
	CHECK_PARALLEL(output.Start(payload, sizeof(payload)) == StartResultEnum::Accepted);
	output.Update(0);
	for (uint8_t lane = 0; lane < 4; ++lane)
	{
		const uint8_t offset = lane * 8;
		CHECK_PARALLEL(transport.Frame[offset] == 40 && transport.Frame[offset + 1] == 40
			&& transport.Frame[offset + 2] == 40 && transport.Frame[offset + 3] == 0);
	}
	output.Cancel();
	output.Update(1);
	CHECK_PARALLEL(output.GetState() == StateEnum::Cancelled);
	for (uint8_t i = 0; i < sizeof(transport.Frame); ++i) CHECK_PARALLEL(transport.Frame[i] == 0);
	CHECK_PARALLEL(driver.BeginOpticalOutput());
	transport.Fail = true;
	CHECK_PARALLEL(!driver.WriteOpticalLanes(masks, 4));
	CHECK_PARALLEL(!driver.EndOpticalOutput());
	transport.Fail = false;
	CHECK_PARALLEL(!driver.BeginOpticalOutput());
	return true;
}

static bool TestParallelLaneRenderer()
{
	using Renderer = Inertia::Components::SmokeSignals::Optical::ParallelLaneRenderer<
		2, 16, 1, 4, OpticalLaneMode::Rgb, 12>;
	static_assert(Renderer::RequiredLedCount == 11, "4 lanes of 2 LEDs with 1-LED gaps need 11 LEDs.");

	struct Sink : Inertia::Components::SmokeSignals::Optical::IOpticalPixelSink
	{
		uint16_t Count = 12;
		bool Active[12]{};
		uint8_t Masks[12]{};

		uint16_t GetPixelCount() const override { return Count; }

		void SetPixel(const uint16_t index, const bool active, const uint8_t colorMask) override
		{
			if (index < 12)
			{
				Active[index] = active;
				Masks[index] = colorMask;
			}
		}
	} sink;

	Renderer renderer{};
	const uint8_t payload[] = { 0xA5 };
	CHECK_PARALLEL(!renderer.IsActive());
	CHECK_PARALLEL(renderer.Start(nullptr, 1) == Renderer::ErrorEnum::InvalidPayload);
	CHECK_PARALLEL(renderer.Start(payload, 0) == Renderer::ErrorEnum::InvalidPayload);
	CHECK_PARALLEL(renderer.Start(payload, 17) == Renderer::ErrorEnum::PayloadTooLarge);

	CHECK_PARALLEL(renderer.Start(payload, sizeof(payload)) == Renderer::ErrorEnum::None);
	CHECK_PARALLEL(renderer.IsActive());
	CHECK_PARALLEL(renderer.Start(payload, sizeof(payload)) == Renderer::ErrorEnum::Busy);

	// Pixel count smaller than RequiredLedCount fails cleanly and blacks out all sink pixels.
	sink.Count = 10;
	CHECK_PARALLEL(renderer.Render(sink, 0));
	CHECK_PARALLEL(renderer.GetLastError() == Renderer::ErrorEnum::InvalidPayload);
	CHECK_PARALLEL(!renderer.IsActive());
	for (uint8_t i = 0; i < 10; ++i) CHECK_PARALLEL(!sink.Active[i] && sink.Masks[i] == 0);

	// Valid render activates all 4 lane blobs (0-1, 3-4, 6-7, 9-10) and leaves gaps/tail inactive.
	sink.Count = 12;
	CHECK_PARALLEL(renderer.Start(payload, sizeof(payload)) == Renderer::ErrorEnum::None);
	CHECK_PARALLEL(renderer.Render(sink, 0));
	CHECK_PARALLEL(renderer.IsActive());
	for (uint8_t lane = 0; lane < 4; ++lane)
	{
		const uint8_t start = lane * 3;
		CHECK_PARALLEL(sink.Active[start] && sink.Masks[start] == 0x07);
		CHECK_PARALLEL(sink.Active[start + 1] && sink.Masks[start + 1] == 0x07);
		if (lane < 3) CHECK_PARALLEL(!sink.Active[start + 2] && sink.Masks[start + 2] == 0);
	}
	CHECK_PARALLEL(!sink.Active[11] && sink.Masks[11] == 0);

	// Mid-cell render skips redundant frame output; next cell boundary redraws.
	CHECK_PARALLEL(!renderer.Render(sink, 1000));
	CHECK_PARALLEL(renderer.Render(sink, 25000));
	for (uint8_t lane = 0; lane < 4; ++lane)
	{
		const uint8_t start = lane * 3;
		CHECK_PARALLEL(sink.Active[start] && sink.Masks[start] == 0);
		CHECK_PARALLEL(sink.Active[start + 1] && sink.Masks[start + 1] == 0);
	}

	// Cancel produces a clean blackout on the next Render call.
	renderer.Cancel();
	CHECK_PARALLEL(renderer.Render(sink, 25100));
	CHECK_PARALLEL(!renderer.IsActive());
	for (uint8_t i = 0; i < 12; ++i) CHECK_PARALLEL(!sink.Active[i] && sink.Masks[i] == 0);
	return true;
}

#undef CHECK_PARALLEL
#endif
