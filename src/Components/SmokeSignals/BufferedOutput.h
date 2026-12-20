#ifndef _INERTIA_COMPONENTS_SMOKE_SIGNALS_BUFFERED_OUTPUT_h_
#define _INERTIA_COMPONENTS_SMOKE_SIGNALS_BUFFERED_OUTPUT_h_

#include <stdint.h>
#include <string.h>
#include "Model.h"

namespace Inertia
{
	namespace Components
	{
		namespace SmokeSignals
		{
			enum class BufferErrorEnum : uint8_t
			{
				None,
				InvalidPayload,
				BufferTooSmall,
				NoPayload
			};

			template<typename OutputType, uint16_t Capacity>
			class BufferedOutput
			{
				static_assert(Capacity > 0, "Payload buffer capacity must be positive.");

				OutputType& Output;
				uint8_t Buffer[Capacity]{};
				uint16_t PayloadSize = 0;
				bool Prepared = false;
				bool Writing = false;
				BufferErrorEnum BufferError = BufferErrorEnum::None;

				bool IsBusy() const
				{
					const StateEnum state = Output.GetState();
					return state == StateEnum::Active || state == StateEnum::Cancelling;
				}

			public:
				using ErrorType = typename OutputType::ErrorType;
				static constexpr uint16_t BufferCapacity = Capacity;

				explicit BufferedOutput(OutputType& output) : Output(output) {}
				BufferedOutput(const BufferedOutput&) = delete;
				BufferedOutput& operator=(const BufferedOutput&) = delete;

				/// <summary>
				/// Acquires writable access to the internal payload buffer for zero-copy encoding.
				/// Returns nullptr while the output is active or cancelling without disturbing the active payload.
				/// Otherwise clears any previously staged payload until StartPayload succeeds.
				/// </summary>
				uint8_t* BeginPayload()
				{
					if (IsBusy()) return nullptr;
					Prepared = false;
					PayloadSize = 0;
					Writing = true;
					BufferError = BufferErrorEnum::None;
					return Buffer;
				}

				/// <summary>
				/// Commits bytes written via BeginPayload() and starts output.
				/// Keeps the staged payload for Retry() even if the backend rejects the start.
				/// </summary>
				StartResultEnum StartPayload(const uint16_t size)
				{
					if (IsBusy()) return StartResultEnum::Busy;
					if (!Writing)
					{
						BufferError = BufferErrorEnum::NoPayload;
						return StartResultEnum::Rejected;
					}
					Writing = false;
					if (size == 0)
					{
						Prepared = false;
						PayloadSize = 0;
						BufferError = BufferErrorEnum::InvalidPayload;
						return StartResultEnum::Rejected;
					}
					if (size > Capacity)
					{
						Prepared = false;
						PayloadSize = 0;
						BufferError = BufferErrorEnum::BufferTooSmall;
						return StartResultEnum::Rejected;
					}
					PayloadSize = size;
					Prepared = true;
					BufferError = BufferErrorEnum::None;
					return Output.Start(Buffer, PayloadSize);
				}

				/// <summary>
				/// Copies an opaque byte payload into the internal buffer and starts output.
				/// </summary>
				StartResultEnum Start(const uint8_t* bytes, const uint16_t size)
				{
					if (IsBusy()) return StartResultEnum::Busy;
					Writing = false;
					if (bytes == nullptr || size == 0)
					{
						Prepared = false;
						PayloadSize = 0;
						BufferError = BufferErrorEnum::InvalidPayload;
						return StartResultEnum::Rejected;
					}
					if (size > Capacity)
					{
						Prepared = false;
						PayloadSize = 0;
						BufferError = BufferErrorEnum::BufferTooSmall;
						return StartResultEnum::Rejected;
					}
					memmove(Buffer, bytes, size);
					PayloadSize = size;
					Prepared = true;
					BufferError = BufferErrorEnum::None;
					return Output.Start(Buffer, PayloadSize);
				}

				StartResultEnum Start(const PayloadView payload)
				{
					return Start(payload.Data, payload.Size);
				}

				/// <summary>
				/// Retries transmission using the last staged payload bytes without re-encoding.
				/// </summary>
				StartResultEnum Retry()
				{
					if (IsBusy()) return StartResultEnum::Busy;
					if (!Prepared)
					{
						BufferError = BufferErrorEnum::NoPayload;
						return StartResultEnum::Rejected;
					}
					BufferError = BufferErrorEnum::None;
					return Output.Start(Buffer, PayloadSize);
				}

				void ClearPayload()
				{
					if (IsBusy()) return;
					Prepared = false;
					Writing = false;
					PayloadSize = 0;
					BufferError = BufferErrorEnum::None;
				}

				void Update(const uint32_t nowMicros) { Output.Update(nowMicros); }
				void Cancel() { Output.Cancel(); }
				StateEnum GetState() const { return Output.GetState(); }
				ErrorType GetLastError() const { return Output.GetLastError(); }
				BufferErrorEnum GetBufferError() const { return BufferError; }
				bool HasPayload() const { return Prepared; }
				uint16_t GetPayloadSize() const { return Prepared ? PayloadSize : 0; }

				PayloadView GetPayload() const
				{
					return PayloadView{ Prepared ? Buffer : nullptr, Prepared ? PayloadSize : static_cast<uint16_t>(0) };
				}

				OutputType& GetOutput() { return Output; }
				const OutputType& GetOutput() const { return Output; }
			};
		}
	}
}
#endif
