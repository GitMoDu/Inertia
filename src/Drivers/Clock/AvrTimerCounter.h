#ifndef _INERTIA_DRIVERS_CLOCK_AVR_TIMER_COUNTER_h_
#define _INERTIA_DRIVERS_CLOCK_AVR_TIMER_COUNTER_h_
#if defined(ARDUINO_ARCH_AVR)
#include <avr/io.h>
#include <avr/interrupt.h>
#include "../../Components/Clock/Model.h"

namespace Inertia { namespace Drivers { namespace Clock {
	using Inertia::Components::Clock::ClockResult;
	using Inertia::Components::Clock::ClockState;
	using Inertia::Components::Clock::CounterSample;

	enum class Timer1Prescaler : uint16_t { Divide1 = 1, Divide8 = 8, Divide64 = 64 };
	enum class Timer2Prescaler : uint16_t
	{
		Divide1 = 1, Divide8 = 8, Divide32 = 32, Divide64 = 64,
		Divide128 = 128, Divide256 = 256, Divide1024 = 1024
	};

	template<typename Hardware, typename Prescaler, uint16_t NominalPeriod>
	class AvrTimerCounter;

	template<typename TimerTag>
	class TimerInterruptState
	{
		template<typename Hardware, typename Prescaler, uint16_t NominalPeriod>
		friend class AvrTimerCounter;

	private:
		static volatile uint32_t& Periods()
		{
			static volatile uint32_t periods = 0;
			return periods;
		}
		static bool& Owned()
		{
			static bool owned = false;
			return owned;
		}

	public:
		static void OnCompare() { ++Periods(); }
	};

	template<typename Hardware, typename Prescaler, uint16_t NominalPeriod>
	class AvrTimerCounter
	{
	private:
		uint8_t SavedA = 0, SavedB = 0, SavedMask = 0, SavedPower = 0;
		uint16_t SavedTop = 0, SavedCount = 0, SavedCapture = 0;
		uint16_t Top = NominalPeriod - 1;
		uint32_t Numerator = 0, Denominator = 0, Generation = 0;
		ClockState State = ClockState::Stopped;
		static uint64_t Gcd(uint64_t a, uint64_t b)
		{
			while (b) { const uint64_t next = a % b; a = b; b = next; }
			return a;
		}

	public:
		AvrTimerCounter() = default;
		AvrTimerCounter(const AvrTimerCounter&) = delete;
		AvrTimerCounter& operator=(const AvrTimerCounter&) = delete;
		~AvrTimerCounter() { Stop(); }

		ClockResult StartResult(const Prescaler prescaler, const uint16_t top = NominalPeriod - 1,
			const bool coarseTune = false)
		{
			if (State == ClockState::Running) return ClockResult::AlreadyRunning;
			const uint16_t divisor = static_cast<uint16_t>(prescaler);
			const uint8_t bits = Hardware::PrescalerBits(divisor);
			if (!bits || top == 0 || top > Hardware::Maximum()) return ClockResult::InvalidConfiguration;
			uint64_t numerator = static_cast<uint64_t>(divisor) * 1000000UL;
			uint64_t denominator = F_CPU;
			if (coarseTune) { numerator *= NominalPeriod; denominator *= static_cast<uint32_t>(top) + 1U; }
			const uint64_t gcd = Gcd(numerator, denominator);
			numerator /= gcd; denominator /= gcd;
			if (numerator > UINT32_MAX || denominator > UINT32_MAX) return ClockResult::InvalidConfiguration;
			const uint8_t sreg = SREG;
			cli();
			if (Hardware::Owned() || !Hardware::Available()) { SREG = sreg; return ClockResult::ResourceBusy; }
			Hardware::Owned() = true;
			SavedPower = Hardware::Power(); Hardware::Power(0);
			SavedA = Hardware::A(); SavedB = Hardware::B(); SavedMask = Hardware::Mask();
			Hardware::B() = 0; Hardware::Mask() = 0;
			SavedTop = Hardware::Top(); SavedCount = Hardware::Count(); SavedCapture = Hardware::Capture();
			Hardware::A() = Hardware::CtcA();
			Hardware::Count(0); Hardware::Top(top); Hardware::ClearFlags();
			Hardware::Periods() = 0;
			Top = top; Numerator = static_cast<uint32_t>(numerator); Denominator = static_cast<uint32_t>(denominator);
			++Generation; State = ClockState::Running;
			Hardware::Mask() = Hardware::CompareMask();
			Hardware::B() = Hardware::CtcB() | bits;
			SREG = sreg;
			return ClockResult::Success;
		}
		bool Start() { return StartResult(Hardware::DefaultPrescaler()) == ClockResult::Success; }
		void Stop()
		{
			const uint8_t sreg = SREG; cli();
			if (State == ClockState::Running)
			{
				Hardware::B() = 0; Hardware::Mask() = 0; Hardware::ClearFlags();
				Hardware::A() = SavedA; Hardware::Top(SavedTop); Hardware::Count(SavedCount); Hardware::Capture(SavedCapture);
				Hardware::B() = SavedB; Hardware::Mask() = SavedMask; Hardware::Power(SavedPower);
				Hardware::Owned() = false;
			}
			State = ClockState::Stopped; SREG = sreg;
		}
		ClockResult ReadCounter(CounterSample& sample) const
		{
			if (State != ClockState::Running) return ClockResult::NotRunning;
			const uint8_t sreg = SREG; cli();
			uint32_t periods = Hardware::Periods();
			uint16_t count = Hardware::Count();
			// A match between the first count read and the flag read requires a fresh count.
			if (Hardware::Pending()) { ++periods; count = Hardware::Count(); }
			SREG = sreg;
			if (count > Top) return ClockResult::ReadFailed;
			sample = CounterSample{ periods, count, Generation };
			return ClockResult::Success;
		}
		bool IsRunning() const { return State == ClockState::Running; }
		ClockState GetState() const { return State; }
		uint32_t GetMaxCount() const { return Top; }
		uint32_t GetTickMicrosNumerator() const { return Numerator; }
		uint32_t GetTickMicrosDenominator() const { return Denominator; }
	};
} } }
#endif
#endif
