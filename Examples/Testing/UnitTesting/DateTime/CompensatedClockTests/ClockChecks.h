#ifndef _INERTIA_COMPENSATED_CLOCK_CHECKS_h_
#define _INERTIA_COMPENSATED_CLOCK_CHECKS_h_

#include <Components/DateTime/CompensatedClock.h>
#include <Drivers/Light/LedStrip/FrameCompensatedClock.h>
#include <Drivers/Light/LedStrip/FrameNotifyingTransport.h>

struct FakeMillisSource
{
	uint32_t Value = 0;
	uint32_t Millis() const { return Value; }
};

bool CheckSourceAndRollover()
{
	FakeMillisSource source;
	source.Value = UINT32_MAX - 2;
	Inertia::Components::DateTime::CompensatedClock<FakeMillisSource> clock(source);
	if (clock.Millis() != UINT32_MAX - 2 || !clock.SetRatePpm(500000)) return false;
	source.Value = 3;
	return clock.Millis() == 6 && clock.Millis() == 6;
}

bool CheckRateAndRemainders()
{
	FakeMillisSource source;
	Inertia::Components::DateTime::CompensatedClock<FakeMillisSource> clock(source);
	if (!clock.SetRatePpm(1000)) return false;
	for (uint16_t i = 1; i <= 1000; ++i)
	{
		source.Value = i;
		if (clock.Millis() != i + i / 1000) return false;
	}
	if (!clock.SetRatePpm(-1000)) return false;
	for (uint16_t i = 1; i <= 1000; ++i)
	{
		source.Value = 1000 + i;
		if (clock.Millis() != 1001UL + i - i / 1000) return false;
	}
	return true;
}

bool CheckRateChangesAndBounds()
{
	FakeMillisSource source;
	Inertia::Components::DateTime::CompensatedClock<FakeMillisSource> clock(source);
	if (!clock.SetRatePpm(500000)) return false;
	source.Value = 1;
	if (!clock.SetRatePpm(0) || clock.Millis() != 1) return false;
	source.Value = 5;
	if (!clock.SetRatePpm(500000) || clock.Millis() != 5) return false;
	source.Value = 6;
	if (clock.Millis() != 7) return false;
	if (clock.SetRatePpm(-1000000) || clock.SetRatePpm(1000001)) return false;
	if (clock.GetRatePpm() != 500000) return false;
	return clock.SetRatePpm(-999999) && clock.SetRatePpm(1000000);
}

bool CheckLargeElapsed()
{
	FakeMillisSource source;
	Inertia::Components::DateTime::CompensatedClock<FakeMillisSource> clock(source);
	if (!clock.SetRatePpm(1000000)) return false;
	source.Value = UINT32_MAX;
	return clock.Millis() == UINT32_MAX - 1;
}

bool CheckOffsets()
{
	FakeMillisSource source;
	Inertia::Components::DateTime::CompensatedClock<FakeMillisSource> clock(source);
	clock.ForwardMillis(UINT32_MAX);
	clock.ForwardMicroseconds(400);
	if (clock.Millis() != UINT32_MAX) return false;
	clock.ForwardMicroseconds(600);
	if (clock.Millis() != 0) return false;
	clock.ForwardMicroseconds(UINT32_MAX);
	return clock.Millis() == UINT32_MAX / 1000UL;
}

bool CheckFrames()
{
	FakeMillisSource source;
	Inertia::Drivers::Light::LedStrip::FrameCompensatedClock<FakeMillisSource> clock(source);
	clock.OnFramePushed();
	if (clock.GetFrameCount() != 1 || clock.Millis() != 0 || clock.GetTotalMissedMicroseconds() != 0) return false;
	clock.SetMissedMicrosecondsPerFrame(375);
	clock.OnFramePushed();
	clock.OnFramePushed();
	if (clock.Millis() != 0) return false;
	clock.OnFramePushed();
	if (clock.Millis() != 1 || clock.GetFrameCount() != 4) return false;
	clock.SetMissedMicrosecondsPerFrame(875);
	clock.OnFramePushed();
	if (clock.Millis() != 2 || clock.GetMissedMicrosecondsPerFrame() != 875
		|| clock.GetTotalMissedMicroseconds() != 2000) return false;
	if (!clock.SetRatePpm(500000)) return false;
	source.Value = 10;
	return clock.Millis() == 17 && clock.GetFrameCount() == 5;
}

struct FakeTransport
{
	bool Succeed = true;
	uint16_t Calls = 0;
	virtual bool Push(const uint8_t*, size_t) { ++Calls; return Succeed; }
};

bool CheckFrameTransport()
{
	FakeMillisSource source;
	source.Value = UINT32_MAX - 5;
	Inertia::Drivers::Light::LedStrip::FrameCompensatedClock<FakeMillisSource> clock(source);
	clock.SetMissedMicrosecondsPerFrame(4939);
	Inertia::Drivers::Light::LedStrip::FrameNotifyingTransport<FakeTransport, decltype(clock)> transport(clock);
	if (clock.Millis() != UINT32_MAX - 5 || clock.GetFrameCount() != 0) return false;
	transport.Succeed = false;
	if (transport.Push(nullptr, 0) || clock.GetFrameCount() != 0 || clock.Millis() != UINT32_MAX - 5
		|| clock.GetTotalMissedMicroseconds() != 0) return false;
	transport.Succeed = true;
	if (!transport.Push(nullptr, 0) || clock.Millis() != UINT32_MAX - 1
		|| clock.GetTotalMissedMicroseconds() != 4939) return false;
	source.Value = 7;
	if (!transport.Push(nullptr, 0) || !transport.Push(nullptr, 0)) return false;
	if (clock.GetFrameCount() != 3 || transport.Calls != 4 || clock.Millis() != 21) return false;
	source.Value = 999;
	if (clock.Millis() != 1013) return false;
	clock.Reset();
	if (clock.Millis() != 999 || clock.GetFrameCount() != 3 || clock.GetTotalMissedMicroseconds() != 14817) return false;
	if (!transport.Push(nullptr, 0) || clock.Millis() != 1003 || clock.GetFrameCount() != 4
		|| clock.GetTotalMissedMicroseconds() != 19756) return false;
	clock.SetMissedMicrosecondsPerFrame(UINT32_MAX);
	if (!transport.Push(nullptr, 0) || clock.GetTotalMissedMicroseconds() != 19755) return false;
	return true;
}

struct CountingMillisSource
{
	uint32_t Value = 0;
	uint8_t Reads = 0;
	uint32_t Millis() { ++Reads; return Value; }
};

bool CheckDeferredInitialization()
{
	CountingMillisSource source;
	Inertia::Components::DateTime::CompensatedClock<CountingMillisSource> clock(source, 0);
	if (source.Reads != 0) return false;
	source.Value = 500;
	clock.Reset();
	if (source.Reads != 1 || clock.Millis() != 500 || !clock.SetRatePpm(500000)) return false;
	source.Value = 501;
	if (clock.Millis() != 501) return false;
	clock.ForwardMicroseconds(900);
	clock.Reset();
	if (clock.GetRatePpm() != 500000 || clock.Millis() != 501) return false;
	source.Value = 502;
	clock.ForwardMicroseconds(200);
	return clock.Millis() == 502;
}

#endif
