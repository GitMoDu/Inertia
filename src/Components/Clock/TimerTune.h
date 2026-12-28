#ifndef _INERTIA_COMPONENTS_CLOCK_TIMER_TUNE_h_
#define _INERTIA_COMPONENTS_CLOCK_TIMER_TUNE_h_
#include "Model.h"

namespace Inertia { namespace Components { namespace Clock {
	struct TimerTune
	{
		uint16_t Top;
		int64_t CoarsePpb;
		int32_t ResidualPpb;
	};

	// Prepare before starting the driver; coarse and fine factors compose multiplicatively.
	inline ClockResult CalculateTimerTune(int32_t ratePpb, uint32_t nominalPeriod,
		uint16_t maximumTop, TimerTune& tune)
	{
		if (ratePpb <= -1000000000L || ratePpb >= 1000000000L
			|| nominalPeriod < 2 || nominalPeriod > static_cast<uint32_t>(maximumTop) + 1UL)
			return ClockResult::InvalidConfiguration;
		const uint64_t factor = static_cast<uint64_t>(1000000000LL + ratePpb);
		uint64_t period = (static_cast<uint64_t>(nominalPeriod) * 1000000000ULL + factor / 2) / factor;
		if (period < 2) period = 2;
		if (period > static_cast<uint32_t>(maximumTop) + 1UL) period = static_cast<uint32_t>(maximumTop) + 1UL;
		const int64_t residual = static_cast<int64_t>((factor * period + nominalPeriod / 2) / nominalPeriod) - 1000000000LL;
		if (residual <= -1000000000LL || residual >= 1000000000LL) return ClockResult::InvalidConfiguration;
		tune = TimerTune{ static_cast<uint16_t>(period - 1),
			static_cast<int64_t>((static_cast<uint64_t>(nominalPeriod) * 1000000000ULL + period / 2) / period) - 1000000000LL,
			static_cast<int32_t>(residual) };
		return ClockResult::Success;
	}
} } }
#endif
