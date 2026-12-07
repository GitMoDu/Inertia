#include <Arduino.h>
#include <string.h>
#include <InertiaOpticalOutput.h>

using namespace Inertia::Components::OpticalOutput;

uint8_t FailedChecks = 0;
uint8_t TotalChecks = 0;

#define CHECK(condition) do { if (!(condition)) { \
	Serial.print(F("  FAIL line ")); Serial.println(__LINE__); return false; } } while (false)

static const uint8_t Codes[16] = {
	0x05, 0x06, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E,
	0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x19, 0x1A
};

static int8_t DecodeGroup(const uint8_t code)
{
	if (code == FourBFiveB::TerminateCode) { return 16; }
	for (uint8_t i = 0; i < 16; ++i)
	{
		if (Codes[i] == code) { return static_cast<int8_t>(i); }
	}
	return -1;
}

void RunTest(const __FlashStringHelper* name, bool (*test)())
{
	Serial.print(F("RUN: "));
	Serial.println(name);
	const bool passed = test();
	Serial.print(passed ? F("PASS: ") : F("FAIL: "));
	Serial.println(name);
	++TotalChecks;
	if (!passed) { ++FailedChecks; }
	Serial.flush();
}

bool TestFourBFiveBTable()
{
	for (uint8_t nibble = 0; nibble < 16; ++nibble)
	{
		const uint8_t code = FourBFiveB::Encode(nibble);
		CHECK(code == Codes[nibble]);
		CHECK(DecodeGroup(code) == nibble);
		CHECK(code != FourBFiveB::TerminateCode);
		CHECK(FourBFiveB::Encode(nibble ^ 0x0F) == (code ^ 0x1F));

		uint8_t ones = 0;
		for (uint8_t b = 0; b < 5; ++b) { if (code & (1U << b)) { ++ones; } }
		CHECK(ones == 2 || ones == 3);
	}
	CHECK(DecodeGroup(FourBFiveB::TerminateCode) == 16);
	CHECK(DecodeGroup(0x00) == -1 && DecodeGroup(0x1F) == -1);

	for (uint16_t v = 0; v < 256; ++v)
	{
		const uint16_t pair = (uint16_t(FourBFiveB::Encode(v >> 4)) << 5) | FourBFiveB::Encode(v & 0x0F);
		uint8_t run = 1;
		bool prev = (pair & 0x200) != 0;
		for (int8_t b = 8; b >= 0; --b)
		{
			const bool cur = (pair & (1U << b)) != 0;
			run = cur == prev ? run + 1 : 1;
			prev = cur;
			CHECK(run <= 4);
		}
	}
	return true;
}

bool TestPacketGoldenVectorAndBounds()
{
	const uint8_t payload[] = { '1', '2', '3', '4', '5', '6', '7', '8', '9' };
	Packet<9> packet;
	CHECK(packet.Build(payload, sizeof(payload)) == ErrorEnum::None);

	static const uint8_t expected[] = {
		'1', '2', '3', '4', '5', '6', '7', '8', '9', 0xDE, 0x1E
	};
	CHECK(packet.GetSize() == sizeof(expected));
	CHECK(packet.GetPayloadSize() == sizeof(payload));
	CHECK(memcmp(packet.GetData(), expected, sizeof(expected)) == 0);

	CHECK(packet.Build(nullptr, 1) == ErrorEnum::InvalidPayload);
	CHECK(packet.Build(payload, 0) == ErrorEnum::InvalidPayload);
	CHECK(packet.GetSize() == sizeof(expected));

	const uint8_t tooLarge[10]{};
	CHECK(packet.Build(tooLarge, sizeof(tooLarge)) == ErrorEnum::PayloadTooLarge);
	CHECK(packet.GetSize() == sizeof(expected));
	return true;
}

bool TestMonochromeAndParallelOneLaneEquivalence()
{
	const uint8_t payload[] = { 0x12, 0x34, 0xA5 };
	MonochromeTransmitter<4> mono;
	ParallelTransmitter<1, 4, false> parallel;
	CHECK(mono.Start(payload, sizeof(payload)) == ErrorEnum::None);
	CHECK(parallel.Start(payload, sizeof(payload)) == ErrorEnum::None);
	CHECK(mono.GetNominalDurationMicros() == parallel.GetNominalDurationMicros());

	uint32_t now = UINT32_MAX - 100000UL;
	const uint16_t totalPayloadCells = MonochromeLink::TotalGroups(sizeof(payload) + Protocol::ChecksumSize) * 5;
	for (uint16_t cell = 0; cell < DiscoveryLink::EncodedCells + 1 + totalPayloadCells; ++cell)
	{
		mono.Step(now);
		parallel.Step(now);
		CHECK(mono.IsHigh() == parallel.IsHigh(0));
		CHECK(parallel.GetColorMask(0) == (parallel.IsHigh(0) ? 7 : 0));
		now += (cell == DiscoveryLink::EncodedCells)
			? DiscoveryLink::PayloadHandoverMicros
			: DiscoveryLink::CellMicros;
	}
	mono.Step(now);
	parallel.Step(now);
	now += DiscoveryLink::TrailingPauseMicros;
	mono.Step(now);
	parallel.Step(now);
	CHECK(mono.IsComplete() && parallel.IsComplete());
	return true;
}

bool TestSingleRegionRgbDiscoveryVector()
{
	// v1 prefix `1 0 1 0 1 1 0` + 1-RGB profile 0x8 (`1 0 0 0 1`) -> RGB cycle W(7), Y(6), C(3), M(5), G(2), R(4)
	static const uint8_t expectedDiscovery[12] = { 7, 0, 6, 0, 3, 5, 0, 2, 0, 0, 0, 4 };

	const uint8_t payload[] = { 0xA5 };
	ParallelTransmitter<1, 4, true> sender;
	CHECK((ParallelLink<1, true>::Mode == 0x08));
	CHECK(sender.Start(payload, sizeof(payload)) == ErrorEnum::None);
	// Discovery 700 ms + (6 nibbles / 3 + 1 = 3 groups * 250 ms = 750 ms) + trailing 100 ms = 1550 ms
	CHECK(sender.GetNominalDurationMicros() == 1550000UL);

	uint32_t now = UINT32_MAX - 100000UL;
	for (uint8_t cell = 0; cell < DiscoveryLink::EncodedCells; ++cell)
	{
		sender.Step(now);
		CHECK(sender.GetColorMask(0) == expectedDiscovery[cell]);
		now += DiscoveryLink::CellMicros;
	}
	sender.Step(now);
	CHECK(sender.GetColorMask(0) == 0); // 2-cell (100 ms) handover
	sender.Cancel();
	CHECK(!sender.IsActive());
	return true;
}

template<uint8_t Regions, bool Rgb, uint8_t PayloadSize>
bool CheckRoundTrip()
{
	using Link = ParallelLink<Regions, Rgb>;
	static constexpr uint8_t Streams = Link::StreamCount;
	uint8_t payload[PayloadSize]{};
	for (uint8_t i = 0; i < PayloadSize; ++i) { payload[i] = static_cast<uint8_t>(0x13U * i + 0x5AU); }

	Packet<PayloadSize> expected;
	CHECK(expected.Build(payload, PayloadSize) == ErrorEnum::None);

	ParallelTransmitter<Regions, PayloadSize, Rgb> sender;
	CHECK(sender.Start(payload, PayloadSize) == ErrorEnum::None);

	uint32_t now = 1000UL;
	for (uint8_t cell = 0; cell < DiscoveryLink::EncodedCells; ++cell)
	{
		sender.Step(now);
		now += DiscoveryLink::CellMicros;
	}
	sender.Step(now);
	now += DiscoveryLink::PayloadHandoverMicros;

	const uint16_t groupCount = static_cast<uint16_t>(Link::TotalGroups(expected.GetSize()));
	uint8_t recovered[Packet<PayloadSize>::Capacity]{};
	uint32_t decodedNibbles = 0;
	bool sawTerminate = false;
	uint8_t groups[Streams]{};

	for (uint16_t g = 0; g < groupCount; ++g)
	{
		memset(groups, 0, sizeof(groups));
		for (uint8_t cell = 0; cell < 5; ++cell)
		{
			sender.Step(now);
			for (uint8_t r = 0; r < Regions; ++r)
			{
				const uint8_t mask = sender.GetColorMask(r);
				if (Rgb)
				{
					groups[r * 3 + 0] = static_cast<uint8_t>((groups[r * 3 + 0] << 1) | ((mask & 4) ? 1U : 0U));
					groups[r * 3 + 1] = static_cast<uint8_t>((groups[r * 3 + 1] << 1) | ((mask & 2) ? 1U : 0U));
					groups[r * 3 + 2] = static_cast<uint8_t>((groups[r * 3 + 2] << 1) | ((mask & 1) ? 1U : 0U));
				}
				else
				{
					groups[r] = static_cast<uint8_t>((groups[r] << 1) | (sender.IsHigh(r) ? 1U : 0U));
				}
			}
			now += DiscoveryLink::CellMicros;
		}
		for (uint8_t s = 0; s < Streams; ++s)
		{
			const int8_t sym = DecodeGroup(groups[s]);
			CHECK(sym >= 0);
			if (sym == 16)
			{
				sawTerminate = true;
			}
			else
			{
				CHECK(!sawTerminate); // T must only appear as a contiguous suffix
				const uint32_t byteIdx = decodedNibbles >> 1;
				CHECK(byteIdx < sizeof(recovered));
				if ((decodedNibbles & 1U) == 0) { recovered[byteIdx] = static_cast<uint8_t>(sym << 4); }
				else { recovered[byteIdx] |= static_cast<uint8_t>(sym); }
				++decodedNibbles;
			}
		}
	}

	CHECK(sawTerminate);
	CHECK(decodedNibbles == expected.GetNibbleCount());
	CHECK(memcmp(recovered, expected.GetData(), expected.GetSize()) == 0);

	sender.Step(now);
	now += DiscoveryLink::TrailingPauseMicros;
	sender.Step(now);
	CHECK(sender.IsComplete());
	return true;
}

void setup()
{
	Serial.begin(115200);
	Serial.println(F("Inertia standalone OpticalOutput v1 unit tests"));
	RunTest(F("Balanced 4B/5B table"), TestFourBFiveBTable);
	RunTest(F("Packet golden vector & bounds"), TestPacketGoldenVectorAndBounds);
	RunTest(F("Mono/Parallel 1-lane equivalence"), TestMonochromeAndParallelOneLaneEquivalence);
	RunTest(F("RGB 1-region discovery vector"), TestSingleRegionRgbDiscoveryVector);
	RunTest(F("Mono 4-region partial round-trip"), CheckRoundTrip<4, false, 5>);
	RunTest(F("Mono 4-region exact-multiple round-trip"), CheckRoundTrip<4, false, 6>);
	RunTest(F("RGB 2-region round-trip"), CheckRoundTrip<2, true, 5>);
#if !defined(ARDUINO_AVR_UNO)
	RunTest(F("Mono 16-region round-trip"), CheckRoundTrip<16, false, 9>);
	RunTest(F("RGB 8-region round-trip"), CheckRoundTrip<8, true, 10>);
	RunTest(F("RGB 64-region round-trip"), CheckRoundTrip<64, true, 12>);
#endif
	Serial.print(F("RESULT: "));
	Serial.print(FailedChecks == 0 ? F("PASS") : F("FAIL"));
	Serial.print(F(" ("));
	Serial.print(FailedChecks);
	Serial.print(F(" failed of "));
	Serial.print(TotalChecks);
	Serial.println(F(")"));
}

void loop()
{}
