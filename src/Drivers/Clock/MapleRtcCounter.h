#ifndef _INERTIA_DRIVERS_CLOCK_MAPLE_RTC_COUNTER_h_
#define _INERTIA_DRIVERS_CLOCK_MAPLE_RTC_COUNTER_h_

#if defined(ARDUINO_ARCH_STM32F1) && defined(MCU_STM32F103CB)
#include <Arduino.h>
#include <libmaple/rcc.h>
#include <libmaple/pwr.h>
#include <libmaple/bitband.h>
#include <util/atomic.h>
#include "../../Components/Clock/Model.h"
#include "CounterRatio.h"

#define INERTIA_HAS_MAPLE_RTC_CLOCK 1

namespace Inertia
{
	namespace Drivers
	{
		namespace Clock
		{
			class MapleRtcCounterExtension
			{
			private:
				static constexpr uint8_t CounterBits = 16;
				uint32_t Last = 0;
				uint32_t Wraps = 0;

			public:
				void Begin(uint32_t raw)
				{
					Last = raw;
					Wraps = 0;
				}

				void Sample(uint32_t raw, uint32_t generation, Inertia::Components::Clock::CounterSample& sample)
				{
					if (raw < Last)
					{
						Wraps++;
					}

					Last = raw;
					sample = Inertia::Components::Clock::CounterSample{
						(Wraps << CounterBits) | (raw >> CounterBits), static_cast<uint16_t>(raw), generation };
				}
			};

			class MapleRtcCounter
			{
			private:
				struct Registers
				{
					volatile uint32_t CRH, CRL, PRLH, PRLL, DIVH, DIVL, CNTH, CNTL, ALRH, ALRL;
				};

				using ClockResult = Inertia::Components::Clock::ClockResult;
				using ClockState = Inertia::Components::Clock::ClockState;
				using CounterSample = Inertia::Components::Clock::CounterSample;

				static constexpr uintptr_t RtcBaseAddress = 0x40002800UL;
				static constexpr uint32_t Ready = 1UL << 5;
				static constexpr uint32_t Config = 1UL << 4;
				static constexpr uint32_t Synchronized = 1UL << 3;
				static constexpr uint32_t Prescaler = 39;
				static constexpr uint32_t NominalLsiFrequency = 40000UL;
				static constexpr uint32_t MinimumLsiFrequency = 30000UL;
				static constexpr uint32_t MaximumLsiFrequency = 60000UL;
				static constexpr uint32_t MicrosPerSecond = 1000000UL;
				static constexpr uint32_t TimeoutMicros = 250000UL;
				static constexpr uint8_t ReadAttempts = 8;
				static constexpr uint8_t RegisterBits = 16;

				MapleRtcCounterExtension Extension;
				uint32_t Generation = 0;
				uint32_t Numerator = (Prescaler + 1UL) * MicrosPerSecond / NominalLsiFrequency;
				uint32_t Denominator = 1;
				bool PreviouslyAttached = false;
				ClockState State = ClockState::Stopped;

			public:
				MapleRtcCounter() = default;
				MapleRtcCounter(const MapleRtcCounter&) = delete;

				MapleRtcCounter& operator=(const MapleRtcCounter&) = delete;
				~MapleRtcCounter() { Stop(); }

				ClockResult StartResult(bool attachExisting = false, uint32_t lsiFrequency = NominalLsiFrequency)
				{
					if (State == ClockState::Running)
						return ClockResult::AlreadyRunning;

					if (__get_primask() || lsiFrequency < MinimumLsiFrequency || lsiFrequency > MaximumLsiFrequency)
						return ClockResult::InvalidConfiguration;

					const uint32_t mask = __get_primask(); __iCliRetVal();

					if (Owned())
					{
						__set_primask(mask);
						return ClockResult::ResourceBusy;
					}
					Owned() = true; __set_primask(mask);

					const uint32_t selection = RCC_BASE->BDCR & (RCC_BDCR_RTCSEL | RCC_BDCR_RTCEN);
					ClockResult result = ClockResult::Success;

					if (selection == 0)
					{
						const uint32_t powerClock = RCC_BASE->APB1ENR & RCC_APB1ENR_PWREN;
						const uint32_t backupClock = RCC_BASE->APB1ENR & RCC_APB1ENR_BKPEN;
						bb_peri_set_bit(&RCC_BASE->APB1ENR, RCC_APB1ENR_PWREN_BIT, 1);
						bb_peri_set_bit(&RCC_BASE->APB1ENR, RCC_APB1ENR_BKPEN_BIT, 1);
						const uint32_t writable = PWR_BASE->CR & PWR_CR_DBP;
						bb_peri_set_bit(&PWR_BASE->CR, PWR_CR_DBP_BIT, 1);
						bb_peri_set_bit(&RCC_BASE->CSR, RCC_CSR_LSION_BIT, 1);

						if (!Wait(RCC_BASE->CSR, RCC_CSR_LSIRDY))
						{
							result = ClockResult::ReadFailed;
						}
						else
						{
							RCC_BASE->BDCR |= RCC_BDCR_RTCSEL_LSI | RCC_BDCR_RTCEN;
							if (!Wait(Rtc().CRL, Synchronized | Ready))
							{
								result = ClockResult::ReadFailed;
							}
							else
							{
								Rtc().CRL |= Config;
								Rtc().PRLH = 0; Rtc().PRLL = Prescaler;
								Rtc().CRL &= ~Config;
								if (!Wait(Rtc().CRL, Ready))
								{
									result = ClockResult::ReadFailed;
								}
							}
						}
						if (!writable)
						{
							bb_peri_set_bit(&PWR_BASE->CR, PWR_CR_DBP_BIT, 0);
						}
						if (!backupClock)
						{
							bb_peri_set_bit(&RCC_BASE->APB1ENR, RCC_APB1ENR_BKPEN_BIT, 0);
						}
						if (!powerClock)
						{
							bb_peri_set_bit(&RCC_BASE->APB1ENR, RCC_APB1ENR_PWREN_BIT, 0);
						}
					}
					else if ((!attachExisting && !PreviouslyAttached) || selection != (RCC_BDCR_RTCSEL_LSI | RCC_BDCR_RTCEN))
					{
						result = ClockResult::ResourceBusy;
					}
					else
					{
						bb_peri_set_bit(&RCC_BASE->CSR, RCC_CSR_LSION_BIT, 1);
						if (!Wait(RCC_BASE->CSR, RCC_CSR_LSIRDY))
						{
							result = ClockResult::ReadFailed;
						}
					}
					if (result == ClockResult::Success && (!Wait(Rtc().CRL, Synchronized | Ready)
						|| !(RCC_BASE->CSR & RCC_CSR_LSIRDY)))
					{
						result = ClockResult::ReadFailed;
					}

					if (result == ClockResult::Success && Rtc().CRH)
					{
						result = ClockResult::ResourceBusy;
					}

					uint32_t raw = 0;
					if (result == ClockResult::Success && !ReadRaw(raw))
					{
						result = ClockResult::ReadFailed;
					}

					if (result != ClockResult::Success)
					{
						const uint32_t saved = __get_primask(); __iCliRetVal(); Owned() = false; __set_primask(saved);
						return result;
					}

					const uint32_t tickNumerator = (Prescaler + 1UL) * MicrosPerSecond;
					const uint32_t scale = Detail::GreatestCommonDivisor(tickNumerator, lsiFrequency);
					Extension.Begin(raw);
					Numerator = tickNumerator / scale;
					Denominator = lsiFrequency / scale;
					PreviouslyAttached = true;
					Generation++;
					State = ClockState::Running;

					return ClockResult::Success;
				}

				bool Start() { return StartResult() == ClockResult::Success; }

				void Stop()
				{
					const uint32_t mask = __get_primask(); __iCliRetVal();
					if (State == ClockState::Running) Owned() = false;
					State = ClockState::Stopped; __set_primask(mask);
				}

				ClockResult ReadCounter(CounterSample& sample)
				{
					if (State != ClockState::Running)
						return ClockResult::NotRunning;

					if ((RCC_BASE->BDCR & (RCC_BDCR_RTCSEL | RCC_BDCR_RTCEN)) != (RCC_BDCR_RTCSEL_LSI | RCC_BDCR_RTCEN)
						|| !(RCC_BASE->CSR & RCC_CSR_LSIRDY) || !(Rtc().CRL & Synchronized)
						|| (Rtc().CRL & Config) || Rtc().CRH)
						return ClockResult::SourceChanged;

					uint32_t raw = 0;
					if (!ReadRaw(raw))
						return ClockResult::ReadFailed;

					Extension.Sample(raw, Generation, sample);

					return ClockResult::Success;
				}

				bool IsRunning() const { return State == ClockState::Running; }
				ClockState GetState() const { return State; }
				uint32_t GetMaxCount() const { return UINT16_MAX; }
				uint32_t GetTickMicrosNumerator() const { return Numerator; }
				uint32_t GetTickMicrosDenominator() const { return Denominator; }

			private:
				static Registers& Rtc()
				{
					return *reinterpret_cast<Registers*>(RtcBaseAddress);
				}

				static bool& Owned()
				{
					static bool owned = false;
					return owned;
				}

				static bool Wait(volatile uint32_t& reg, uint32_t bits)
				{
					const uint32_t start = micros();
					while ((reg & bits) != bits)
						if (static_cast<uint32_t>(micros() - start) >= TimeoutMicros) return false;
					return true;
				}

				static bool ReadRaw(uint32_t& value)
				{
					for (uint8_t i = 0; i < ReadAttempts; i++)
					{
						const uint32_t high = Rtc().CNTH & UINT16_MAX;
						const uint32_t low = Rtc().CNTL & UINT16_MAX;
						if (high == (Rtc().CNTH & UINT16_MAX)) { value = (high << RegisterBits) | low; return true; }
					}
					return false;
				}
			};
		}
	}
}
#endif
#endif
