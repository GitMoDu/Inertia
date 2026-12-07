#include <Arduino.h>
#include <InertiaModel.h>

using Inertia::Components::Core::Checksum::Fletcher16;
using Inertia::Components::Core::Checksum::Fletcher32;

uint8_t FailedChecks = 0;
uint8_t TotalChecks = 0;

#define CHECK(condition) do { if (!(condition)) { \
	Serial.print(F("  FAIL line ")); Serial.println(__LINE__); return false; } } while (false)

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

bool TestFletcher16Vectors()
{
	// Empty input -> 0x0000
	CHECK(Fletcher16::Compute(nullptr, 0) == 0x0000U);

	// Standard "123456789" check value = 0x1EDE
	const uint8_t digits[] = { '1', '2', '3', '4', '5', '6', '7', '8', '9' };
	CHECK(Fletcher16::Compute(digits, sizeof(digits)) == 0x1EDEU);

	// Single-byte optical discovery modes 0x60..0x66 (mono) and 0x68..0x6E (RGB):
	// Fletcher16({m}) == (m << 8) | m for any m in 0..254.
	for (uint8_t mode = 0x60; mode <= 0x6E; ++mode)
	{
		if (mode == 0x67) { continue; }
		const uint16_t expected = static_cast<uint16_t>((static_cast<uint16_t>(mode) << 8) | mode);
		CHECK(Fletcher16::Compute(&mode, 1) == expected);
	}

	// Modulo-255 wrap: 0xFF reduces to 0, seed 0xFF normalizes to 0.
	const uint8_t ff = 0xFF;
	CHECK(Fletcher16::Compute(&ff, 1) == 0x0000U);
	CHECK(Fletcher16::Compute(nullptr, 0, 255, 255) == 0x0000U);

	// Streaming Update() matches incremental Fletcher16::Add() across 1024 bytes.
	Fletcher16 hasher;
	uint16_t rolling = 0;
	for (uint16_t i = 0; i < 1024; ++i)
	{
		const uint8_t v = static_cast<uint8_t>((i * 37U + 11U) & 0xFFU);
		hasher.Add(v);
		rolling = Fletcher16::Update(rolling, v);
		CHECK(hasher.Get() == rolling);
	}
	return true;
}

bool TestFletcher32Vectors()
{
	// Empty input -> 0x00000000
	CHECK(Fletcher32::ComputeBytes(nullptr, 0) == 0x00000000UL);

	// Seeded 0xFFFF normalizes to 0
	CHECK(Fletcher32::ComputeBytes(nullptr, 0, 0xFFFFU, 0xFFFFU) == 0x00000000UL);

	// Odd-length byte input pads the final high byte with 0
	const uint8_t oddBytes[] = { 0x12, 0x34, 0x56 };
	const uint16_t words[] = { 0x3412U, 0x0056U };
	Fletcher32 wordHasher;
	wordHasher.Add(words, 2);
	CHECK(Fletcher32::ComputeBytes(oddBytes, sizeof(oddBytes)) == wordHasher.Get());

	// AddUint32 matches two little-endian 16-bit words
	Fletcher32 u32Hasher;
	u32Hasher.BeginSeed(0x00070003UL);
	u32Hasher.AddUint32(0x12345678UL);

	Fletcher32 splitHasher;
	splitHasher.Begin(0x0003U, 0x0007U);
	splitHasher.Add(0x5678U);
	splitHasher.Add(0x1234U);
	CHECK(u32Hasher.Get() == splitHasher.Get());

	// Deterministic 40-byte little-endian word block vector (Fletcher32 = 0xB59ACAEC)
	const uint8_t block40[40] = {
		1, 0, 0x24, 0, 0xEA, 7, 12, 1,
		8, 7, 6, 5, 4, 3, 2, 1,
		0x18, 0x17, 0x16, 0x15, 0x14, 0x13, 0x12, 0x11,
		0x28, 0x27, 0x26, 0x25, 0x24, 0x23, 0x22, 0x21,
		0x38, 0x37, 0x36, 0x35, 0x34, 0x33, 0x32, 0x31
	};
	CHECK(Fletcher32::ComputeBytes(block40, sizeof(block40)) == 0xB59ACAECUL);

	return true;
}

void setup()
{
	Serial.begin(115200);
	Serial.println(F("Inertia Fletcher-16 / Fletcher-32 unit tests"));
	RunTest(F("Fletcher16 vectors & wrap"), TestFletcher16Vectors);
	RunTest(F("Fletcher32 vectors & padding"), TestFletcher32Vectors);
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
