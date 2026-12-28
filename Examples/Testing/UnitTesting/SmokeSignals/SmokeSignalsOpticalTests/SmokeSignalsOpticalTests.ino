#include <Arduino.h>
#include <InertiaModel.h>
#include "OpticalChecks.h"
#include "StripDriverChecks.h"
#include "ParallelChecks.h"
#include "ProtocolChecks.h"
#include "OutputTaskChecks.h"

void setup()
{
	Serial.begin(115200);
	bool passed = TestProtocolPrimitives() && TestWaveform() && TestStartsAndCancellation() && TestFailures()
		&& TestOutputTask() && TestScheduledOpticalOutput() && TestMultipleInterfaces() && TestStripFrames<3>() && TestStripFrames<4>() && TestStripOutput()
		&& TestMonochromeParallelEquivalence() && TestParallelWaveform<1, OpticalLaneMode::Monochrome>() && TestParallelWaveform<1, OpticalLaneMode::Rgb>()
		&& TestParallelWaveform<2, OpticalLaneMode::Monochrome>() && TestParallelWaveform<2, OpticalLaneMode::Rgb>()
		&& TestParallelWaveform<4, OpticalLaneMode::Monochrome>() && TestParallelWaveform<4, OpticalLaneMode::Rgb>()
		&& TestParallelFailures() && TestParallelStripAdapter() && TestParallelLaneRenderer();
#if defined(ARDUINO_AVR_MEGA2560) || !defined(ARDUINO_ARCH_AVR)
	passed = passed && TestParallelWaveform<8, OpticalLaneMode::Monochrome>() && TestParallelWaveform<8, OpticalLaneMode::Rgb>()
		&& TestParallelWaveform<16, OpticalLaneMode::Monochrome>() && TestParallelWaveform<16, OpticalLaneMode::Rgb>()
		&& TestParallelWaveform<32, OpticalLaneMode::Monochrome>() && TestParallelWaveform<32, OpticalLaneMode::Rgb>()
		&& TestParallelWaveform<64, OpticalLaneMode::Monochrome>() && TestParallelWaveform<64, OpticalLaneMode::Rgb>();
#endif
	if (passed) Serial.println(F("RESULT: PASS"));
	else
	{
		Serial.print(F("RESULT: FAIL line "));
		Serial.println(FailedLine);
	}
}

void loop() {}
