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
				 * Transport-agnostic CompactFieldStream (CFS) v1 Error Report builder.
				 *
				 * Schema v1 (Id.Code = 0x9284FC9C, CRC32("InertiaError")):
				 * - Id       { Code, Version = 1 }                          (required)
				 * - Device   { Code }                                       (optional, omitted if 0)
				 * - Firmware { VersionMajor, VersionMinor, VersionPatch }   (optional, omitted if 0.0.0)
				 * - Log      { LogEntries = LogEntryStruct[1..31] }         (required)
				 * - ...      optional consumer fields via `ErrorReport::Extended<ExtraType, SchemaMembers...>`
				 *            or `ErrorReport::WriteBase(encoder, ...)`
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

#if defined(ARDUINO_ARCH_AVR)
					__attribute__((noinline))
#endif
					static bool WriteBase(
						Encoder& encoder,
						const Log::LogEntryStruct* entries,
						size_t entryCount,
						uint32_t deviceId = 0,
						const FirmwareVersionStruct& firmware = FirmwareVersionStruct{})
					{
						if (entries == nullptr || entryCount == 0 || entryCount > MaxEntries)
						{
							return false;
						}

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

						if (encoder.BeginStructure(Vocabulary::ConceptEnum::Log) != ResultEnum::Success) return false;
						if (encoder.WriteLogEntries(entries, entryCount) != ResultEnum::Success) return false;
						return encoder.EndStructure() == ResultEnum::Success;
					}

					static bool Build(
						uint8_t* buffer,
						size_t capacity,
						size_t& outSize,
						const Log::LogEntryStruct* entries,
						size_t entryCount,
						uint32_t deviceId = 0,
						const FirmwareVersionStruct& firmware = FirmwareVersionStruct{})
					{
						outSize = 0;
						Encoder encoder(buffer, capacity);
						if (!WriteBase(encoder, entries, entryCount, deviceId, firmware)) return false;
						if (encoder.Finish() != ResultEnum::Success) return false;
						outSize = encoder.GetSize();
						return true;
					}

					static bool Build(
						uint8_t* buffer,
						size_t capacity,
						size_t& outSize,
						const Log::LogEntryStruct& entry,
						uint32_t deviceId = 0,
						const FirmwareVersionStruct& firmware = FirmwareVersionStruct{})
					{
						return Build(buffer, capacity, outSize, &entry, 1, deviceId, firmware);
					}

					template<typename ExtraType, typename... ExtraMembers>
					struct Extended
					{
						using ExtraFields = Schema::Fields<ExtraMembers...>;

						static bool Build(
							uint8_t* buffer,
							size_t capacity,
							size_t& outSize,
							const Log::LogEntryStruct* entries,
							size_t entryCount,
							const ExtraType& extra,
							uint32_t deviceId = 0,
							const FirmwareVersionStruct& firmware = FirmwareVersionStruct{})
						{
							outSize = 0;
							Encoder encoder(buffer, capacity);
							if (!WriteBase(encoder, entries, entryCount, deviceId, firmware)) return false;
							if (!ExtraFields::Write(encoder, extra).IsSuccess()) return false;
							if (encoder.Finish() != ResultEnum::Success) return false;
							outSize = encoder.GetSize();
							return true;
						}

						static bool Build(
							uint8_t* buffer,
							size_t capacity,
							size_t& outSize,
							const Log::LogEntryStruct& entry,
							const ExtraType& extra,
							uint32_t deviceId = 0,
							const FirmwareVersionStruct& firmware = FirmwareVersionStruct{})
						{
							return Build(buffer, capacity, outSize, &entry, 1, extra, deviceId, firmware);
						}
					};
				};
			}
		}
	}
}
#endif
