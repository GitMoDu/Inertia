#ifndef _INERTIA_DRIVERS_HARDWARE_INTERFACE_ONE_WIRE_UART_DRIVER_h
#define _INERTIA_DRIVERS_HARDWARE_INTERFACE_ONE_WIRE_UART_DRIVER_h

#include "../../../Components/HardwareInterface/OneWire/Model.h"

namespace Inertia
{
	namespace Drivers
	{
		namespace HardwareInterface
		{
			namespace OneWire
			{
				namespace Timing
				{
					struct Standard
					{
						static constexpr uint32_t ResetBaud = 9600;
						static constexpr uint32_t DataBaud = 115200;
						static constexpr uint32_t ResetGuardMicros = 209;
						static constexpr uint32_t DataGuardMicros = 18;
					};
					struct Avr16MHz : Standard {};
					struct Avr8MHz : Standard
					{
						// Two actual UART bit periods plus one 8-us micros() tick.
						static constexpr uint32_t ResetGuardMicros = 217;
						static constexpr uint32_t DataGuardMicros = 26;
					};
#if defined(ARDUINO_ARCH_AVR) && F_CPU == 8000000UL
					using Default = Avr8MHz;
#elif defined(ARDUINO_ARCH_AVR) && F_CPU == 16000000UL
					using Default = Avr16MHz;
#else
					using Default = Standard;
#endif
				}

				// Dedicated serial port, one frame in flight; RX echo plus software stop-bit blanking.
				template<typename SerialType, typename TimingType = Timing::Default>
				class UartDriver : public Components::Lifecycle::ILifecycleDriver,
					public Components::HardwareInterface::OneWire::Diagnostics
				{
					using Operation = Components::HardwareInterface::OneWire::Operation;
					using Status = Components::HardwareInterface::OneWire::Status;
					using Error = Components::HardwareInterface::OneWire::Error;
					SerialType& Serial;
					Status State = Status::Idle;
					Error LastError = Error::NotStarted;
					Operation Current = Operation::Reset;
					uint32_t Since = 0;
					uint32_t BlankSince = 0;
					uint32_t Baud = 0;
					bool Recovering = true;
					uint8_t Value = 0;
					uint8_t Result = 0;
					uint8_t Index = 0;
					uint8_t Echo = 0;
					bool Started = false;
					bool Sent = false;
					bool Received = false;

					void SetError(Error error) { LastError = error; Report(error, Current, false); }
					void Fail(Error error) { SetError(error); State = Status::Failed; }
					void SetBaud(uint32_t baud)
					{
						if (Baud == baud) return;
						Serial.begin(baud);
						Baud = baud;
					}
					uint8_t Symbol() const
					{
						if (Current == Operation::Reset) return 0xf0;
						if (Current == Operation::WriteByte) return (Value & (1U << Index)) ? 0xff : 0;
						if (Current == Operation::WriteBit) return Value ? 0xff : 0;
						return 0xff;
					}

				public:
					static constexpr uint32_t TimeoutMicros = 20000;
					static constexpr uint32_t RecoveryMicros = 2000;
					explicit UartDriver(SerialType& serial) : Serial(serial) {}
					Status GetStatus() const { return State; }
					Error GetError() const { return LastError; }
					uint8_t GetResult() const { return Result; }

					bool Start() final
					{
						if (Started) return true;
						if (Baud == 0) SetBaud(TimingType::DataBaud);
						Started = true;
						State = Status::Idle;
						LastError = Error::None;
						return true;
					}

					void Stop() final
					{
						Started = false;
						State = Status::Idle;
						LastError = Error::NotStarted;
					}

					void Cancel() { Fail(Error::Cancelled); }

					bool Begin(Operation operation, uint8_t value, uint32_t now)
					{
						if (!Started) { Fail(Error::NotStarted); return false; }
						if (State == Status::Pending) { SetError(Error::Busy); return false; }
						if (operation > Operation::WriteBit) { Fail(Error::InvalidOperation); return false; }
						Current = operation;
						Value = value;
						Result = Index = 0;
						Sent = Received = false;
						Recovering = true;
						Since = BlankSince = now;
						LastError = Error::None;
						State = Status::Pending;
						return true;
					}

					void Step(uint32_t now)
					{
						if (State != Status::Pending) return;
						if (static_cast<uint32_t>(now - Since) >= TimeoutMicros) { Fail(Error::Timeout); return; }
						if (Recovering)
						{
							if (Serial.available()) { Serial.read(); BlankSince = now; return; }
							if (static_cast<uint32_t>(now - BlankSince) < RecoveryMicros) return;
							Recovering = false;
							SetBaud(Current == Operation::Reset ? TimingType::ResetBaud : TimingType::DataBaud);
						}
						if (!Sent)
						{
							if (Serial.available()) { Fail(Error::UnexpectedEcho); return; }
							Sent = Serial.write(Symbol()) == 1;
							return;
						}
						if (!Received)
						{
							if (!Serial.available()) return;
							const int sample = Serial.read();
							if (sample < 0) return;
							Echo = static_cast<uint8_t>(sample);
							Received = true;
							BlankSince = now;
						}
						// RX may be visible before TX's stop bit ends: guard two bit periods.
						const uint32_t guard = Current == Operation::Reset ? TimingType::ResetGuardMicros : TimingType::DataGuardMicros;
						if (static_cast<uint32_t>(now - BlankSince) < guard) return;
						if (Serial.available()) { Fail(Error::UnexpectedEcho); return; }
						if (Current == Operation::Reset)
						{
							SetBaud(TimingType::DataBaud);
							if (Echo == 0) { Fail(Error::StuckLow); return; }
							if (Echo == 0xf0) { Fail(Error::NoPresence); return; }
							if ((Echo & 0x0f) != 0) { Fail(Error::UnexpectedEcho); return; }
						}
						else if (Current == Operation::WriteByte || Current == Operation::WriteBit)
						{
							if (Echo != Symbol()) { Fail(Error::UnexpectedEcho); return; }
						}
						else if (Echo == 0xff)
						{
							Result |= static_cast<uint8_t>(1U << Index);
						}
						++Index;
						const uint8_t count = (Current == Operation::ReadByte || Current == Operation::WriteByte) ? 8 : 1;
						if (Index == count) { State = Status::Complete; SetError(Error::None); }
						else { Sent = Received = false; }
					}
				};
			}
		}
	}
}
#endif
