#ifndef _SMOKE_SIGNALS_PROTOCOL_CHECKS_h_
#define _SMOKE_SIGNALS_PROTOCOL_CHECKS_h_

#include <string.h>

#define CHECK_PROTOCOL(condition) do { if (!(condition)) { FailedLine = __LINE__; return false; } } while (false)

static bool TestProtocolPrimitives()
{
	using namespace Inertia::Components::SmokeSignals::Optical::ProtocolDetail;
	const uint8_t expected[] = { 0x05, 0x06, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E,
		0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x19, 0x1A };
	for (uint16_t value = 0; value < 256; ++value)
		CHECK_PROTOCOL(FourBFiveB::Encode(static_cast<uint8_t>(value)) == expected[value & 15]);
	CHECK_PROTOCOL(FourBFiveB::TerminateCode == 0x07);

	Packet<16> packet;
	const uint8_t vector[] = { '1','2','3','4','5','6','7','8','9' };
	CHECK_PROTOCOL(packet.Build(vector, sizeof(vector)) == ErrorEnum::None);
	CHECK_PROTOCOL(packet.GetSize() == 11 && packet.GetData()[9] == 0xDF && packet.GetData()[10] == 0x27);
	uint8_t payload[16];
	for (uint16_t seed = 0; seed < 256; ++seed)
	{
		for (uint8_t i = 0; i < sizeof(payload); ++i) payload[i] = static_cast<uint8_t>(seed + i * 31U);
		const uint8_t size = static_cast<uint8_t>(seed % sizeof(payload) + 1);
		uint16_t sum1 = 1;
		uint16_t sum2 = 0;
		for (uint8_t i = 0; i < size; ++i)
		{
			sum1 = (sum1 + payload[i]) % 255U;
			sum2 = (sum2 + sum1) % 255U;
		}
		CHECK_PROTOCOL(packet.Build(payload, size) == ErrorEnum::None);
		CHECK_PROTOCOL(packet.GetSize() == size + 2);
		CHECK_PROTOCOL(memcmp(packet.GetData(), payload, size) == 0);
		CHECK_PROTOCOL(packet.GetData()[size] == sum1 && packet.GetData()[size + 1] == sum2);
	}
	CHECK_PROTOCOL(packet.Build(nullptr, 1) == ErrorEnum::InvalidPayload);
	CHECK_PROTOCOL(packet.Build(payload, 0) == ErrorEnum::InvalidPayload);
	CHECK_PROTOCOL(packet.Build(payload, 17) == ErrorEnum::PayloadTooLarge);
	return true;
}

#undef CHECK_PROTOCOL
#endif
