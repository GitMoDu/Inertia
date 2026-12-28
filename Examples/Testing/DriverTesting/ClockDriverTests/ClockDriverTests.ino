#include <Arduino.h>
#include <InertiaModel.h>
#include <Drivers/Clock/AvrTimer1InterruptCounter.h>
#include <Drivers/Clock/AvrTimer2Counter.h>
#if defined(ARDUINO_ARCH_AVR)
#include "HardwareChecks.h"
#endif

using namespace Inertia::Components::Clock;
#if defined(ARDUINO_ARCH_AVR)
using namespace Inertia::Drivers::Clock;
#endif

#if defined(INERTIA_HAS_AVR_TIMER1_CLOCK)
ISR(TIMER1_COMPA_vect) { Timer1Hardware::OnCompare(); }
#endif
#if defined(INERTIA_HAS_AVR_TIMER2_CLOCK)
ISR(TIMER2_COMPA_vect) { Timer2Hardware::OnCompare(); }
#endif

template<typename Timer>
struct Source
{
	Timer timer;
	ElapsedClock<Timer> clock;
	bool started = false;
	Source() : clock(timer) {}
	static bool Start(void* object)
	{
		Source& self = *static_cast<Source*>(object);
		self.started = self.timer.Start() && self.clock.Begin() == ClockResult::Success;
		return self.started;
	}
	static bool Read(void* object, uint64_t& value)
	{
		Source& self = *static_cast<Source*>(object);
		return self.started && self.clock.ReadExtendedMicros(value) == ClockResult::Success;
	}
};

struct Entry
{
	const char* name;
	void* source;
	bool (*start)(void*);
	bool (*read)(void*, uint64_t&);
	uint64_t before;
	uint64_t after;
	bool ready;
};

#if defined(INERTIA_HAS_AVR_TIMER1_CLOCK)
Source<AvrTimer1InterruptCounter> Timer1;
#endif
#if defined(INERTIA_HAS_AVR_TIMER2_CLOCK)
Source<AvrTimer2Counter> Timer2;
#endif
// Add an entry only when a platform has an implemented elapsed-counter driver.
Entry Sources[] = {
#if defined(INERTIA_HAS_AVR_TIMER1_CLOCK)
	{"Timer1", &Timer1, Source<AvrTimer1InterruptCounter>::Start, Source<AvrTimer1InterruptCounter>::Read, 0, 0, false},
#endif
#if defined(INERTIA_HAS_AVR_TIMER2_CLOCK)
	{"Timer2", &Timer2, Source<AvrTimer2Counter>::Start, Source<AvrTimer2Counter>::Read, 0, 0, false},
#endif
	{nullptr, nullptr, nullptr, nullptr, 0, 0, false}
};

void Report(const char* test, const char* name, bool success)
{
	Serial.print(success ? F("PASS ") : F("FAIL "));
	Serial.print(test); Serial.print(' '); Serial.println(name);
}

void CheckBlocking()
{
	for (Entry* e = Sources; e->name; ++e) if (e->ready && !e->read(e->source, e->before))
	{ Report("read", e->name, false); e->ready = false; }
	delay(500);
	for (Entry* e = Sources; e->name; ++e) if (e->ready)
	{
		uint64_t now = 0;
		const bool ok = e->read(e->source, now) && now - e->before >= 499000UL && now - e->before < 510000UL;
		Report("task blocking", e->name, ok);
	}
#if defined(ARDUINO_ARCH_AVR)
	for (Entry* e = Sources; e->name; ++e) if (e->ready && !e->read(e->source, e->before))
	{ Report("read", e->name, false); e->ready = false; }
	const uint8_t sreg = SREG; cli(); delayMicroseconds(4000); SREG = sreg;
	for (Entry* e = Sources; e->name; ++e) if (e->ready)
	{
		uint64_t now = 0;
		const bool ok = e->read(e->source, now) && now - e->before >= 3900UL && now - e->before < 10000UL;
		Report("interrupt blocking", e->name, ok);
	}
#endif
	for (Entry* e = Sources; e->name; ++e) if (e->ready)
	{
		uint64_t previous = 0, next = 0;
		bool ok = e->read(e->source, previous);
		for (uint16_t i = 0; i < 4000 && ok; ++i)
		{
			ok = e->read(e->source, next) && next >= previous && next - previous < 1000000UL;
			previous = next;
		}
		Report("rollover reads", e->name, ok);
	}
}

void RunTiming()
{
	bool available = false;
	Serial.println(F("BEGIN")); Serial.flush();
	for (Entry* e = Sources; e->name; ++e) if (e->ready)
	{
		if (!e->read(e->source, e->before)) { Serial.println(F("ERROR snapshot failed")); return; }
		available = true;
	}
	if (!available) { Serial.println(F("ERROR no available clock sources")); return; }
	delay(10000);
	for (Entry* e = Sources; e->name; ++e) if (e->ready)
		if (!e->read(e->source, e->after)) { Serial.println(F("ERROR snapshot failed")); return; }
	Serial.println(F("END"));
	for (Entry* e = Sources; e->name; ++e) if (e->ready)
	{
		Serial.print(F("DATA ")); Serial.print(e->name); Serial.print(' ');
		Serial.println(static_cast<uint32_t>(e->after - e->before));
	}
	Serial.println(F("DONE"));
}

void setup()
{
	Serial.begin(115200);
#if defined(ARDUINO_ARCH_AVR)
	Report("fake interrupt state", "AVR", ElapsedClockChecks::CheckInterruptState());
#endif
	if (!Sources[0].name) Serial.println(F("UNSUPPORTED: no interrupt-backed elapsed-counter driver for this platform"));
#if defined(ARDUINO_ARCH_STM32) || defined(ARDUINO_ARCH_STM32F1)
	Serial.println(F("UNSUPPORTED: STM32 timer and RTC elapsed-counter drivers not implemented"));
#endif
	for (Entry* e = Sources; e->name; ++e)
	{
		e->ready = e->start(e->source);
		Report("startup", e->name, e->ready);
	}
	CheckBlocking();
}

void loop()
{
	if (!Serial.available()) return;
	const char command = static_cast<char>(Serial.read());
	if (command == 'T') CheckBlocking();
	if (command == 'R') RunTiming();
}
