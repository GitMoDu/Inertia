#ifndef _SMOKE_SIGNALS_EXAMPLE_IDLE_DRIVER_h_
#define _SMOKE_SIGNALS_EXAMPLE_IDLE_DRIVER_h_

#include <Components/SmokeSignals/Optical/Model.h>
#include <stdint.h>

enum class IdleLevelEnum : uint8_t { Low, High };

template<typename StripAdapter, uint8_t Lanes, IdleLevelEnum IdleLevel>
class IdleDriver : public Inertia::Components::SmokeSignals::Optical::IParallelDriver
{
	static_assert(IdleLevel == IdleLevelEnum::Low || IdleLevel == IdleLevelEnum::High, "Unsupported idle level.");
	StripAdapter& Adapter;
	bool SessionActive = false;
	bool OutputActive = false;

	bool WriteIdle()
	{
		uint8_t masks[Lanes]{};
		for (uint8_t lane = 0; lane < Lanes; ++lane)
			masks[lane] = IdleLevel == IdleLevelEnum::High ? 7 : 0;
		return Adapter.WriteOpticalLanes(masks, Lanes);
	}

public:
	explicit IdleDriver(StripAdapter& adapter) : Adapter(adapter) {}

	bool StartSession()
	{
		if (SessionActive || !Adapter.BeginOpticalOutput()) return false;
		SessionActive = true;
		return WriteIdle();
	}

	bool StopSession()
	{
		if (!SessionActive || OutputActive) return false;
		const bool cleared = Adapter.EndOpticalOutput();
		SessionActive = false;
		return cleared;
	}

	bool HasSession() const { return SessionActive; }
	bool BeginOpticalOutput() override
	{
		if (!SessionActive || OutputActive) return false;
		OutputActive = true;
		return true;
	}
	bool WriteOpticalLanes(const uint8_t* masks, uint8_t count) override
	{
		return OutputActive && Adapter.WriteOpticalLanes(masks, count);
	}
	bool EndOpticalOutput() override
	{
		if (!OutputActive) return false;
		const bool written = WriteIdle();
		OutputActive = false;
		return written;
	}
};

#endif
