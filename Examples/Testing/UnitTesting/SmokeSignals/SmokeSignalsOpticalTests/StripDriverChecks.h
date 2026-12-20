#ifndef _SMOKE_SIGNALS_STRIP_DRIVER_CHECKS_h_
#define _SMOKE_SIGNALS_STRIP_DRIVER_CHECKS_h_

#include <Components/SmokeSignals/Optical/MonochromeStripAdapter.h>
#include <string.h>

using Inertia::Components::SmokeSignals::Optical::MonochromeStripAdapter;

#define CHECK_DRIVER(condition) do { if (!(condition)) { FailedLine = __LINE__; return false; } } while (false)

struct TestStripTransport
{
	uint8_t Last[8]{};
	size_t Size = 0;
	unsigned Pushes = 0;
	bool Fail = false;

	bool Push(const uint8_t* bytes, const size_t size)
	{
		++Pushes;
		if (Fail || size > sizeof(Last)) return false;
		memcpy(Last, bytes, size);
		Size = size;
		return true;
	}
};

template<uint8_t Channels>
static bool TestStripFrames()
{
	TestStripTransport transport;
	MonochromeStripAdapter<TestStripTransport, 2, Channels, 5, 40> driver(transport);
	CHECK_DRIVER(!driver.WriteOpticalLevel(true));
	CHECK_DRIVER(!driver.EndOpticalOutput());
	CHECK_DRIVER(driver.BeginOpticalOutput());
	CHECK_DRIVER(!driver.BeginOpticalOutput());
	CHECK_DRIVER(driver.WriteOpticalLevel(true));
	CHECK_DRIVER(transport.Size == 2 * Channels);
	for (uint8_t led = 0; led < 2; ++led)
		for (uint8_t channel = 0; channel < Channels; ++channel)
			CHECK_DRIVER(transport.Last[led * Channels + channel] == (channel < 3 ? 40 : 0));
	CHECK_DRIVER(driver.WriteOpticalLevel(false));
	for (uint8_t led = 0; led < 2; ++led)
		for (uint8_t channel = 0; channel < Channels; ++channel)
			CHECK_DRIVER(transport.Last[led * Channels + channel] == (channel < 3 ? 5 : 0));
	CHECK_DRIVER(driver.EndOpticalOutput());
	for (size_t i = 0; i < transport.Size; ++i) CHECK_DRIVER(transport.Last[i] == 0);
	CHECK_DRIVER(transport.Pushes == 3);
	CHECK_DRIVER(driver.BeginOpticalOutput());
	transport.Fail = true;
	CHECK_DRIVER(!driver.WriteOpticalLevel(true));
	CHECK_DRIVER(!driver.EndOpticalOutput());
	transport.Fail = false;
	CHECK_DRIVER(!driver.BeginOpticalOutput());
	return true;
}

static bool TestStripOutput()
{
	TestStripTransport transport;
	MonochromeStripAdapter<TestStripTransport, 2, 4, 5, 40> driver(transport);
	MonochromeOutput<1> output(driver);
	const uint8_t payload[] = { 0xA5 };
	const char discovery[] = "101011000101";
	const char encoded[] = "10011011001001101101100110110100111";
	CHECK_DRIVER(output.Start(payload, sizeof(payload)) == StartResultEnum::Accepted);
	uint32_t now = 0;
	for (uint8_t cell = 0; cell < 12; ++cell)
	{
		output.Update(now);
		CHECK_DRIVER(transport.Last[0] == (discovery[cell] == '1' ? 40 : 5));
		now += 50000UL;
	}
	output.Update(now);
	CHECK_DRIVER(transport.Last[0] == 5);
	now += 100000UL;
	for (uint8_t cell = 0; cell < 35; ++cell)
	{
		output.Update(now);
		CHECK_DRIVER(transport.Last[0] == (encoded[cell] == '1' ? 40 : 5));
		now += 50000UL;
	}
	output.Update(now);
	CHECK_DRIVER(transport.Last[0] == 5);
	now += 100000UL;
	output.Update(now);
	CHECK_DRIVER(output.GetState() == StateEnum::Completed);
	for (size_t i = 0; i < transport.Size; ++i) CHECK_DRIVER(transport.Last[i] == 0);
	return true;
}

#undef CHECK_DRIVER
#endif
