#ifndef _INERTIA_DRIVERS_LIGHT_LED_STRIP_REPEATING_FRAME_h_
#define _INERTIA_DRIVERS_LIGHT_LED_STRIP_REPEATING_FRAME_h_

#include <stddef.h>
#include <stdint.h>

namespace Inertia
{
	namespace Drivers
	{
		namespace Light
		{
			namespace LedStrip
			{
				template<uint16_t LedCount, uint16_t PatternLedCount, uint16_t PrefixLedCount, uint8_t Channels,
					uint16_t SuffixLedCount = 0>
				struct RepeatingFrame
				{
					static constexpr uint16_t BufferLedCount = PrefixLedCount + PatternLedCount;
					static constexpr size_t BufferByteCount = size_t(BufferLedCount) * Channels;
					static_assert(Channels > 0, "A pixel must contain at least one channel.");
					static_assert(PatternLedCount > 0, "The repeating pattern must not be empty.");
					static_assert(uint32_t(PrefixLedCount) + PatternLedCount + SuffixLedCount <= LedCount,
						"The compact frame and black suffix must fit the physical strip.");
					static_assert(uint32_t(LedCount) * Channels <= UINT16_MAX,
						"The strip exceeds the byte sender's supported length.");

					template<typename Send>
					static bool Write(const uint8_t* buffer, const size_t size, const bool repeating, Send send)
					{
						if (buffer == nullptr || size != BufferByteCount) return false;
						if (!repeating)
						{
							send(buffer, static_cast<uint16_t>(BufferByteCount));
							const uint8_t black[Channels]{};
							for (uint16_t index = BufferLedCount; index < LedCount; ++index)
								send(black, Channels);
							return true;
						}

						if (PrefixLedCount != 0)
							send(buffer, static_cast<uint16_t>(PrefixLedCount * Channels));
						const uint8_t* const pattern = buffer + size_t(PrefixLedCount) * Channels;
						uint16_t remaining = LedCount - PrefixLedCount - SuffixLedCount;
						while (remaining != 0)
						{
							const uint16_t count = remaining < PatternLedCount ? remaining : PatternLedCount;
							send(pattern, static_cast<uint16_t>(count * Channels));
							remaining -= count;
						}
						const uint8_t black[Channels]{};
						for (uint16_t index = 0; index < SuffixLedCount; ++index)
							send(black, Channels);
						return true;
					}
				};
			}
		}
	}
}

#endif
