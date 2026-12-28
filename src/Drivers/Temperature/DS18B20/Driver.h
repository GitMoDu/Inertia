#ifndef _INERTIA_DRIVERS_TEMPERATURE_DS18B20_DRIVER_h
#define _INERTIA_DRIVERS_TEMPERATURE_DS18B20_DRIVER_h

#include "Model.h"
#include <Arduino.h>
#include "../../../Components/HardwareInterface/OneWire/Model.h"
#include "../../../Components/Core/DataSource/Model.h"

namespace Inertia
{
	namespace Drivers
	{
		namespace Temperature
		{
			namespace Ds18b20
			{
				// One acquisition state machine for asynchronous or adapted synchronous transports.
				template<typename BusType>
				class Driver : public Components::Lifecycle::IPeriodicDriver,
					public Components::DataSource::IDataSource<Inertia::Model::timestamped_temperature_t>
				{
				private:
					using Operation = Components::HardwareInterface::OneWire::Operation;
					using Status = Components::HardwareInterface::OneWire::Status;
					using BusError = Components::HardwareInterface::OneWire::Error;

					enum class Phase : uint8_t { Idle, Reset, SelectConvert, Convert, Wait, Ready, ReadReset, SelectRead, ReadCommand, Scratchpad, Complete, Failed };

					BusType& Bus;

					uint8_t Scratchpad[9]{};

					uint32_t SampleMicros = 0;
					uint32_t LastStartMillis = 0;

					uint32_t ConversionSince = 0;
					uint32_t OperationSince = 0;


					int16_t Sample = 0;
					uint8_t Index = 0;

					Phase State = Phase::Idle;
					Error LastError = Error::None;

					bool Active = false;
					bool Running = false;

					const uint32_t PeriodMillis;
					uint8_t ReportedError = 0xff;
					uint8_t ReportedValue = 0xff;

					void SetError(Error error, uint8_t value = 0)
					{
						LastError = error;
						if (error == Error::None) { ReportedError = ReportedValue = 0xff; return; }
						const uint8_t code = static_cast<uint8_t>(error);
						if (LogListener != nullptr && (ReportedError != code || ReportedValue != value))
						{
							LogListener->OnLog(Inertia::Model::LogEntryStruct{
								LOG_TAG, InstanceId, error == Error::Cancelled ? Inertia::Model::LogTypeEnum::Info : Inertia::Model::LogTypeEnum::Error,
								code, value });
							ReportedError = code;
							ReportedValue = value;
						}
					}

					void Fail(Error error, uint8_t value = 0)
					{
						SetError(error, value);
						State = Phase::Failed;
						Active = false;
						Running = false;
					}

					void Begin(Operation operation, uint8_t value, Phase phase, uint32_t now)
					{
						State = phase;
						OperationSince = now;
						Active = true;
						if (!Bus.Begin(operation, value, now)) TransportFailure();
					}

					void TransportFailure()
					{
						Fail(Bus.GetError() == BusError::NoPresence ? Error::NoPresence : Error::Transport,
							static_cast<uint8_t>(Bus.GetError()));
					}

					bool Validate()
					{
						uint8_t crc = 0;
						for (uint8_t i = 0; i < 8; ++i)
						{
							uint8_t value = Scratchpad[i];
							for (uint8_t bit = 0; bit < 8; ++bit)
							{
								const uint8_t mix = (crc ^ value) & 1;
								crc >>= 1;
								if (mix) crc ^= 0x8c;
								value >>= 1;
							}
						}
						if (crc != Scratchpad[8])
						{
							Fail(Error::Checksum);
							return false;
						}

						if ((Scratchpad[4] & 0x9f) != 0x1f)
						{
							Fail(Error::InvalidReading); return false;
						}

						uint16_t encoded = static_cast<uint16_t>(Scratchpad[0]) | (static_cast<uint16_t>(Scratchpad[1]) << 8);

						const uint8_t undefinedBits = 3 - ((Scratchpad[4] >> 5) & 3);
						encoded &= static_cast<uint16_t>(~((1U << undefinedBits) - 1U));

						const int32_t value = (encoded & 0x8000) ? static_cast<int32_t>(encoded) - 65536L : encoded;

						if (value < -55 * 16 || value > 125 * 16)
						{
							Fail(Error::InvalidReading); return false;
						}

						Sample = static_cast<int16_t>(value);

						return true;
					}

				public:
					static constexpr uint16_t ConversionMillis = 750;
					static constexpr uint16_t ConversionTimeoutMillis = 1000;
					static constexpr uint32_t OperationTimeoutMicros = 25000;

					using DataTypes = Components::DataSource::Variadic::VariadicDataTypeList<Inertia::Model::timestamped_temperature_t>;

					Inertia::Model::ILogListener* LogListener = nullptr;

					uint8_t InstanceId = 0;

					explicit Driver(BusType& bus, uint32_t periodMillis = 3000)
						: Bus(bus)
						, PeriodMillis(periodMillis) {}

					bool Start() final
					{
						if (Running) return true;

						if (PeriodMillis < ConversionTimeoutMillis || PeriodMillis > 0x7fffffffUL)
						{
							Fail(Error::InvalidConfiguration); return false;
						}

						if (State == Phase::Failed)
						{
							State = Phase::Idle;
						}

						Running = true;

						return true;
					}

					void Step() final
					{
						if (!Running)
							return;

						const uint32_t now = millis();
						if (State == Phase::Idle || (State == Phase::Complete && static_cast<uint32_t>(now - LastStartMillis) >= PeriodMillis))
						{
							LastStartMillis = now;
							BeginConversion(micros());
						}

						Step(now, micros());
					}

					bool GetData(Inertia::Model::timestamped_temperature_t& out) final
					{
						if (State != Phase::Complete) return false;
						// Convert to centi-Kelvin, rounding to nearest with half steps upward.
						out.temperature = static_cast<uint16_t>((static_cast<int32_t>(Sample) * 25 + 109260 + 2) / 4);
						out.timestamp = SampleMicros;
						return true;
					}

					Error GetError() const
					{
						return LastError;
					}

					Status GetStatus() const
					{
						if (State == Phase::Idle) return Status::Idle;
						if (State == Phase::Complete) return Status::Complete;
						if (State == Phase::Failed) return Status::Failed;
						return Status::Pending;
					}

					bool BeginConversion(uint32_t nowMicros)
					{
						if (GetStatus() == Status::Pending)
						{
							SetError(Error::Busy); return false;
						}

						LastError = Error::None;
						Index = 0;
						Begin(Operation::Reset, 0, Phase::Reset, nowMicros);

						return State != Phase::Failed;
					}

					void Stop() final
					{
						Running = false;
						if (GetStatus() == Status::Pending)
						{
							if (Active) Bus.Cancel();
							Fail(Error::Cancelled);
						}
						else
						{
							State = Phase::Idle;
							LastError = Error::None;
						}
					}

					bool Read(int16_t& raw) const
					{
						if (State != Phase::Complete) return false;
						raw = Sample;

						return true;
					}

					void Step(uint32_t nowMillis, uint32_t nowMicros)
					{
						if (GetStatus() != Status::Pending)
							return;

						if ((State == Phase::Wait || State == Phase::Ready)
							&& static_cast<uint32_t>(nowMillis - ConversionSince) >= ConversionTimeoutMillis)
						{
							if (Active) Bus.Cancel();
							Fail(Error::Timeout);
							return;
						}

						if (State == Phase::Wait)
						{
							if (static_cast<uint32_t>(nowMillis - ConversionSince) < ConversionMillis) return;
							Begin(Operation::ReadBit, 0, Phase::Ready, nowMicros);
							return;
						}

						Bus.Step(nowMicros);

						if (Bus.GetStatus() == Status::Failed)
						{
							TransportFailure(); return;
						}

						if (Bus.GetStatus() != Status::Complete)
						{
							if (static_cast<uint32_t>(nowMicros - OperationSince) >= OperationTimeoutMicros)
							{
								Bus.Cancel(); Fail(Error::Timeout);
							}
							return;
						}

						Active = false;
						switch (State)
						{
						case Phase::Reset:
							Begin(Operation::WriteByte, 0xcc, Phase::SelectConvert, nowMicros);
							break;
						case Phase::SelectConvert:
							Begin(Operation::WriteByte, 0x44, Phase::Convert, nowMicros);
							break;
						case Phase::Convert:
							ConversionSince = nowMillis;
							State = Phase::Wait;
							break;
						case Phase::Ready:
							if (Bus.GetResult())
							{
								Begin(Operation::Reset, 0, Phase::ReadReset, nowMicros);
							}
							else
							{
								State = Phase::Wait;
							}
							break;
						case Phase::ReadReset:
							Begin(Operation::WriteByte, 0xcc, Phase::SelectRead, nowMicros);
							break;
						case Phase::SelectRead:
							Begin(Operation::WriteByte, 0xbe, Phase::ReadCommand, nowMicros);
							break;
						case Phase::ReadCommand:
							Begin(Operation::ReadByte, 0, Phase::Scratchpad, nowMicros);
							break;
						case Phase::Scratchpad:
							Scratchpad[Index++] = Bus.GetResult();
							if (Index < 9)
							{
								Begin(Operation::ReadByte, 0, Phase::Scratchpad, nowMicros);
							}
							else if (Validate())
							{
								SampleMicros = nowMicros;
								State = Phase::Complete;
								SetError(Error::None);
							}
							break;
						default: break;
						}
					}
				};
			}
		}
	}
}

#endif
