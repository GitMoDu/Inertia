#ifndef _INERTIA_DRIVERS_HARDWARE_INTERFACE_ONE_WIRE_BIT_BANG_DRIVER_h
#define _INERTIA_DRIVERS_HARDWARE_INTERFACE_ONE_WIRE_BIT_BANG_DRIVER_h

#if defined(ARDUINO_ARCH_AVR) || defined(ARDUINO_ARCH_STM32F1) || defined(ARDUINO_ARCH_STM32)
#include <Arduino.h>
#include "../../../Components/HardwareInterface/OneWire/Model.h"
#if defined(ARDUINO_ARCH_AVR)
#include <avr/interrupt.h>
#elif defined(ARDUINO_ARCH_STM32F1) && !defined(STM32_CORE_VERSION)
#include <util/atomic.h>
#endif

namespace Inertia
{
	namespace Drivers
	{
		namespace HardwareInterface
		{
			namespace OneWire
			{
				using Error = Components::HardwareInterface::OneWire::Error;

				namespace Detail
				{
					class InterruptGuard
					{
#if defined(ARDUINO_ARCH_AVR)
						const uint8_t State;
					public:
						InterruptGuard() : State(SREG) { cli(); }
						~InterruptGuard() { SREG = State; }
#elif defined(STM32_CORE_VERSION)
						const uint32_t State;
					public:
						InterruptGuard() : State(__get_PRIMASK()) { __disable_irq(); }
						~InterruptGuard() { __set_PRIMASK(State); }
#elif defined(ARDUINO_ARCH_STM32F1)
						const uint32_t State;
					public:
						InterruptGuard() : State(__get_primask()) { __set_primask(1); }
						~InterruptGuard() { __set_primask(State); }
#else
#error "OneWire bitbang: unsupported STM32 Arduino core."
#endif
						InterruptGuard(const InterruptGuard&) = delete;
						InterruptGuard& operator=(const InterruptGuard&) = delete;
					};
				}

				// Synchronous standard-speed slots; interrupts are restored between slots.
				template<uint8_t DataPin>
				class BitBangDriver : public Components::Lifecycle::ILifecycleDriver,
					public Components::HardwareInterface::OneWire::Diagnostics
				{
				private:
#if defined(ARDUINO_ARCH_AVR)
					volatile uint8_t* Direction = nullptr;
					volatile uint8_t* Output = nullptr;
					volatile uint8_t* Input = nullptr;
					uint8_t Mask = 0;
					void Low() { *Direction |= Mask; }
					void Release() { *Direction &= static_cast<uint8_t>(~Mask); }
#elif defined(STM32_CORE_VERSION)
					GPIO_TypeDef* Port = nullptr;
					uint32_t Mask = 0;
					void Low() { Port->BSRR = Mask << 16; }
					void Release() { Port->BSRR = Mask; }
#elif defined(ARDUINO_ARCH_STM32F1)
					gpio_dev* Port = nullptr;
					uint32_t Mask = 0;
					void Low() { Port->regs->BSRR = Mask << 16; }
					void Release() { Port->regs->BSRR = Mask; }
#endif
					bool Started = false;
					Error LastError = Error::NotStarted;
					Components::HardwareInterface::OneWire::Operation Current = Components::HardwareInterface::OneWire::Operation::Reset;
					void SetError(Error error) { LastError = error; Report(error, Current, true); }

					bool High() const
					{
#if defined(ARDUINO_ARCH_AVR)
						return (*Input & Mask) != 0;
#elif defined(STM32_CORE_VERSION)
						return (Port->IDR & Mask) != 0;
#else
						return (Port->regs->IDR & Mask) != 0;
#endif
					}

					bool Ready()
					{
						if (!Started) { SetError(Error::NotStarted); return false; }
						if (!High()) { SetError(Error::StuckLow); return false; }
						LastError = Error::None;
						return true;
					}

				public:
					Error GetError() const { return LastError; }

					bool Start() final
					{
						if (Started) return true;
#if defined(ARDUINO_ARCH_AVR)
						if (DataPin >= NUM_DIGITAL_PINS || digitalPinToPort(DataPin) == NOT_A_PIN)
						{ SetError(Error::InvalidPin); return false; }
						const uint8_t port = digitalPinToPort(DataPin);
						Mask = digitalPinToBitMask(DataPin);
						Direction = portModeRegister(port);
						Output = portOutputRegister(port);
						Input = portInputRegister(port);
						{
							Detail::InterruptGuard guard;
							Release();
							*Output &= static_cast<uint8_t>(~Mask);
						}
#elif defined(STM32_CORE_VERSION)
						if (DataPin >= NUM_DIGITAL_PINS)
						{ SetError(Error::InvalidPin); return false; }
						Port = digitalPinToPort(DataPin);
						Mask = digitalPinToBitMask(DataPin);
						if (Port == nullptr || Mask == 0) { SetError(Error::InvalidPin); return false; }
						pinMode(DataPin, INPUT);
						digitalWrite(DataPin, HIGH);
						pinMode(DataPin, OUTPUT_OPEN_DRAIN);
#else
						if (DataPin >= BOARD_NR_GPIO_PINS)
						{ SetError(Error::InvalidPin); return false; }
						Port = PIN_MAP[DataPin].gpio_device;
						Mask = 1UL << PIN_MAP[DataPin].gpio_bit;
						pinMode(DataPin, INPUT);
						digitalWrite(DataPin, HIGH);
						pinMode(DataPin, OUTPUT_OPEN_DRAIN);
#endif
						Started = true;
						delayMicroseconds(10);
						if (!Ready()) { Started = false; return false; }
						SetError(Error::None);
						return true;
					}

					void Stop() final
					{
						if (Started)
						{
							Detail::InterruptGuard guard;
							Release();
						}
						Started = false;
						LastError = Error::NotStarted;
					}

					bool Reset()
					{
						Current = Components::HardwareInterface::OneWire::Operation::Reset;
						if (!Ready()) return false;
						bool presence;
						{
							Detail::InterruptGuard guard;
							Low();
							delayMicroseconds(480);
							Release();
							delayMicroseconds(70);
							presence = !High();
						}
						delayMicroseconds(410);
						if (!High()) { SetError(Error::StuckLow); return false; }
						SetError(presence ? Error::None : Error::NoPresence);
						return presence;
					}

					bool WriteBit(const uint8_t value)
					{
						Current = Components::HardwareInterface::OneWire::Operation::WriteBit;
						if (!Ready()) return false;
						{
							Detail::InterruptGuard guard;
							Low();
							if (value)
							{
								delayMicroseconds(6);
								Release();
							}
							else
							{
								delayMicroseconds(60);
								Release();
							}
						}
						if (value) delayMicroseconds(64);
						else delayMicroseconds(10);
						SetError(High() ? Error::None : Error::StuckLow);
						return LastError == Error::None;
					}

					bool ReadBit(uint8_t& out)
					{
						Current = Components::HardwareInterface::OneWire::Operation::ReadBit;
						if (!Ready()) return false;
						uint8_t value;
						{
							Detail::InterruptGuard guard;
							Low();
							delayMicroseconds(3);
							Release();
							delayMicroseconds(9);
							value = High() ? 1 : 0;
						}
						delayMicroseconds(58);
						if (!High()) { SetError(Error::StuckLow); return false; }
						SetError(Error::None);
						out = value;
						return true;
					}

					bool Write(uint8_t value)
					{
						for (uint8_t bit = 0; bit < 8; ++bit)
						{
							if (!WriteBit(value & 1)) return false;
							value >>= 1;
						}
						return true;
					}

					bool Read(uint8_t& out)
					{
						uint8_t value = 0;
						for (uint8_t bit = 0; bit < 8; ++bit)
						{
							uint8_t sample;
							if (!ReadBit(sample)) return false;
							value |= static_cast<uint8_t>(sample << bit);
						}
						out = value;
						return true;
					}
				};
			}
		}
	}
}
#endif
#endif
