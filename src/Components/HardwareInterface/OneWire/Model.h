#ifndef _INERTIA_COMPONENTS_HARDWARE_INTERFACE_ONE_WIRE_MODEL_h
#define _INERTIA_COMPONENTS_HARDWARE_INTERFACE_ONE_WIRE_MODEL_h

#include <stdint.h>
#include "../../Log/Model.h"

namespace Inertia
{
	namespace Components
	{
		namespace HardwareInterface
		{
			namespace OneWire
			{
				static constexpr uint32_t LOG_TAG = 1099550834;

				enum class Operation : uint8_t 
				{
					Reset, 
					WriteByte,
					ReadByte, 
					ReadBit, 
					WriteBit 
				};
				
				enum class Status : uint8_t 
				{
					Idle, Pending, Complete, Failed
				};
			
				enum class Error : uint8_t
				{
					None, NotStarted, InvalidPin, NoPresence, StuckLow,
					Busy, Timeout, UnexpectedEcho, InvalidOperation, Cancelled
				};

				// Log Code is Error for UART, or 16 + Error for bitbang; Value is Operation.
				class Diagnostics
				{
					uint8_t ReportedCode = 0xff;
					uint8_t ReportedValue = 0xff;

				public:
					Inertia::Model::ILogListener* LogListener = nullptr;
					uint8_t InstanceId = 0;
					
					void Report(Error error, Operation operation, bool bitBang)
					{
						if (error == Error::None)
						{
							ReportedCode = ReportedValue = 0xff;
							return; 
						}
						
						const uint8_t code = static_cast<uint8_t>(error) + (bitBang ? 16 : 0);
						const uint8_t value = static_cast<uint8_t>(operation);
						
						if (LogListener != nullptr && (ReportedCode != code || ReportedValue != value))
						{
							LogListener->OnLog(Inertia::Model::LogEntryStruct{
								LOG_TAG, InstanceId, error == Error::Cancelled ? Inertia::Model::LogTypeEnum::Info : Inertia::Model::LogTypeEnum::Error,
								code, value });
							ReportedCode = code;
							ReportedValue = value;
						}
					}
				};

				// Adapts checked synchronous primitives without concealing their blocking cost.
				template<typename BusType>
				class SynchronousAdapter
				{
					BusType& Bus;
					Status State = Status::Idle;
					Error LastError = Error::None;
					uint8_t Result = 0;

				public:
					explicit SynchronousAdapter(BusType& bus) : Bus(bus) {}
					
					Status GetStatus() const { return State; }
					
					Error GetError() const { return LastError; }
					
					uint8_t GetResult() const { return Result; }
					
					void Step(uint32_t) {}

					void Cancel() 
					{
						State = Status::Failed;
						LastError = Error::Cancelled;
					}

					bool Begin(Operation operation, uint8_t value, uint32_t)
					{
						bool success = false;
						Result = 0;
						switch (operation)
						{
						case Operation::Reset:
							success = Bus.Reset();
							break;
						case Operation::WriteByte:
							success = Bus.Write(value);
							break;
						case Operation::ReadByte:
							success = Bus.Read(Result);
							break;
						case Operation::ReadBit:
							success = Bus.ReadBit(Result);
							break;
						case Operation::WriteBit:
							success = Bus.WriteBit(value);
							break;
						default:
							State = Status::Failed; LastError = Error::InvalidOperation; return false;
						}

						State = success ? Status::Complete : Status::Failed;
						LastError = success ? Error::None : Bus.GetError();

						return success;
					}
				};
			}
		}
	}
}
#endif
