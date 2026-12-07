#ifndef _COMPENSATED_CLOCK_TRANSPORT_CONFIG_h_
#define _COMPENSATED_CLOCK_TRANSPORT_CONFIG_h_

#include <Arduino.h>

#if !defined(ARDUINO_ARCH_AVR)
#error This calibration configuration requires an AVR board.
#endif

// Change these defaults or override them with compiler definitions.
#ifndef CLOCK_TEST_DRIVER
#define CLOCK_TEST_DRIVER 1
#endif
#ifndef CLOCK_TEST_LED_COUNT
#define CLOCK_TEST_LED_COUNT 143
#endif
#ifndef CLOCK_TEST_OUTPUT_PIN
#define CLOCK_TEST_OUTPUT_PIN 12
#endif

// 1: SK6812 RGBW bit-bang, 2: SK6812 RGB bit-bang,
// 3: WS2812B RGB bit-bang, 4: SK6812 RGBW SPI, 5: WS2812B RGB SPI.
#if CLOCK_TEST_DRIVER == 1 || CLOCK_TEST_DRIVER == 2
#include <Drivers/Light/LedStrip/Sk6812/Avr/BitBangDriver.h>
#elif CLOCK_TEST_DRIVER == 3
#include <Drivers/Light/LedStrip/Ws2812b/Avr/BitBangDriver.h>
#elif CLOCK_TEST_DRIVER == 4
#include <Drivers/Light/LedStrip/Sk6812/Avr/SpiDriver.h>
#elif CLOCK_TEST_DRIVER == 5
#include <Drivers/Light/LedStrip/Ws2812b/Avr/SpiDriver.h>
#else
#error Unsupported CLOCK_TEST_DRIVER.
#endif

static_assert(CLOCK_TEST_LED_COUNT > 0 && CLOCK_TEST_LED_COUNT <= 16383, "Invalid LED count.");
static_assert(CLOCK_TEST_OUTPUT_PIN >= 0 && CLOCK_TEST_OUTPUT_PIN < 255, "Invalid output pin.");
static constexpr uint16_t LedCount = CLOCK_TEST_LED_COUNT;
static constexpr uint8_t OutputPin = CLOCK_TEST_OUTPUT_PIN;

#if CLOCK_TEST_DRIVER == 1
using Transport = Inertia::Drivers::Light::LedStrip::Sk6812::Avr::BitBangRgbwDriver<OutputPin, LedCount>;
#define CLOCK_TEST_DRIVER_NAME "SK6812_RGBW_BITBANG"
static constexpr uint8_t ChannelCount = 4;
#elif CLOCK_TEST_DRIVER == 2
using Transport = Inertia::Drivers::Light::LedStrip::Sk6812::Avr::BitBangRgbDriver<OutputPin, LedCount>;
#define CLOCK_TEST_DRIVER_NAME "SK6812_RGB_BITBANG"
static constexpr uint8_t ChannelCount = 3;
#elif CLOCK_TEST_DRIVER == 3
using Transport = Inertia::Drivers::Light::LedStrip::Ws2812b::Avr::BitBangDriver<OutputPin, LedCount>;
#define CLOCK_TEST_DRIVER_NAME "WS2812B_RGB_BITBANG"
static constexpr uint8_t ChannelCount = 3;
#elif CLOCK_TEST_DRIVER == 4
using Transport = Inertia::Drivers::Light::LedStrip::Sk6812::Avr::SpiRgbwDriver<LedCount>;
#define CLOCK_TEST_DRIVER_NAME "SK6812_RGBW_SPI"
static constexpr uint8_t ChannelCount = 4;
#else
using Transport = Inertia::Drivers::Light::LedStrip::Ws2812b::Avr::SpiDriver<LedCount>;
#define CLOCK_TEST_DRIVER_NAME "WS2812B_RGB_SPI"
static constexpr uint8_t ChannelCount = 3;
#endif

inline bool TransportIsReady(Transport& transport)
{
#if CLOCK_TEST_DRIVER == 4 || CLOCK_TEST_DRIVER == 5
	return transport.IsReady();
#else
	(void)transport;
	return true;
#endif
}

#endif
