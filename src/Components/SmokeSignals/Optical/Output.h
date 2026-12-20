#ifndef _INERTIA_COMPONENTS_SMOKE_SIGNALS_OPTICAL_OUTPUT_h_
#define _INERTIA_COMPONENTS_SMOKE_SIGNALS_OPTICAL_OUTPUT_h_

#include "../Model.h"
#include "Model.h"
#include "Protocol/Model.h"

namespace Inertia
{
	namespace Components
	{
		namespace SmokeSignals
		{
			namespace Optical
			{
				template<typename SignalType>
				class Output
				{
					using SenderError = ProtocolDetail::ErrorEnum;
					SignalType Signal;
					StateEnum State = StateEnum::Idle;
					ErrorEnum LastError = ErrorEnum::None;
					bool CleanupFailed = false;

				public:
					using ErrorType = ErrorEnum;
					explicit Output(typename SignalType::Driver& driver) : Signal(driver) {}

					StartResultEnum Start(const uint8_t* bytes, const uint16_t size)
					{
						if (State == StateEnum::Active || State == StateEnum::Cancelling) return StartResultEnum::Busy;
						const SenderError result = Signal.Start(bytes, size);
						if (result != SenderError::None)
						{
							LastError = result == SenderError::PayloadTooLarge ? ErrorEnum::PayloadTooLarge
								: result == SenderError::InvalidPayload ? ErrorEnum::InvalidPayload : ErrorEnum::SignalFailure;
							return StartResultEnum::Rejected;
						}
						if (!Signal.Begin())
						{
							Signal.Cancel();
							LastError = ErrorEnum::AcquireFailed;
							return StartResultEnum::Rejected;
						}
						LastError = ErrorEnum::None;
						CleanupFailed = false;
						State = StateEnum::Active;
						return StartResultEnum::Accepted;
					}

					void Update(const uint32_t nowMicros)
					{
						if (State == StateEnum::Cancelling) { Finish(StateEnum::Cancelled); return; }
						if (State != StateEnum::Active) return;
						Signal.Step(nowMicros);
						const SenderError error = Signal.GetLastError();
						if (error != SenderError::None)
						{
							LastError = error == SenderError::TimingOverrun ? ErrorEnum::TimingOverrun : ErrorEnum::SignalFailure;
							Finish(StateEnum::Failed);
						}
						else if (Signal.IsComplete()) Finish(StateEnum::Completed);
						else if (!Signal.Write())
						{
							LastError = ErrorEnum::WriteFailed;
							Finish(StateEnum::Failed);
						}
					}

					void Cancel() { if (State == StateEnum::Active) State = StateEnum::Cancelling; }
					StateEnum GetState() const { return State; }
					ErrorEnum GetLastError() const { return LastError; }
					bool HasCleanupFailed() const { return CleanupFailed; }

				private:
					void Finish(const StateEnum finalState)
					{
						Signal.Cancel();
						CleanupFailed = !Signal.End();
						if (CleanupFailed && LastError == ErrorEnum::None) LastError = ErrorEnum::CleanupFailed;
						State = CleanupFailed ? StateEnum::Failed : finalState;
					}
				};
			}
		}
	}
}
#endif
