#include <Arduino.h>
#define _TASK_OO_CALLBACKS
#include <TScheduler.hpp>

static uint32_t Now = 0;
static uint32_t TestMicros() { return Now; }
#define micros TestMicros
#include <InertiaModel.h>
#include <InertiaDrivers.h>
#undef micros

using namespace Inertia::Model;
using namespace Inertia::Components::Kinematic;

template<typename T>
struct Source : Inertia::Components::DataSource::IDataSource<T>
{
	T Value{};
	bool Available = true;
	bool GetData(T& output) override
	{
		if (!Available) return false;
		output = Value;
		return true;
	}
};

static unsigned Passed = 0;
static unsigned Failed = 0;

void Check(const char* name, bool result)
{
	Serial.print(result ? F("PASS: ") : F("FAIL: "));
	Serial.println(name);
	if (result) ++Passed; else ++Failed;
}

void TestVelocity()
{
	Source<timestamped_position_t> source;
	PeriodicVelocityEstimator<0> estimator(&source);
	timestamped_velocity_t output{};
	Now = 1000000;
	source.Value.timestamp = Now;
	estimator.Start();
	estimator.Step();
	Check("velocity requires two positions", !estimator.GetData(output));
	Now += 20000;
	source.Value.timestamp += 10000;
	source.Value.x = 10;
	source.Value.y = -5;
	estimator.Step();
	Check("velocity uses acquisition dt", estimator.GetData(output)
		&& output.x == 1000 && output.y == -500 && output.timestamp == source.Value.timestamp);
	Now += 10000;
	estimator.Step();
	Check("duplicate does not refresh timestamp", estimator.GetData(output) && output.timestamp == 1010000);
	bool stationary = true;
	for (unsigned i = 0; i < 201; ++i)
	{
		Now += 10000;
		source.Value.timestamp = Now;
		estimator.Step();
		stationary = stationary && estimator.GetData(output)
			&& output.x == 0 && output.y == 0 && output.timestamp == Now;
	}
	Check("fresh unchanged positions remain valid zero velocity", stationary);
	Now = source.Value.timestamp + 499999;
	Check("velocity valid before deadline", estimator.GetData(output));
	Now++;
	output.x = 4321;
	Check("velocity expires without Step and preserves output", !estimator.GetData(output) && output.x == 4321);
	Now += 10000;
	source.Value.timestamp = Now;
	source.Value.x = 10000;
	estimator.Step();
	Check("recovery requires new baseline", !estimator.GetData(output));
	Now += 10000;
	source.Value.timestamp = Now;
	source.Value.x += 2;
	estimator.Step();
	Check("recovery excludes unknown motion", estimator.GetData(output) && output.x == 200);
	source.Available = false;
	Check("source loss invalidates before Step", !estimator.GetDataRaw(output));
	source.Available = true;
	estimator.Stop();
	estimator.Step();
	Check("stopped velocity cannot revive", !estimator.GetData(output));
	estimator.Start();
	Now = UINT32_MAX - 4999;
	source.Value.timestamp = Now;
	source.Value.x = 0;
	estimator.Step();
	Now += 10000;
	source.Value.timestamp = Now;
	source.Value.x = -10;
	estimator.Step();
	Check("velocity supports timestamp wrap", estimator.GetData(output) && output.x == -1000 && output.timestamp == 5000);
}

void TestAltitude()
{
	Source<timestamped_quality_range16_t> range;
	Source<timestamped_euler_angle_t> orientation;
	PeriodicAngleAwareAltitudeEstimator<0> estimator(&range, &orientation);
	timestamped_quality_range16_t output{};
	estimator.SetDistanceLimits(0, 2000);
	Now = 3000000;
	range.Value.timestamp = orientation.Value.timestamp = Now;
	range.Value.distance = 123;
	range.Value.quality = 255;
	estimator.Start();
	estimator.Step();
	Check("fresh altitude accepted", estimator.GetData(output) && output.distance == 123);
	range.Available = false;
	output.distance = 987;
	Check("range loss withdraws altitude and preserves output", !estimator.GetData(output) && output.distance == 987);
	range.Available = true;
	Now += 500000;
	Check("altitude expires without Step", !estimator.GetRawData(output));
	range.Value.timestamp = Now;
	estimator.Step();
	Check("fresh range cannot disguise stale orientation", !estimator.GetData(output));
	orientation.Value.timestamp = Now;
	estimator.Step();
	Check("fresh inputs restore altitude", estimator.GetData(output));
	range.Value.quality = 0;
	Check("zero quality rejected", !estimator.GetData(output));
	estimator.Stop();
	range.Value.quality = 255;
	estimator.Step();
	Check("stopped altitude cannot revive", !estimator.GetData(output));
}

void TestRawCaches()
{
	Inertia::Drivers::OpticalFlow::MTF0X::Device::Driver driver;
	driver.Start();
	Now = UINT32_MAX - 100000;
	const uint8_t flow[] = { '$', 'X', '<', 0, 2, 0x1F, 9, 0, 200, 0, 0, 0, 0, 0, 0, 0, 0 };
	const uint8_t range[] = { '$', 'X', '<', 0, 1, 0x1F, 5, 0, 200, 100, 0, 0, 0 };
	auto feed = [&](const uint8_t* bytes, size_t size, bool corrupt = false)
	{
		uint8_t checksum = 0;
		for (size_t i = 0; i < size; ++i)
		{
			driver.Parse(bytes[i]);
			if (i < 3) continue;
			checksum ^= bytes[i];
			for (uint8_t bit = 0; bit < 8; ++bit)
				checksum = (checksum & 0x80) ? uint8_t((checksum << 1) ^ 0xD5) : uint8_t(checksum << 1);
		}
		driver.Parse(corrupt ? checksum ^ 1 : checksum);
	};
	Check("flow packet count starts at zero", driver.GetFlowPacketCount() == 0);
	feed(flow, sizeof(flow));
	feed(range, sizeof(range));
	Check("only flow packets advance sequence", driver.GetFlowPacketCount() == 1);
	feed(flow, sizeof(flow), true);
	Check("bad checksum does not advance flow sequence", driver.GetFlowPacketCount() == 1);
	const uint8_t shortFlow[] = { '$', 'X', '<', 0, 2, 0x1F, 1, 0, 200 };
	feed(shortFlow, sizeof(shortFlow));
	Check("wrong payload size does not advance flow sequence", driver.GetFlowPacketCount() == 1);
	feed(flow, sizeof(flow));
	Check("identical accepted flow advances sequence", driver.GetFlowPacketCount() == 2);
	timestamped_quality_flow_translation_t flowOutput{};
	timestamped_quality_range16_t rangeOutput{};
	Check("zero-motion packet is a valid flow measurement", driver.GetFlow(flowOutput)
		&& flowOutput.x == 0 && flowOutput.y == 0 && flowOutput.quality == 200 && flowOutput.timestamp == Now);
	Check("range packet accepted", driver.GetRange(rangeOutput) && rangeOutput.distance == 100);
	Now += 499999;
	Check("raw caches fresh across timestamp wrap", driver.GetFlow(flowOutput) && driver.GetRange(rangeOutput));
	Now++;
	flowOutput.x = 456;
	rangeOutput.distance = 789;
	Check("raw caches expire and preserve output", !driver.GetFlow(flowOutput) && flowOutput.x == 456
		&& !driver.GetRange(rangeOutput) && rangeOutput.distance == 789);
	driver.Start();
	Check("driver restart resets flow sequence and cache", driver.GetFlowPacketCount() == 0 && !driver.GetFlow(flowOutput));
}

void TestCalibratedFlow()
{
	Source<timestamped_quality_flow_translation_t> source;
	PeriodicCalibratedFlow<> calibrated(&source);
	Now = 5000000;
	source.Value.timestamp = Now;
	source.Value.x = 15;
	source.Value.quality = 255;
	calibrated.Start();
	calibrated.Step();
	timestamped_quality_flow_translation_t output{};
	Check("calibrated flow preserves sample time", calibrated.GetData(output) && output.timestamp == Now && output.x == 15);
	source.Value.timestamp += 10000;
	Now += 10000;
	Check("new raw packet does not withdraw fresh calibrated sample", calibrated.GetData(output) && output.timestamp == 5000000);
	source.Value.quality = 20;
	Check("newer low quality propagates before Step", calibrated.GetData(output) && output.quality == 20);
	source.Available = false;
	Check("source loss withdraws calibrated flow", !calibrated.GetData(output));
	source.Available = true;
	Now += 500000;
	output.x = 765;
	Check("calibrated flow expires and preserves output", !calibrated.GetData(output) && output.x == 765);
}

void setup()
{
	Serial.begin(115200);
	delay(1000);
	TestVelocity();
	TestAltitude();
	TestRawCaches();
	TestCalibratedFlow();
	Serial.print(F("Passed: ")); Serial.println(Passed);
	Serial.print(F("Failed: ")); Serial.println(Failed);
}

void loop() {}
