#ifndef _INERTIA_COMPONENTS_COMPACT_FIELD_STREAM_DOCUMENTS_ERROR_REPORT_h_
#define _INERTIA_COMPONENTS_COMPACT_FIELD_STREAM_DOCUMENTS_ERROR_REPORT_h_

#include <stddef.h>
#include <stdint.h>
#include "../Schema.h"

namespace Inertia
{
	namespace Components
	{
		namespace CompactFieldStream
		{
			namespace Documents
			{
				/**
				 * High-level boot/startup error categories carried in `Error { Boot { Code } }`.
				 * Values are wire-stable; append new entries before `EnumCount`.
				 */
				enum class BootErrorEnum : uint8_t
				{
					None = 0,

					// Generic & system-level boot faults
					Unknown = 1,
					OutOfMemory = 2,
					StackOverflow = 3,
					AssertionFailed = 4,
					HardFault = 5,
					FirmwareIntegrityFailed = 6,
					IncompatibleHardware = 7,
					IncompatibleFirmware = 8,

					// Power & clock bring-up
					PowerRailFault = 9,
					ClockInitFailed = 10,
					ClockFault = 11,

					// Storage, configuration & persistence
					StorageInitFailed = 12,
					StorageCorrupt = 13,
					ConfigInvalid = 14,
					CalibrationInvalid = 15,
					OdometryFailed = 16,

					// Buses, peripherals & I/O
					BusInitFailed = 17,
					SensorInitFailed = 18,
					ActuatorInitFailed = 19,
					CommsInitFailed = 20,
					PeripheralInitFailed = 21,

					// Safety, thermal & self-test
					SelfTestFailed = 22,
					ThermalFault = 23,
					SafetyInterlockFault = 24,
					BootTimeout = 25,

					EnumCount
				};

				/**
				 * Hardware/system MCU reset causes carried in `Error { Reset { Code } }`.
				 * Values are wire-stable; append new entries before `EnumCount`.
				 */
				enum class ResetCauseEnum : uint8_t
				{
					Unknown = 0,

					// Power & pin resets
					PowerOn = 1,
					ExternalPin = 2,
					BrownOut = 3,
					PowerGlitch = 4,

					// Watchdog resets
					Watchdog = 5,
					WindowWatchdog = 6,
					TaskWatchdog = 7,
					InterruptWatchdog = 8,

					// Software & fault resets
					Software = 9,
					Panic = 10,
					CpuLockup = 11,
					StackOverflow = 12,
					MemoryFault = 13,

					// Clock, thermal & debug/bootloader resets
					ClockFailure = 14,
					ThermalShutdown = 15,
					LowPowerWake = 16,
					Debugger = 17,
					Bootloader = 18,

					EnumCount
				};

				/**
				 * Transport-agnostic CompactFieldStream (CFS) v1 Error Report builder.
				 *
				 * Schema v1 (Id.Code = 0x9284FC9C, CRC32("InertiaError")):
				 * - Id       { Code, Version = 1 }                          (required)
				 * - Device   { Code }                                       (optional, omitted if 0)
				 * - Firmware { VersionMajor, VersionMinor, VersionPatch }   (optional, omitted if 0.0.0)
				 * - Error    { Boot { Code }?, Reset { Code }?, ... }       (optional; extensible inside Error)
				 * - Log      { LogEntries = LogEntryStruct[0..31] }         (required; 0 entries valid when Error is present)
				 * - ...      optional consumer fields at report root
				 *
				 * Extension points (reusing `CompactFieldStream::Schema::Fields`):
				 * - `ErrorReport::Extended<ReportExtra, Members...>`        (adds fields at report root)
				 * - `ErrorReport::ExtendedError<ErrorExtra, Members...>`    (adds fields inside `Error { ... }`)
				 * - `ErrorReport::Compose<ErrorSection, ReportSection>`     (adds fields to both)
				 */
				struct ErrorReport
				{
					static constexpr uint32_t DocumentId = 0x9284FC9CUL; // CRC32("InertiaError")
					static constexpr uint16_t SchemaVersion = 1;
					static constexpr size_t MaxEntries = Encoder::MaxLogEntriesPerField;

					struct FirmwareVersionStruct
					{
						uint16_t Major;
						uint16_t Minor;
						uint16_t Patch;

						constexpr FirmwareVersionStruct(uint16_t major = 0, uint16_t minor = 0, uint16_t patch = 0)
							: Major(major), Minor(minor), Patch(patch)
						{
						}

						constexpr bool IsEmpty() const
						{
							return Major == 0 && Minor == 0 && Patch == 0;
						}
					};

					struct ErrorInfoStruct
					{
						BootErrorEnum Boot;
						ResetCauseEnum Reset;

						constexpr ErrorInfoStruct(
							BootErrorEnum boot = BootErrorEnum::None,
							ResetCauseEnum reset = ResetCauseEnum::Unknown)
							: Boot(boot), Reset(reset)
						{
						}

						constexpr bool IsEmpty() const
						{
							return Boot == BootErrorEnum::None && Reset == ResetCauseEnum::Unknown;
						}
					};

					template<typename ExtraType, typename... ExtraMembers>
					struct Section
					{
						using ValueType = ExtraType;
						using Fields = Schema::Fields<ExtraMembers...>;
						static constexpr bool HasFields = sizeof...(ExtraMembers) > 0;

						static bool WriteThunk(Encoder& encoder, const void* context)
						{
							return Fields::Write(encoder, *static_cast<const ExtraType*>(context)).IsSuccess();
						}
					};

					using WriterCallback = bool (*)(Encoder&, const void*);

					static bool WriteBase(
						Encoder& encoder,
						const Log::LogEntryStruct* entries,
						size_t entryCount,
						uint32_t deviceId = 0,
						const FirmwareVersionStruct& firmware = FirmwareVersionStruct{},
						const ErrorInfoStruct& error = ErrorInfoStruct{},
						WriterCallback errorWriter = nullptr,
						const void* errorContext = nullptr)
					{
						const bool hasErrorBlock = !error.IsEmpty() || errorWriter != nullptr;
						if (entryCount == 0 && !hasErrorBlock) return false;
						if (entryCount > MaxEntries) return false;
						if (entries == nullptr && entryCount != 0) return false;

						if (encoder.WriteVersion(1) != ResultEnum::Success) return false;

						if (encoder.BeginStructure(Vocabulary::ConceptEnum::Id) != ResultEnum::Success) return false;
						if (encoder.WriteUnsigned(Vocabulary::NumericEnum::Code, DocumentId) != ResultEnum::Success) return false;
						if (encoder.WriteUnsigned(Vocabulary::NumericEnum::Version, SchemaVersion) != ResultEnum::Success) return false;
						if (encoder.EndStructure() != ResultEnum::Success) return false;

						if (deviceId != 0)
						{
							if (encoder.BeginStructure(Vocabulary::ConceptEnum::Device) != ResultEnum::Success) return false;
							if (encoder.WriteUnsigned(Vocabulary::NumericEnum::Code, deviceId) != ResultEnum::Success) return false;
							if (encoder.EndStructure() != ResultEnum::Success) return false;
						}

						if (!firmware.IsEmpty())
						{
							if (encoder.BeginStructure(Vocabulary::ConceptEnum::Firmware) != ResultEnum::Success) return false;
							if (encoder.WriteUnsigned(Vocabulary::NumericEnum::VersionMajor, firmware.Major) != ResultEnum::Success) return false;
							if (encoder.WriteUnsigned(Vocabulary::NumericEnum::VersionMinor, firmware.Minor) != ResultEnum::Success) return false;
							if (encoder.WriteUnsigned(Vocabulary::NumericEnum::VersionPatch, firmware.Patch) != ResultEnum::Success) return false;
							if (encoder.EndStructure() != ResultEnum::Success) return false;
						}

						if (hasErrorBlock)
						{
							if (encoder.BeginStructure(Vocabulary::ConceptEnum::Error) != ResultEnum::Success) return false;
							if (error.Boot != BootErrorEnum::None)
							{
								if (encoder.BeginStructure(Vocabulary::ConceptEnum::Boot) != ResultEnum::Success) return false;
								if (encoder.WriteUnsigned(Vocabulary::NumericEnum::Code, static_cast<uint8_t>(error.Boot)) != ResultEnum::Success) return false;
								if (encoder.EndStructure() != ResultEnum::Success) return false;
							}
							if (error.Reset != ResetCauseEnum::Unknown)
							{
								if (encoder.BeginStructure(Vocabulary::ConceptEnum::Reset) != ResultEnum::Success) return false;
								if (encoder.WriteUnsigned(Vocabulary::NumericEnum::Code, static_cast<uint8_t>(error.Reset)) != ResultEnum::Success) return false;
								if (encoder.EndStructure() != ResultEnum::Success) return false;
							}
							if (errorWriter != nullptr && !errorWriter(encoder, errorContext)) return false;
							if (encoder.EndStructure() != ResultEnum::Success) return false;
						}

						if (encoder.BeginStructure(Vocabulary::ConceptEnum::Log) != ResultEnum::Success) return false;
						if (encoder.WriteLogEntries(entries, entryCount) != ResultEnum::Success) return false;
						return encoder.EndStructure() == ResultEnum::Success;
					}

#if defined(ARDUINO_ARCH_AVR)
					__attribute__((noinline))
#endif
					static bool BuildCustom(
						uint8_t* buffer,
						size_t capacity,
						size_t& outSize,
						const Log::LogEntryStruct* entries,
						size_t entryCount,
						uint32_t deviceId,
						const FirmwareVersionStruct& firmware,
						const ErrorInfoStruct& error,
						WriterCallback errorWriter,
						const void* errorContext,
						WriterCallback reportWriter,
						const void* reportContext)
					{
						outSize = 0;
						Encoder encoder(buffer, capacity);
						if (!WriteBase(encoder, entries, entryCount, deviceId, firmware, error, errorWriter, errorContext))
						{
							return false;
						}
						if (reportWriter != nullptr && !reportWriter(encoder, reportContext)) return false;
						if (encoder.Finish() != ResultEnum::Success) return false;
						outSize = encoder.GetSize();
						return true;
					}

					static bool Build(
						uint8_t* buffer,
						size_t capacity,
						size_t& outSize,
						const Log::LogEntryStruct* entries,
						size_t entryCount,
						uint32_t deviceId = 0,
						const FirmwareVersionStruct& firmware = FirmwareVersionStruct{},
						const ErrorInfoStruct& error = ErrorInfoStruct{})
					{
						return BuildCustom(buffer, capacity, outSize, entries, entryCount, deviceId, firmware, error, nullptr, nullptr, nullptr, nullptr);
					}

					static bool Build(
						uint8_t* buffer,
						size_t capacity,
						size_t& outSize,
						const Log::LogEntryStruct& entry,
						uint32_t deviceId = 0,
						const FirmwareVersionStruct& firmware = FirmwareVersionStruct{},
						const ErrorInfoStruct& error = ErrorInfoStruct{})
					{
						return Build(buffer, capacity, outSize, &entry, 1, deviceId, firmware, error);
					}

					static bool Build(
						uint8_t* buffer,
						size_t capacity,
						size_t& outSize,
						const ErrorInfoStruct& error,
						uint32_t deviceId = 0,
						const FirmwareVersionStruct& firmware = FirmwareVersionStruct{})
					{
						return Build(buffer, capacity, outSize, nullptr, 0, deviceId, firmware, error);
					}

					template<typename ErrorSection, typename ReportSection>
					struct Compose
					{
						using ErrorFields = typename ErrorSection::Fields;
						using ReportFields = typename ReportSection::Fields;

						static bool Build(
							uint8_t* buffer,
							size_t capacity,
							size_t& outSize,
							const Log::LogEntryStruct* entries,
							size_t entryCount,
							const typename ErrorSection::ValueType& errorExtra,
							const typename ReportSection::ValueType& reportExtra,
							uint32_t deviceId = 0,
							const FirmwareVersionStruct& firmware = FirmwareVersionStruct{},
							const ErrorInfoStruct& error = ErrorInfoStruct{})
						{
							return BuildCustom(
								buffer, capacity, outSize, entries, entryCount, deviceId, firmware, error,
								ErrorSection::HasFields ? &ErrorSection::WriteThunk : nullptr,
								&errorExtra,
								ReportSection::HasFields ? &ReportSection::WriteThunk : nullptr,
								&reportExtra);
						}

						static bool Build(
							uint8_t* buffer,
							size_t capacity,
							size_t& outSize,
							const Log::LogEntryStruct& entry,
							const typename ErrorSection::ValueType& errorExtra,
							const typename ReportSection::ValueType& reportExtra,
							uint32_t deviceId = 0,
							const FirmwareVersionStruct& firmware = FirmwareVersionStruct{},
							const ErrorInfoStruct& error = ErrorInfoStruct{})
						{
							return Build(buffer, capacity, outSize, &entry, 1, errorExtra, reportExtra, deviceId, firmware, error);
						}

						static bool Build(
							uint8_t* buffer,
							size_t capacity,
							size_t& outSize,
							const typename ErrorSection::ValueType& errorExtra,
							const typename ReportSection::ValueType& reportExtra,
							uint32_t deviceId = 0,
							const FirmwareVersionStruct& firmware = FirmwareVersionStruct{},
							const ErrorInfoStruct& error = ErrorInfoStruct{})
						{
							return Build(buffer, capacity, outSize, nullptr, 0, errorExtra, reportExtra, deviceId, firmware, error);
						}
					};

					template<typename ExtraType, typename... ExtraMembers>
					struct Extended
					{
						using ReportSection = Section<ExtraType, ExtraMembers...>;
						using ExtraFields = typename ReportSection::Fields;

						static bool Build(
							uint8_t* buffer,
							size_t capacity,
							size_t& outSize,
							const Log::LogEntryStruct* entries,
							size_t entryCount,
							const ExtraType& extra,
							uint32_t deviceId = 0,
							const FirmwareVersionStruct& firmware = FirmwareVersionStruct{},
							const ErrorInfoStruct& error = ErrorInfoStruct{})
						{
							return BuildCustom(
								buffer, capacity, outSize, entries, entryCount, deviceId, firmware, error,
								nullptr, nullptr,
								ReportSection::HasFields ? &ReportSection::WriteThunk : nullptr,
								&extra);
						}

						static bool Build(
							uint8_t* buffer,
							size_t capacity,
							size_t& outSize,
							const Log::LogEntryStruct& entry,
							const ExtraType& extra,
							uint32_t deviceId = 0,
							const FirmwareVersionStruct& firmware = FirmwareVersionStruct{},
							const ErrorInfoStruct& error = ErrorInfoStruct{})
						{
							return Build(buffer, capacity, outSize, &entry, 1, extra, deviceId, firmware, error);
						}

						static bool Build(
							uint8_t* buffer,
							size_t capacity,
							size_t& outSize,
							const ErrorInfoStruct& error,
							const ExtraType& extra,
							uint32_t deviceId = 0,
							const FirmwareVersionStruct& firmware = FirmwareVersionStruct{})
						{
							return Build(buffer, capacity, outSize, nullptr, 0, extra, deviceId, firmware, error);
						}
					};

					template<typename ErrorExtraType, typename... ErrorExtraMembers>
					struct ExtendedError
					{
						using ErrorSection = Section<ErrorExtraType, ErrorExtraMembers...>;
						using ErrorFields = typename ErrorSection::Fields;

						static bool Build(
							uint8_t* buffer,
							size_t capacity,
							size_t& outSize,
							const Log::LogEntryStruct* entries,
							size_t entryCount,
							const ErrorExtraType& errorExtra,
							uint32_t deviceId = 0,
							const FirmwareVersionStruct& firmware = FirmwareVersionStruct{},
							const ErrorInfoStruct& error = ErrorInfoStruct{})
						{
							return BuildCustom(
								buffer, capacity, outSize, entries, entryCount, deviceId, firmware, error,
								ErrorSection::HasFields ? &ErrorSection::WriteThunk : nullptr,
								&errorExtra,
								nullptr, nullptr);
						}

						static bool Build(
							uint8_t* buffer,
							size_t capacity,
							size_t& outSize,
							const Log::LogEntryStruct& entry,
							const ErrorExtraType& errorExtra,
							uint32_t deviceId = 0,
							const FirmwareVersionStruct& firmware = FirmwareVersionStruct{},
							const ErrorInfoStruct& error = ErrorInfoStruct{})
						{
							return Build(buffer, capacity, outSize, &entry, 1, errorExtra, deviceId, firmware, error);
						}

						static bool Build(
							uint8_t* buffer,
							size_t capacity,
							size_t& outSize,
							const ErrorExtraType& errorExtra,
							uint32_t deviceId = 0,
							const FirmwareVersionStruct& firmware = FirmwareVersionStruct{},
							const ErrorInfoStruct& error = ErrorInfoStruct{})
						{
							return Build(buffer, capacity, outSize, nullptr, 0, errorExtra, deviceId, firmware, error);
						}
					};
				};
			}
		}
	}
}
#endif
