#include <Arduino.h>
#include <stdio.h>
#include <string.h>
#define _TASK_OO_CALLBACKS
#include <TScheduler.hpp>
#include <InertiaModel.h>
#include <InertiaDrivers.h>

using namespace Inertia::Components::Clock;
#if defined(ARDUINO_ARCH_AVR) || defined(INERTIA_HAS_MAPLE_TIMER_CLOCK) || defined(INERTIA_HAS_MAPLE_RTC_CLOCK)
using namespace Inertia::Drivers::Clock;
#endif

#if defined(INERTIA_HAS_AVR_TIMER1_CLOCK)
ISR(TIMER1_COMPA_vect) { Timer1Hardware::OnCompare(); }
#endif
#if defined(INERTIA_HAS_AVR_TIMER2_CLOCK)
ISR(TIMER2_COMPA_vect) { Timer2Hardware::OnCompare(); }
#endif

TS::Scheduler Scheduler;
template<typename TimerType>
bool StartCounter(TimerType& timer) { return timer.Start(); }
#if defined(INERTIA_HAS_MAPLE_RTC_CLOCK)
bool StartCounter(MapleRtcCounter& timer) { return timer.StartResult(true) == ClockResult::Success; }
#endif

template<typename TimerType>
struct CalibrationSource
{
	TimerType Timer;
	ElapsedClock<TimerType> Clock;
	SmoothedClock<ElapsedClock<TimerType>> Calibrated;
	ClockTask<SmoothedClock<ElapsedClock<TimerType>>> Maintenance;
	CalibrationSource() : Clock(Timer), Calibrated(Clock), Maintenance(Scheduler, Calibrated) {}
	static bool Start(void* object)
	{
		CalibrationSource& self = *static_cast<CalibrationSource*>(object);
		return StartCounter(self.Timer) && self.Clock.Begin() == ClockResult::Success
			&& self.Calibrated.Begin() == ClockResult::Success && self.Calibrated.SetRatePpb(0) == ClockResult::Success
			&& self.Maintenance.Start() == ClockResult::Success;
	}
	static void Stop(void* object)
	{
		CalibrationSource& self = *static_cast<CalibrationSource*>(object);
		self.Maintenance.Stop(); self.Calibrated.Stop(); self.Clock.Stop(); self.Timer.Stop();
	}
	static ClockResult Rate(void* object, int32_t rate)
	{
		CalibrationSource& self = *static_cast<CalibrationSource*>(object);
		ClockResult result = self.Calibrated.SetRatePpb(0);
		if (result == ClockResult::Success) result = self.Calibrated.Begin();
		return result == ClockResult::Success ? self.Calibrated.SetRatePpb(rate) : result;
	}
	static ClockResult Read(void* object, ClockSnapshot& raw, ClockSnapshot& adjusted)
	{
		CalibrationSource& self = *static_cast<CalibrationSource*>(object);
		const ClockResult result = self.Maintenance.GetResult();
		return result == ClockResult::Success ? self.Calibrated.ReadPair(raw, adjusted) : result;
	}
	static uint32_t Top(void* object) { return static_cast<CalibrationSource*>(object)->Timer.GetMaxCount(); }
};
struct SourceEntry
{
	const char* Name;
	void* Object;
	bool (*Start)(void*);
	void (*Stop)(void*);
	ClockResult (*Rate)(void*, int32_t);
	ClockResult (*Read)(void*, ClockSnapshot&, ClockSnapshot&);
	uint32_t (*Top)(void*);
};
void Select(SourceEntry& source);
#if defined(INERTIA_HAS_AVR_TIMER1_CLOCK)
CalibrationSource<AvrTimer1InterruptCounter> Timer1;
#endif
#if defined(INERTIA_HAS_AVR_TIMER2_CLOCK)
CalibrationSource<AvrTimer2Counter> Timer2;
#endif
#if defined(INERTIA_HAS_MAPLE_TIMER_CLOCK)
CalibrationSource<MapleTimerCounter<1>> Maple1;
CalibrationSource<MapleTimerCounter<2>> Maple2;
CalibrationSource<MapleTimerCounter<3>> Maple3;
CalibrationSource<MapleTimerCounter<4>> Maple4;
#endif
#if defined(INERTIA_HAS_MAPLE_RTC_CLOCK)
CalibrationSource<MapleRtcCounter> MapleRtc;
#endif
SourceEntry Sources[] = {
#if defined(INERTIA_HAS_AVR_TIMER1_CLOCK)
	{"Timer1", &Timer1, decltype(Timer1)::Start, decltype(Timer1)::Stop, decltype(Timer1)::Rate, decltype(Timer1)::Read, decltype(Timer1)::Top},
#endif
#if defined(INERTIA_HAS_AVR_TIMER2_CLOCK)
	{"Timer2", &Timer2, decltype(Timer2)::Start, decltype(Timer2)::Stop, decltype(Timer2)::Rate, decltype(Timer2)::Read, decltype(Timer2)::Top},
#endif
#if defined(INERTIA_HAS_MAPLE_TIMER_CLOCK)
	{"TIM1", &Maple1, decltype(Maple1)::Start, decltype(Maple1)::Stop, decltype(Maple1)::Rate, decltype(Maple1)::Read, decltype(Maple1)::Top},
	{"TIM2", &Maple2, decltype(Maple2)::Start, decltype(Maple2)::Stop, decltype(Maple2)::Rate, decltype(Maple2)::Read, decltype(Maple2)::Top},
	{"TIM3", &Maple3, decltype(Maple3)::Start, decltype(Maple3)::Stop, decltype(Maple3)::Rate, decltype(Maple3)::Read, decltype(Maple3)::Top},
	{"TIM4", &Maple4, decltype(Maple4)::Start, decltype(Maple4)::Stop, decltype(Maple4)::Rate, decltype(Maple4)::Read, decltype(Maple4)::Top},
#endif
#if defined(INERTIA_HAS_MAPLE_RTC_CLOCK)
	{"RTC", &MapleRtc, decltype(MapleRtc)::Start, decltype(MapleRtc)::Stop, decltype(MapleRtc)::Rate, decltype(MapleRtc)::Read, decltype(MapleRtc)::Top},
#endif
	{nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr}
};
SourceEntry* Active = nullptr;
void Ready()
{
	Serial.print(F("READY ")); Serial.print(F_CPU); Serial.print(' ');
	Serial.print(Active->Top(Active->Object)); Serial.print(' '); Serial.println(Active->Name);
}
void Select(SourceEntry& source)
{
	if (Active) { Active->Stop(Active->Object); Active = nullptr; }
	if (!source.Start(source.Object))
	{
		source.Stop(source.Object);
		Serial.println(F("ERROR source initialization failed"));
		return;
	}
	Active = &source;
	Ready();
}
char Command[64];
uint8_t Length = 0;
bool Overflow = false;
bool Running = false;
uint32_t DurationMicros = 0;
uint64_t RawStart = 0;
uint64_t AdjustedStart = 0;

void ProcessCommand()
{
	if (strcmp(Command, "HELLO") == 0)
	{
		Serial.print(F("SOURCES"));
		for (SourceEntry* source = Sources; source->Name; source++) { Serial.print(' '); Serial.print(source->Name); }
		Serial.println();
		if (Active) Ready(); else Serial.println(F("ERROR no active source; select an available source"));
		return;
	}
	if (strncmp(Command, "SELECT ", 7) == 0)
	{
		if (Running) { Serial.println(F("ERROR measurement already running")); return; }
		for (SourceEntry* source = Sources; source->Name; source++)
			if (strcmp(Command + 7, source->Name) == 0) { Select(*source); return; }
		Serial.println(F("ERROR unknown source"));
		return;
	}
	unsigned long seconds;
	long rate;
	char extra;
	if (Running || sscanf(Command, "RUN %lu %ld %c", &seconds, &rate, &extra) != 2
		|| seconds < 30 || seconds > 1800 || rate <= -1000000000L || rate >= 1000000000L)
	{
		Serial.println(F("ERROR invalid command or measurement already running"));
		return;
	}
	if (!Active || Active->Rate(Active->Object, static_cast<int32_t>(rate)) != ClockResult::Success)
	{
		Serial.println(F("ERROR clock unavailable"));
		return;
	}
	DurationMicros = static_cast<uint32_t>(seconds) * 1000000UL;
	Serial.println(F("BEGIN"));
	Serial.flush();
	ClockSnapshot raw{}, adjusted{};
	if (Active->Read(Active->Object, raw, adjusted) != ClockResult::Success)
	{ Serial.println(F("ERROR snapshot failed")); return; }
	RawStart = raw.ExtendedMicros();
	AdjustedStart = adjusted.ExtendedMicros();
	Running = true;
}

void setup()
{
	Serial.begin(115200);
	if (Sources[0].Name) Select(Sources[0]);
	else Serial.println(F("ERROR no implemented clock sources on this platform"));
}

void loop()
{
	Scheduler.execute();
	ClockSnapshot rawTime{}, adjustedTime{};
	if (Active && Active->Read(Active->Object, rawTime, adjustedTime) != ClockResult::Success)
	{
		Serial.println(F("ERROR clock failed; select a source to restart"));
		Active->Stop(Active->Object); Active = nullptr; Running = false;
	}
	if (Active && Running && rawTime.ExtendedMicros() - RawStart >= DurationMicros)
	{
		const uint32_t raw = static_cast<uint32_t>(rawTime.ExtendedMicros() - RawStart);
		const uint32_t adjusted = static_cast<uint32_t>(adjustedTime.ExtendedMicros() - AdjustedStart);
		Running = false;
		Serial.println(F("END"));
		Serial.print(F("DATA "));
		Serial.print(raw);
		Serial.print(' ');
		Serial.println(adjusted);
	}
	while (Serial.available())
	{
		const char input = static_cast<char>(Serial.read());
		if (input == '\r') continue;
		if (input == '\n')
		{
			if (Overflow) Serial.println(F("ERROR command too long"));
			else { Command[Length] = '\0'; ProcessCommand(); }
			Length = 0;
			Overflow = false;
		}
		else if (Length < sizeof(Command) - 1) Command[Length++] = input;
		else Overflow = true;
	}
}
