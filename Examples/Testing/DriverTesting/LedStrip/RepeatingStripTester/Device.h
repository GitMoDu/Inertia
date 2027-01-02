#ifndef _REPEATING_STRIP_TESTER_DEVICE_h_
#define _REPEATING_STRIP_TESTER_DEVICE_h_

#include <Arduino.h>
#include <InertiaModel.h>
#include <InertiaDrivers.h>

namespace Device
{
	namespace Strip
	{
		static constexpr uint8_t OutputPin = 4;
		static constexpr uint16_t LedCount = 288;
		static constexpr uint16_t LedSkipCount = 0;
		static constexpr uint16_t LedEndSkipCount = 0;
		static constexpr uint16_t PatternRepeatCount = 8;
		static_assert(PatternRepeatCount > 0, "The repeating pattern count must be greater than zero.");
		static_assert(uint32_t(LedSkipCount) + LedEndSkipCount < LedCount,
			"The strip must contain at least one active LED.");
		static constexpr uint16_t ActiveLedCount = LedCount - LedSkipCount - LedEndSkipCount;
		static constexpr uint16_t PatternLedCount = static_cast<uint16_t>(
			(uint32_t(ActiveLedCount) + PatternRepeatCount - 1) / PatternRepeatCount);
		static constexpr uint16_t BufferLedCount = LedSkipCount + PatternLedCount;

		using FormatType = Inertia::Drivers::Light::LedStrip::Sk6812::OutputFormat::Rgbw;
		using TimingType = Inertia::Drivers::Light::LedStrip::Sk6812::Timing::BitBang;

		using HardwareTransportType = Inertia::Drivers::Light::LedStrip::Transport::Avr::RepeatingBitBangTransport<
			OutputPin, LedCount, PatternLedCount, LedSkipCount, FormatType, TimingType, LedEndSkipCount>;
	}
}

#endif
