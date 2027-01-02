#ifndef _INERTIA_CLOCK_DRIVER_TEST_SOURCES_h_
#define _INERTIA_CLOCK_DRIVER_TEST_SOURCES_h_

#if defined(ARDUINO_ARCH_AVR)
#include "HardwareChecks.h"
using namespace Inertia::Drivers::Clock;

#if defined(INERTIA_HAS_AVR_TIMER1_CLOCK)
ISR(TIMER1_COMPA_vect) { Timer1Hardware::OnCompare(); }
Source<AvrTimer1InterruptCounter> Timer1;
#endif
#if defined(INERTIA_HAS_AVR_TIMER2_CLOCK)
ISR(TIMER2_COMPA_vect) { Timer2Hardware::OnCompare(); }
Source<AvrTimer2Counter> Timer2;
#endif
#endif

#if defined(INERTIA_HAS_MAPLE_TIMER_CLOCK)
#include "MapleChecks.h"
using namespace Inertia::Drivers::Clock;
Source<MapleTimerCounter<1>> Maple1;
Source<MapleTimerCounter<2>> Maple2;
Source<MapleTimerCounter<3>> Maple3;
Source<MapleTimerCounter<4>> Maple4;
bool MapleLifecycleResult = false;
#endif

#if defined(INERTIA_HAS_MAPLE_RTC_CLOCK)
#include "MapleRtcChecks.h"
bool RtcLifecycleResult = false, RtcExtensionResult = false;
struct MapleRtcSource : Source<Inertia::Drivers::Clock::MapleRtcCounter>
{
	static bool Start(void* object)
	{
		MapleRtcSource& self = *static_cast<MapleRtcSource*>(object);
		if (self.timer.StartResult(true) != ClockResult::Success) return false;
		self.started = self.clock.Begin() == ClockResult::Success;
		if (!self.started) self.timer.Stop();
		return self.started;
	}
	static bool Read(void* object, uint64_t& value)
	{
		MapleRtcSource& self = *static_cast<MapleRtcSource*>(object);
		return self.started && self.clock.ReadExtendedMicros(value) == ClockResult::Success;
	}
};
MapleRtcSource MapleRtc;
#endif

// A zero minimum skips that check for the source.
Entry Sources[] = {
#if defined(INERTIA_HAS_AVR_TIMER1_CLOCK)
	{ "Timer1", &Timer1, Source<AvrTimer1InterruptCounter>::Start, Source<AvrTimer1InterruptCounter>::Read, 0, 0, false, 499000UL, 510000UL, 3900UL, 10000UL, 1000000UL },
#endif
#if defined(INERTIA_HAS_AVR_TIMER2_CLOCK)
	{ "Timer2", &Timer2, Source<AvrTimer2Counter>::Start, Source<AvrTimer2Counter>::Read, 0, 0, false, 499000UL, 510000UL, 3900UL, 10000UL, 1000000UL },
#endif
#if defined(INERTIA_HAS_MAPLE_TIMER_CLOCK)
	{ "TIM1", &Maple1, Source<MapleTimerCounter<1>>::Start, Source<MapleTimerCounter<1>>::Read, 0, 0, false, 499000UL, 520000UL, 3900UL, 15000UL, 1000000UL },
	{ "TIM2", &Maple2, Source<MapleTimerCounter<2>>::Start, Source<MapleTimerCounter<2>>::Read, 0, 0, false, 499000UL, 520000UL, 3900UL, 15000UL, 1000000UL },
	{ "TIM3", &Maple3, Source<MapleTimerCounter<3>>::Start, Source<MapleTimerCounter<3>>::Read, 0, 0, false, 499000UL, 520000UL, 3900UL, 15000UL, 1000000UL },
	{ "TIM4", &Maple4, Source<MapleTimerCounter<4>>::Start, Source<MapleTimerCounter<4>>::Read, 0, 0, false, 499000UL, 520000UL, 3900UL, 15000UL, 1000000UL },
#endif
#if defined(INERTIA_HAS_MAPLE_RTC_CLOCK)
	{ "RTC", &MapleRtc, MapleRtcSource::Start, MapleRtcSource::Read, 0, 0, false, 300000UL, 800000UL, 1000UL, 12000UL, 1000000UL },
#endif
	{ nullptr, nullptr, nullptr, nullptr, 0, 0, false, 0, 0, 0, 0, 0 }
};

#if defined(INERTIA_HAS_MAPLE_TIMER_CLOCK) && defined(INERTIA_HAS_MAPLE_RTC_CLOCK)
#include "MapleLongChecks.h"
#endif

void RunLongChecks()
{
#if defined(INERTIA_HAS_MAPLE_TIMER_CLOCK) && defined(INERTIA_HAS_MAPLE_RTC_CLOCK)
	MapleLongChecks::Run();
#else
	Serial.println(F("SKIP long checks: platform not supported"));
	Serial.println(F("LONG DONE"));
#endif
}

void RunPlatformChecks()
{
#if defined(ARDUINO_ARCH_AVR)
	Report("fake interrupt state", "AVR", ElapsedClockChecks::CheckInterruptState());
#endif
#if defined(INERTIA_HAS_MAPLE_TIMER_CLOCK)
	MapleLifecycleResult = MapleClockChecks::CheckLifecycle();
	Report("lifecycle", "TIM2", MapleLifecycleResult);
#endif
#if defined(INERTIA_HAS_MAPLE_RTC_CLOCK)
	RtcExtensionResult = MapleRtcChecks::CheckExtension();
	RtcLifecycleResult = MapleRtcChecks::CheckLifecycle();
	Report("extension", "RTC", RtcExtensionResult);
	Report("lifecycle", "RTC", RtcLifecycleResult);
#endif
}

void ReportPlatformChecks()
{
#if defined(INERTIA_HAS_MAPLE_TIMER_CLOCK)
	Report("lifecycle", "TIM2", MapleLifecycleResult);
#endif
#if defined(INERTIA_HAS_MAPLE_RTC_CLOCK)
	Report("extension", "RTC", RtcExtensionResult);
	Report("lifecycle", "RTC", RtcLifecycleResult);
	if (!RtcLifecycleResult)
	{
		constexpr uintptr_t RtcControlHighAddress = 0x40002800UL;
		constexpr uintptr_t RtcControlLowAddress = 0x40002804UL;
		Serial.print(F("RTC start result ")); Serial.println(static_cast<uint8_t>(MapleRtcChecks::StartResult));
		Serial.print(F("RTC BDCR ")); Serial.print(RCC_BASE->BDCR, HEX);
		Serial.print(F(" CSR ")); Serial.print(RCC_BASE->CSR, HEX);
		Serial.print(F(" CRL ")); Serial.print(*reinterpret_cast<volatile uint32_t*>(RtcControlLowAddress), HEX);
		Serial.print(F(" CRH ")); Serial.println(*reinterpret_cast<volatile uint32_t*>(RtcControlHighAddress), HEX);
	}
#endif
#if !defined(INERTIA_HAS_MAPLE_TIMER_CLOCK) && !defined(INERTIA_HAS_MAPLE_RTC_CLOCK)
	Serial.println(F("SKIP platform checks"));
#endif
}

bool PlatformBlockInterrupts()
{
#if defined(ARDUINO_ARCH_AVR)
	const uint8_t sreg = SREG;
	cli();
	delayMicroseconds(4000);
	SREG = sreg;
	return true;
#elif defined(INERTIA_HAS_MAPLE_TIMER_CLOCK)
	const uint32_t mask = __get_primask();
	__iCliRetVal();
	delayMicroseconds(4000);
	__set_primask(mask);
	return true;
#else
	return false;
#endif
}

#endif
