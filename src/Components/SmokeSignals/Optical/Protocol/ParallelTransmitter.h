#ifndef _INERTIA_SMOKE_SIGNALS_OPTICAL_PROTOCOL_PARALLEL_TRANSMITTER_h_
#define _INERTIA_SMOKE_SIGNALS_OPTICAL_PROTOCOL_PARALLEL_TRANSMITTER_h_

#include "Packet.h"
#include "Discovery.h"

namespace Inertia
{
	namespace Components
	{
		namespace SmokeSignals
		{
			namespace Optical
			{
				namespace ProtocolDetail
				{
					/// Hardware-independent, one-shot parallel Direct-NRZ source (nibble-per-stream + 'T' termination).
					/// Step timestamps are microseconds. Apply output promptly after each Step; no push is implied.
					template<uint8_t Lanes, uint16_t MaxPayloadBytes = Protocol::DefaultMaxPayloadBytes,
						LaneModeEnum LaneMode = LaneModeEnum::Monochrome>
					class ParallelTransmitter
					{
						using Link = ParallelLink<Lanes, LaneMode>;
						Packet<MaxPayloadBytes> Frame;
						DiscoverySequence Discovery;
						StateEnum State = StateEnum::Idle;
						ErrorEnum LastError = ErrorEnum::None;
						uint32_t LastCellMicros = 0;
						uint32_t FirstNibble = 0;
						uint8_t GroupCell = 0;
						uint8_t Codes[Link::StreamCount]{};

					public:
						ErrorEnum Start(const uint8_t* payload, const uint16_t size)
						{
							if (IsActive()) { return LastError = ErrorEnum::Busy; }
							LastError = Frame.Build(payload, size);
							if (LastError != ErrorEnum::None) { State = StateEnum::Error; return LastError; }
							State = StateEnum::LeadingGuard;
							Discovery.Start(Link::Mode);
							FirstNibble = 0;
							GroupCell = 0;
							return ErrorEnum::None;
						}

						ErrorEnum Start(const ByteView& payload)
						{
							return Start(payload.Data, payload.Size);
						}

						void Cancel() { State = StateEnum::Idle; LastError = ErrorEnum::None; }
						void Fail(const ErrorEnum error) { State = StateEnum::Error; LastError = error; }
						bool IsActive() const
						{
							return State == StateEnum::LeadingGuard || State == StateEnum::Sending
								|| State == StateEnum::TrailingGuard;
						}
						bool IsComplete() const { return State == StateEnum::Complete; }
						StateEnum GetState() const { return State; }
						ErrorEnum GetLastError() const { return LastError; }
						bool IsStepDue(const uint32_t timestamp) const
						{
							if (State == StateEnum::LeadingGuard) { return Discovery.IsStepDue(timestamp); }
							if (State == StateEnum::Sending) { return timestamp - LastCellMicros >= Link::CellMicros; }
							if (State == StateEnum::TrailingGuard) { return timestamp - LastCellMicros >= Link::TrailingPauseMicros; }
							return false;
						}
						uint64_t GetNominalDurationMicros() const
						{
							return uint64_t(DiscoveryLink::PayloadHandoverMicros) + Link::TrailingPauseMicros
								+ uint64_t(DiscoveryLink::EncodedCells) * DiscoveryLink::CellMicros
								+ uint64_t(Link::TotalGroups(Frame.GetSize()))
								* Link::CellsPerGroup * Link::CellMicros;
						}

						bool IsHigh(const uint8_t lane) const
						{
							if (lane >= Lanes) { return false; }
							if (State == StateEnum::LeadingGuard) { return Discovery.IsHigh(); }
							return State == StateEnum::Sending && StreamHigh(LaneMode == LaneModeEnum::Rgb ? lane * 3 : lane);
						}

						uint8_t GetColorMask(const uint8_t lane) const
						{
							if (lane >= Lanes) { return 0; }
							if (LaneMode == LaneModeEnum::Monochrome) { return IsHigh(lane) ? 7 : 0; }
							if (State == StateEnum::LeadingGuard) { return Discovery.GetColorMask(); }
							if (State != StateEnum::Sending) { return 0; }
							const uint8_t stream = lane * 3;
							return (StreamHigh(stream) ? 4 : 0) | (StreamHigh(stream + 1) ? 2 : 0)
								| (StreamHigh(stream + 2) ? 1 : 0);
						}

						void Step(const uint32_t timestamp)
						{
							if (!IsActive()) { return; }
							if (State == StateEnum::LeadingGuard)
							{
								Discovery.Step(timestamp);
								if (Discovery.HasFailed()) { Fail(ErrorEnum::TimingOverrun); }
								else if (Discovery.IsReady())
								{
									State = StateEnum::Sending;
									LastCellMicros = Discovery.GetPayloadStartMicros();
									GroupCell = 0;
									PrepareGroup();
								}
								return;
							}

							const uint32_t elapsed = timestamp - LastCellMicros;
							if (State == StateEnum::Sending && elapsed >= Link::CellMicros)
							{
								if (elapsed - Link::CellMicros > Link::MaxLatenessMicros)
								{
									Fail(ErrorEnum::TimingOverrun);
									return;
								}
								LastCellMicros += Link::CellMicros;
								if (++GroupCell == Link::CellsPerGroup)
								{
									GroupCell = 0;
									FirstNibble += Link::StreamCount;
									if (FirstNibble > Frame.GetNibbleCount())
									{
										State = StateEnum::TrailingGuard;
										LastCellMicros = timestamp;
										return;
									}
									PrepareGroup();
								}
							}
							else if (State == StateEnum::TrailingGuard && elapsed >= Link::TrailingPauseMicros)
							{
								State = StateEnum::Complete;
							}
						}

					private:
						bool StreamHigh(const uint8_t stream) const
						{
							return (Codes[stream] & (uint8_t(0x10) >> GroupCell)) != 0;
						}

						void PrepareGroup()
						{
							const uint32_t nibbleCount = Frame.GetNibbleCount();
							for (uint8_t stream = 0; stream < Link::StreamCount; ++stream)
							{
								const uint32_t nibbleIndex = FirstNibble + stream;
								if (nibbleIndex < nibbleCount)
								{
									const uint8_t byte = Frame.GetData()[nibbleIndex >> 1];
									const uint8_t nibble = (nibbleIndex & 1) == 0 ? (byte >> 4) : (byte & 0x0F);
									Codes[stream] = FourBFiveB::Encode(nibble);
								}
								else
								{
									Codes[stream] = FourBFiveB::TerminateCode;
								}
							}
						}
					};
				}
			}
		}
	}
}
#endif
