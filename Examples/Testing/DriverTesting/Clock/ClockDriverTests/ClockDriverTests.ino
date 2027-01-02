#include <Arduino.h>
#include <InertiaModel.h>
#include <InertiaDrivers.h>

using namespace Inertia::Components::Clock;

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
		if (!self.timer.Start()) return false;
		self.started = self.clock.Begin() == ClockResult::Success;
		if (!self.started) self.timer.Stop();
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
	uint32_t taskMinimum;
	uint32_t taskMaximum;
	uint32_t interruptMinimum;
	uint32_t interruptMaximum;
	uint32_t readMaximum;
};

void Report(const char* test, const char* name, bool success)
{
	Serial.print(success ? F("PASS ") : F("FAIL "));
	Serial.print(test); Serial.print(' '); Serial.println(name);
}

#include "ClockSources.h"

void CheckBlocking()
{
	bool available = false;
	for (Entry* e = Sources; e->name; e++) if (e->ready)
	{
		if (!e->read(e->source, e->before)) { Report("read", e->name, false); e->ready = false; }
		else available = true;
	}
	if (!available) { Serial.println(F("ERROR no available clock sources")); return; }
	delay(500);
	for (Entry* e = Sources; e->name; e++) if (e->ready)
	{
		if (!e->taskMinimum) { Serial.print(F("SKIP task blocking ")); Serial.println(e->name); continue; }
		uint64_t now = 0;
		const bool read = e->read(e->source, now);
		const bool ok = read && now >= e->before && now - e->before >= e->taskMinimum && now - e->before < e->taskMaximum;
		Report("task blocking", e->name, ok);
		if (!read) e->ready = false;
	}
	bool interruptCheck = false;
	for (Entry* e = Sources; e->name; e++) if (e->ready && e->interruptMinimum)
	{
		if (!e->read(e->source, e->before)) { Report("read", e->name, false); e->ready = false; }
		else interruptCheck = true;
	}
	const bool blocked = interruptCheck && PlatformBlockInterrupts();
	for (Entry* e = Sources; e->name; e++) if (e->ready)
	{
		if (!e->interruptMinimum || !blocked) { Serial.print(F("SKIP interrupt blocking ")); Serial.println(e->name); continue; }
		uint64_t now = 0;
		const bool read = e->read(e->source, now);
		const bool ok = read && now >= e->before && now - e->before >= e->interruptMinimum && now - e->before < e->interruptMaximum;
		Report("interrupt blocking", e->name, ok);
		if (!read) e->ready = false;
	}
	for (Entry* e = Sources; e->name; e++) if (e->ready)
	{
		uint64_t previous = 0, next = 0;
		bool ok = e->read(e->source, previous);
		for (uint16_t i = 0; i < 4000 && ok; i++)
		{
			ok = e->read(e->source, next) && next >= previous
				&& (!e->readMaximum || next - previous < e->readMaximum);
			previous = next;
		}
		Report("monotonic reads", e->name, ok);
	}
}

void RunTiming()
{
	bool available = false;
	Serial.println(F("BEGIN")); Serial.flush();
	for (Entry* e = Sources; e->name; e++) if (e->ready)
	{
		if (!e->read(e->source, e->before)) { Serial.println(F("ERROR snapshot failed")); return; }
		available = true;
	}
	if (!available) { Serial.println(F("ERROR no available clock sources")); return; }
	delay(10000);
	for (Entry* e = Sources; e->name; e++) if (e->ready)
	{
		if (!e->read(e->source, e->after)) { Serial.println(F("ERROR snapshot failed")); return; }
		if (e->after < e->before || e->after - e->before > UINT32_MAX)
		{ Serial.println(F("ERROR invalid timing delta")); return; }
	}
	Serial.println(F("END"));
	for (Entry* e = Sources; e->name; e++) if (e->ready)
	{
		Serial.print(F("DATA ")); Serial.print(e->name); Serial.print(' ');
		Serial.println(static_cast<uint32_t>(e->after - e->before));
	}
	Serial.println(F("DONE"));
}

void setup()
{
	Serial.begin(115200);
	RunPlatformChecks();
	if (!Sources[0].name) Serial.println(F("UNSUPPORTED: no elapsed-counter driver registered for this platform"));
	for (Entry* e = Sources; e->name; e++)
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
	if (command == 'H') ReportPlatformChecks();
	if (command == 'L') RunLongChecks();
}
