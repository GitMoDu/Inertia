#ifndef _INERTIA_DRIVERS_LIGHT_LED_STRIP_TRANSPORT_AVR_REPEATING_BIT_BANG_TRANSPORT_h_
#define _INERTIA_DRIVERS_LIGHT_LED_STRIP_TRANSPORT_AVR_REPEATING_BIT_BANG_TRANSPORT_h_

#if defined(ARDUINO_ARCH_AVR)

#include "BitBangTransport.h"
#include "../../RepeatingFrame.h"

namespace Inertia
{
	namespace Drivers
	{
		namespace Light
		{
			namespace LedStrip
			{
				namespace Transport
				{
					namespace Avr
					{
						template<uint8_t OutputPin, uint16_t LedCount, uint16_t PatternLedCount,
							uint16_t PrefixLedCount, typename Format, typename TimingPolicy, uint16_t SuffixLedCount = 0>
						class RepeatingBitBangTransport : public Inertia::Components::Light::ILightColorDriver<Format>
						{
							using Frame = RepeatingFrame<LedCount, PatternLedCount, PrefixLedCount, Format::ChannelCount, SuffixLedCount>;
							static_assert(Format::ChannelCount == 3 || Format::ChannelCount == 4,
								"AVR bit-bang output supports RGB and RGBW only.");
							volatile uint8_t* Port = nullptr;
							uint8_t PinMask = 0;
							bool Started = false;
							bool Repeating = true;

						public:
							bool Start() override
							{
								static_assert(OutputPin != UINT8_MAX, "Pin must be a valid GPIO pin.");
								if (Started) return true;
								PinMask = digitalPinToBitMask(OutputPin);
								Port = portOutputRegister(digitalPinToPort(OutputPin));
								if (Port == nullptr || PinMask == 0) return false;
								pinMode(OutputPin, OUTPUT);
								*Port &= static_cast<uint8_t>(~PinMask);
								Started = true;
								return true;
							}

							void Stop() override
							{
								Started = false;
								if (Port != nullptr && PinMask != 0)
									*Port &= static_cast<uint8_t>(~PinMask);
							}

							bool IsReady() const override { return Started; }
							void SetRepeating(const bool repeating) { Repeating = repeating; }

							bool Push(const uint8_t* buffer, const size_t size) override
							{
								if (!Started || buffer == nullptr || size != Frame::BufferByteCount) return false;
								const uint8_t previousSreg = SREG;
								// Keep interrupts disabled across chunks: an ISR could latch a partial strip frame.
								cli();
								Frame::Write(buffer, size, Repeating, [this](const uint8_t* data, const uint16_t count)
								{
									Detail::SendArrayMask<TimingPolicy>(data, count, PinMask, Port);
								});
								SREG = previousSreg;
								delayMicroseconds(TimingPolicy::ResetMicros);
								return true;
							}
						};
					}
				}
			}
		}
	}
}

#endif
#endif
