#ifndef _INERTIA_COMPONENTS_OPTICAL_OUTPUT_MONOCHROME_TRANSMITTER_h_
#define _INERTIA_COMPONENTS_OPTICAL_OUTPUT_MONOCHROME_TRANSMITTER_h_

#include "Packet.h"
#include "Discovery.h"

namespace Inertia
{
	namespace Components
	{
		namespace OpticalOutput
		{
			enum class MonochromeState : uint8_t
			{
				Idle, LeadingGuard, Discovery, PayloadGuard, Payload, TrailingGuard, Complete, Error
			};

			/// Hardware-independent, one-shot single-lane Direct-NRZ brightness source.
			/// Step timestamps are microseconds. Caller must apply IsHigh() promptly after each Step.
			template<uint16_t MaxPayloadBytes = Protocol::DefaultMaxPayloadBytes>
			class MonochromeTransmitter
			{
				Packet<MaxPayloadBytes> Frame;
				DiscoverySequence Discovery;
				MonochromeState State = MonochromeState::Idle;
				ErrorEnum LastError = ErrorEnum::None;
				uint32_t LastMicros = 0;
				uint32_t NibbleIndex = 0;
				uint8_t GroupCell = 0;
				uint8_t Code = 0;

			public:
				ErrorEnum Start(const uint8_t* payload, const uint16_t size)
				{
					if (IsActive()) { return LastError = ErrorEnum::Busy; }
					LastError = Frame.Build(payload, size);
					if (LastError != ErrorEnum::None) { State = MonochromeState::Error; return LastError; }
					Discovery.Start(MonochromeLink::Mode);
					State = MonochromeState::Discovery;
					NibbleIndex = 0;
					GroupCell = 0;
					Code = 0;
					return ErrorEnum::None;
				}

				ErrorEnum Start(const ByteView& payload)
				{
					return Start(payload.Data, payload.Size);
				}

				void Cancel() { State = MonochromeState::Idle; LastError = ErrorEnum::None; }
				void Fail(const ErrorEnum error) { State = MonochromeState::Error; LastError = error; }
				bool IsActive() const
				{
					return State != MonochromeState::Idle && State != MonochromeState::Complete
						&& State != MonochromeState::Error;
				}
				bool IsComplete() const { return State == MonochromeState::Complete; }
				MonochromeState GetState() const { return State; }
				ErrorEnum GetLastError() const { return LastError; }
				uint64_t GetNominalDurationMicros() const
				{
					return uint64_t(DiscoveryLink::PayloadHandoverMicros) + MonochromeLink::TrailingPauseMicros
						+ uint64_t(DiscoveryLink::EncodedCells) * DiscoveryLink::CellMicros
						+ uint64_t(MonochromeLink::TotalGroups(Frame.GetSize()))
							* MonochromeLink::CellsPerGroup * MonochromeLink::CellMicros;
				}

				bool IsHigh() const
				{
					if (State == MonochromeState::Payload)
					{
						return (Code & (uint8_t(0x10) >> GroupCell)) != 0;
					}
					return State == MonochromeState::Discovery && Discovery.IsHigh();
				}

				void Step(const uint32_t timestamp)
				{
					if (!IsActive()) { return; }
					if (State == MonochromeState::Discovery)
					{
						Discovery.Step(timestamp);
						if (Discovery.HasFailed()) { Fail(ErrorEnum::TimingOverrun); return; }
						if (Discovery.IsReady())
						{
							State = MonochromeState::Payload;
							LastMicros = Discovery.GetPayloadStartMicros();
							GroupCell = 0;
							PrepareCode();
						}
						return;
					}
					const uint32_t elapsed = timestamp - LastMicros;
					const uint32_t duration = State == MonochromeState::Payload
						? MonochromeLink::CellMicros : MonochromeLink::TrailingPauseMicros;
					if (elapsed < duration) { return; }
					// Payload cells preserve phase; the final LOW pause may extend freely.
					if (State == MonochromeState::Payload
						&& elapsed - duration > MonochromeLink::MaxLatenessMicros)
					{
						Fail(ErrorEnum::TimingOverrun);
						return;
					}
					LastMicros += duration;
					switch (State)
					{
					case MonochromeState::Payload:
						if (++GroupCell == MonochromeLink::CellsPerGroup)
						{
							GroupCell = 0;
							++NibbleIndex;
							if (NibbleIndex > Frame.GetNibbleCount())
							{
								State = MonochromeState::TrailingGuard;
								LastMicros = timestamp;
							}
							else
							{
								PrepareCode();
							}
						}
						break;
					case MonochromeState::TrailingGuard:
						State = MonochromeState::Complete;
						break;
					default: break;
					}
				}

			private:
				void PrepareCode()
				{
					if (NibbleIndex < Frame.GetNibbleCount())
					{
						const uint8_t byte = Frame.GetData()[NibbleIndex >> 1];
						const uint8_t nibble = (NibbleIndex & 1) == 0 ? (byte >> 4) : (byte & 0x0F);
						Code = FourBFiveB::Encode(nibble);
					}
					else
					{
						Code = FourBFiveB::TerminateCode;
					}
				}
			};
		}
	}
}
#endif
