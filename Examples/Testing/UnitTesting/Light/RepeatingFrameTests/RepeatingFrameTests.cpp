#include <Drivers/Light/LedStrip/RepeatingFrame.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

using Inertia::Drivers::Light::LedStrip::RepeatingFrame;

struct Capture
{
	uint8_t Bytes[572]{};
	size_t Size = 0;
	uint16_t Chunks = 0;

	void Append(const uint8_t* data, const uint16_t count)
	{
		assert(count != 0);
		assert(Size + count <= sizeof(Bytes));
		memcpy(Bytes + Size, data, count);
		Size += count;
		++Chunks;
	}
};

template<uint16_t Leds, uint16_t Pattern, uint16_t Prefix, uint8_t Channels, uint16_t Suffix = 0>
void CheckLayout(const bool repeating)
{
	using Frame = RepeatingFrame<Leds, Pattern, Prefix, Channels, Suffix>;
	uint8_t buffer[Frame::BufferByteCount];
	for (size_t index = 0; index < sizeof(buffer); ++index)
		buffer[index] = static_cast<uint8_t>(index + 1);
	Capture capture;
	const auto send = [&capture](const uint8_t* data, const uint16_t count) { capture.Append(data, count); };
	assert(Frame::Write(buffer, sizeof(buffer), repeating, send));
	assert(capture.Size == size_t(Leds) * Channels);
	for (uint16_t led = 0; led < Leds; ++led)
	{
		for (uint8_t channel = 0; channel < Channels; ++channel)
		{
			const uint16_t source = led < Prefix ? led : Prefix + (led - Prefix) % Pattern;
			const uint8_t expected = repeating
				? led < Leds - Suffix ? buffer[size_t(source) * Channels + channel] : 0
				: led < Frame::BufferLedCount ? buffer[size_t(led) * Channels + channel] : 0;
			assert(capture.Bytes[size_t(led) * Channels + channel] == expected);
		}
	}
	const uint16_t expectedChunks = repeating
		? (Prefix != 0 ? 1 : 0) + (Leds - Prefix - Suffix + Pattern - 1) / Pattern + Suffix
		: 1 + Leds - Frame::BufferLedCount;
	assert(capture.Chunks == expectedChunks);

	const size_t previousSize = capture.Size;
	assert(!Frame::Write(nullptr, sizeof(buffer), repeating, send));
	assert(!Frame::Write(buffer, sizeof(buffer) - 1, repeating, send));
	assert(!Frame::Write(buffer, sizeof(buffer) + 1, repeating, send));
	assert(capture.Size == previousSize);
	assert(capture.Chunks == expectedChunks);
}

void CheckHandover()
{
	using Frame = RepeatingFrame<143, 28, 3, 4>;
	static_assert(Frame::BufferLedCount == 31, "Layout draws three prefix pixels and one 28-pixel tile.");
	static_assert((143 - 3) / 28 == 5 && (143 - 3) % 28 == 0,
		"Layout emits exactly five complete tiles.");
	uint8_t buffer[Frame::BufferByteCount]{};
	for (uint8_t index = 0; index < 44; ++index) buffer[index] = index + 1;
	for (uint8_t frame = 0; frame < 3; ++frame)
	{
		Capture capture;
		assert(Frame::Write(buffer, sizeof(buffer), frame == 2,
			[&capture](const uint8_t* data, const uint16_t count) { capture.Append(data, count); }));
		assert(capture.Size == 572);
		if (frame == 0)
		{
			assert(memcmp(capture.Bytes, buffer, sizeof(buffer)) == 0);
			for (size_t index = sizeof(buffer); index < capture.Size; ++index) assert(capture.Bytes[index] == 0);
			memset(buffer, 0, sizeof(buffer));
		}
		else if (frame == 1)
		{
			for (size_t index = 0; index < capture.Size; ++index) assert(capture.Bytes[index] == 0);
			memset(buffer + 12, 23, sizeof(buffer) - 12);
		}
		else
		{
			for (size_t index = 0; index < capture.Size; ++index)
				assert(capture.Bytes[index] == (index < 12 ? 0 : 23));
		}
	}
}

int main()
{
	CheckLayout<143, 28, 3, 4>(true);
	CheckLayout<143, 28, 3, 4>(false);
	CheckLayout<143, 28, 2, 4, 1>(true);
	CheckLayout<143, 28, 2, 4, 1>(false);
	CheckLayout<71, 14, 1, 4>(true);
	CheckLayout<7, 3, 0, 3, 1>(true);
	CheckLayout<7, 3, 0, 3, 1>(false);
	CheckLayout<8, 2, 1, 3, 2>(true);
	CheckLayout<143, 30, 1, 4>(true);
	CheckLayout<143, 30, 1, 4>(false);
	CheckLayout<71, 30, 1, 4>(true);
	CheckLayout<61, 30, 1, 4>(true);
	CheckLayout<31, 30, 1, 4>(true);
	CheckLayout<31, 30, 1, 4>(false);
	CheckLayout<7, 3, 0, 3>(true);
	CheckLayout<7, 3, 0, 3>(false);
	CheckLayout<7, 1, 2, 3>(true);
	CheckHandover();
	puts("RepeatingFrame tests passed.");
}
