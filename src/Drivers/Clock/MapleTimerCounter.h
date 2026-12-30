#ifndef _INERTIA_DRIVERS_CLOCK_MAPLE_TIMER_COUNTER_h_
#define _INERTIA_DRIVERS_CLOCK_MAPLE_TIMER_COUNTER_h_

#if defined(ARDUINO_ARCH_STM32F1) && defined(MCU_STM32F103CB)
#include <libmaple/timer.h>
#include <util/atomic.h>
#include "../../Components/Clock/Model.h"
#include "CounterRatio.h"

#define INERTIA_HAS_MAPLE_TIMER_CLOCK 1

namespace Inertia
{
	namespace Drivers
	{
		namespace Clock
		{
			using Inertia::Components::Clock::ClockResult;
			using Inertia::Components::Clock::ClockState;
			using Inertia::Components::Clock::CounterSample;

			template<uint8_t Index>
			class MapleTimerCounter
			{
			private:
				static_assert(Index >= 1 && Index <= 4, "Maple Mini supports timer indices 1 through 4");

				static constexpr uint32_t MicrosPerSecond = 1000000UL;
				static constexpr uint32_t MaximumDivisor = static_cast<uint32_t>(UINT16_MAX) + 1UL;
				static constexpr uint8_t Apb1PrescalerShift = 8;
				static constexpr uint8_t Apb2PrescalerShift = 11;
				static constexpr uint8_t DividedApbPrescaler = 4;

				volatile uint32_t PeriodCount = 0;
				uint32_t SavedCr1 = 0, SavedSmcr = 0, SavedPsc = 0, SavedArr = 0, SavedCount = 0;
				uint32_t Numerator = 0, Denominator = 0, Generation = 0, Frequency = 0;
				uint16_t Top = UINT16_MAX;
				ClockState State = ClockState::Stopped;

			public:
				MapleTimerCounter() = default;
				MapleTimerCounter(const MapleTimerCounter&) = delete;

				MapleTimerCounter& operator=(const MapleTimerCounter&) = delete;
				~MapleTimerCounter() { Stop(); }

				ClockResult StartResult(uint32_t divisor = 0, uint16_t top = UINT16_MAX)
				{
					if (State == ClockState::Running)
						return ClockResult::AlreadyRunning;

					const uint32_t frequency = InputFrequency();

					if (!divisor)
					{
						divisor = frequency / MicrosPerSecond;
					}

					if (!frequency || !divisor || divisor > MaximumDivisor || !top)
						return ClockResult::InvalidConfiguration;

					const uint32_t scale = Detail::GreatestCommonDivisor(frequency, MicrosPerSecond);
					const uint32_t divisorScale = Detail::GreatestCommonDivisor(divisor, frequency / scale);
					const uint32_t denominator = frequency / scale / divisorScale;
					const uint64_t numerator = static_cast<uint64_t>(divisor / divisorScale) * (MicrosPerSecond / scale);

					if (numerator > UINT32_MAX)
						return ClockResult::InvalidConfiguration;

					const uint32_t mask = __get_primask(); __iCliRetVal();
					timer_dev* const dev = Device();
					const uint32_t enabled = Index == 1 ? RCC_BASE->APB2ENR & RCC_APB2ENR_TIM1EN
						: RCC_BASE->APB1ENR & (1UL << (Index - 2));

					if (!enabled || InputFrequency() != frequency)
					{
						__set_primask(mask); return ClockResult::InvalidConfiguration;
					}

					timer_adv_reg_map* const regs = dev->regs.adv;

					if (ActiveInstance() || regs->DIER || regs->CCER || regs->SMCR || (regs->CR2 & TIMER_CR2_MMS)
						|| dev->handlers[TIMER_UPDATE_INTERRUPT] || (Index == 1 && regs->RCR))
					{
						__set_primask(mask); return ClockResult::ResourceBusy;
					}

					SavedCr1 = regs->CR1; SavedSmcr = regs->SMCR; SavedPsc = regs->PSC;
					SavedArr = regs->ARR; SavedCount = regs->CNT;
					regs->CR1 = 0; regs->SMCR = 0; regs->PSC = divisor - 1; regs->ARR = top;
					regs->EGR = TIMER_EGR_UG; regs->SR = 0; regs->CNT = 0;
					PeriodCount = 0; Top = top; Numerator = static_cast<uint32_t>(numerator); Denominator = denominator;
					Frequency = frequency; Generation++; State = ClockState::Running;
					ActiveInstance() = this;
					timer_attach_interrupt(dev, TIMER_UPDATE_INTERRUPT, OnUpdate);
					regs->CR1 = TIMER_CR1_CEN;
					__set_primask(mask);

					return ClockResult::Success;
				}

				bool Start() { return StartResult() == ClockResult::Success; }

				void Stop()
				{
					const uint32_t mask = __get_primask(); __iCliRetVal();
					if (State == ClockState::Running)
					{
						timer_dev* const dev = Device();
						timer_adv_reg_map* const regs = dev->regs.adv;
						regs->CR1 = 0; timer_detach_interrupt(dev, TIMER_UPDATE_INTERRUPT);
						regs->PSC = SavedPsc; regs->ARR = SavedArr; regs->EGR = TIMER_EGR_UG;
						regs->SR = 0; regs->CNT = SavedCount; regs->SMCR = SavedSmcr; regs->CR1 = SavedCr1;
						ActiveInstance() = nullptr;
					}
					State = ClockState::Stopped; __set_primask(mask);
				}

				ClockResult ReadCounter(CounterSample& sample) const
				{
					if (State != ClockState::Running)
						return ClockResult::NotRunning;

					const uint32_t mask = __get_primask(); __iCliRetVal();
					if (InputFrequency() != Frequency)
					{
						__set_primask(mask);
						return ClockResult::SourceChanged;
					}

					timer_adv_reg_map* const regs = Device()->regs.adv;

					uint32_t periods = PeriodCount;
					uint32_t count = regs->CNT;

					if (regs->SR & TIMER_SR_UIF)
					{
						periods++; count = regs->CNT;
					}
					__set_primask(mask);

					if (count > Top)
						return ClockResult::ReadFailed;

					sample = CounterSample{ periods, static_cast<uint16_t>(count), Generation };

					return ClockResult::Success;
				}

				bool IsRunning() const { return State == ClockState::Running; }
				ClockState GetState() const { return State; }
				uint32_t GetMaxCount() const { return Top; }
				uint32_t GetTickMicrosNumerator() const { return Numerator; }
				uint32_t GetTickMicrosDenominator() const { return Denominator; }

			private:
				static MapleTimerCounter*& ActiveInstance()
				{
					static MapleTimerCounter* instance = nullptr;
					return instance;
				}

				static void OnUpdate()
				{
					MapleTimerCounter& instance = *ActiveInstance();
					instance.PeriodCount++;
				}

				static uint32_t InputFrequency()
				{
					const uint32_t cfgr = RCC_BASE->CFGR;
					const uint32_t ppre = Index == 1 ? (cfgr & RCC_CFGR_PPRE2) >> Apb2PrescalerShift
						: (cfgr & RCC_CFGR_PPRE1) >> Apb1PrescalerShift;

					return ppre < DividedApbPrescaler ? F_CPU : F_CPU >> (ppre - DividedApbPrescaler);
				}

				static timer_dev* Device()
				{
					switch (Index)
					{
					case 1:
						return TIMER1;
					case 2:
						return TIMER2;
					case 3:
						return TIMER3;
					default:
						return TIMER4;
					}
				}
			};
		}
	}
}
#endif
#endif
