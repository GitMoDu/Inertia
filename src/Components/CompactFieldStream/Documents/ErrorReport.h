#ifndef _INERTIA_COMPONENTS_COMPACT_FIELD_STREAM_DOCUMENTS_ERROR_REPORT_h_
#define _INERTIA_COMPONENTS_COMPACT_FIELD_STREAM_DOCUMENTS_ERROR_REPORT_h_

#include <stddef.h>
#include <stdint.h>
#include "../Codec.h"

namespace Inertia
{
	namespace Components
	{
		namespace CompactFieldStream
		{
			namespace Documents
			{
				/**
				 * Transport-agnostic CompactFieldStream (CFS) v1 Error Report document.
				 *
				 * Schema v1 (Id.Code = 0x9284FC9C, CRC32("InertiaError")):
				 * - Id       { Code, Version = 1 }                          (required)
				 * - Device   { Code }                                       (optional, omitted if 0)
				 * - Firmware { VersionMajor, VersionMinor, VersionPatch }   (optional, omitted if 0.0.0)
				 * - Log      { LogEntries = LogEntryStruct[1..31] }         (required)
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
						if (entries == nullptr || entryCount == 0 || entryCount > MaxEntries)
						{
							return false;
						}

						Encoder encoder(buffer, capacity);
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
						if (encoder.EndStructure() != ResultEnum::Success) return false;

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

					static bool Decode(
						const uint8_t* buffer,
						size_t length,
						Log::LogEntryStruct* outEntries,
						size_t maxEntries,
						size_t& outEntryCount,
						uint32_t* outDeviceId = nullptr,
						FirmwareVersionStruct* outFirmware = nullptr)
					{
						outEntryCount = 0;
						if (outDeviceId != nullptr) *outDeviceId = 0;
						if (outFirmware != nullptr) *outFirmware = FirmwareVersionStruct{};
						if (buffer == nullptr || length == 0 || outEntries == nullptr || maxEntries == 0)
						{
							return false;
						}

						Decoder decoder(buffer, length);
						uint64_t streamVersion = 0;
						if (decoder.ReadVersion(streamVersion) != ResultEnum::Success || streamVersion != 1)
						{
							return false;
						}

						bool hasValidId = false;
						bool hasEntries = false;

						EntryStruct entry{};
						while (true)
						{
							const ResultEnum nextResult = decoder.Next(entry);
							if (nextResult == ResultEnum::End)
							{
								return hasValidId && hasEntries;
							}
							if (nextResult != ResultEnum::Success) return false;

							if (entry.Type == EntryTypeEnum::Meta
								&& entry.Code == static_cast<uint8_t>(MetaEnum::StructureBeginId))
							{
								if (entry.Parameter == static_cast<uint64_t>(Vocabulary::ConceptEnum::Id))
								{
									uint64_t docId = 0;
									uint64_t schemaVersion = 0;
									bool hasDocId = false;
									bool hasSchemaVersion = false;
									if (!DecodeIdStructure(decoder, docId, hasDocId, schemaVersion, hasSchemaVersion))
									{
										return false;
									}
									if (!hasDocId || !hasSchemaVersion
										|| docId != DocumentId || schemaVersion != SchemaVersion)
									{
										return false;
									}
									hasValidId = true;
								}
								else if (entry.Parameter == static_cast<uint64_t>(Vocabulary::ConceptEnum::Device))
								{
									if (!DecodeDeviceStructure(decoder, outDeviceId))
									{
										return false;
									}
								}
								else if (entry.Parameter == static_cast<uint64_t>(Vocabulary::ConceptEnum::Firmware))
								{
									if (!DecodeFirmwareStructure(decoder, outFirmware))
									{
										return false;
									}
								}
								else if (entry.Parameter == static_cast<uint64_t>(Vocabulary::ConceptEnum::Log))
								{
									if (!DecodeLogStructure(decoder, outEntries, maxEntries, outEntryCount, hasEntries))
									{
										return false;
									}
								}
								else
								{
									if (!SkipStructure(decoder)) return false;
								}
							}
							else if (entry.Type == EntryTypeEnum::Meta
								&& entry.Code == static_cast<uint8_t>(MetaEnum::StructureBegin))
							{
								if (!SkipStructure(decoder)) return false;
							}
						}
					}

				private:
					static bool SkipStructure(Decoder& decoder)
					{
						size_t depth = 1;
						EntryStruct entry{};
						while (depth > 0)
						{
							if (decoder.Next(entry) != ResultEnum::Success) return false;
							if (entry.Type == EntryTypeEnum::Meta)
							{
								if (entry.Code == static_cast<uint8_t>(MetaEnum::StructureBegin)
									|| entry.Code == static_cast<uint8_t>(MetaEnum::StructureBeginId))
								{
									++depth;
								}
								else if (entry.Code == static_cast<uint8_t>(MetaEnum::StructureEnd))
								{
									--depth;
								}
							}
						}
						return true;
					}

					static bool DecodeIdStructure(
						Decoder& decoder,
						uint64_t& outDocId,
						bool& outHasDocId,
						uint64_t& outSchemaVersion,
						bool& outHasSchemaVersion)
					{
						EntryStruct entry{};
						while (true)
						{
							if (decoder.Next(entry) != ResultEnum::Success) return false;
							if (entry.Type == EntryTypeEnum::Meta)
							{
								if (entry.Code == static_cast<uint8_t>(MetaEnum::StructureEnd)) return true;
								if (entry.Code == static_cast<uint8_t>(MetaEnum::StructureSeparator)) return false;
								if (entry.Code == static_cast<uint8_t>(MetaEnum::StructureBegin)
									|| entry.Code == static_cast<uint8_t>(MetaEnum::StructureBeginId))
								{
									if (!SkipStructure(decoder)) return false;
								}
								continue;
							}
							if (entry.Type == EntryTypeEnum::Numeric)
							{
								if (entry.Code == static_cast<uint8_t>(Vocabulary::NumericEnum::Code))
								{
									if (Decoder::ReadUnsigned(entry, outDocId) != ResultEnum::Success) return false;
									outHasDocId = true;
								}
								else if (entry.Code == static_cast<uint8_t>(Vocabulary::NumericEnum::Version))
								{
									if (Decoder::ReadUnsigned(entry, outSchemaVersion) != ResultEnum::Success) return false;
									outHasSchemaVersion = true;
								}
							}
						}
					}

					static bool DecodeDeviceStructure(
						Decoder& decoder,
						uint32_t* outDeviceId)
					{
						EntryStruct entry{};
						while (true)
						{
							if (decoder.Next(entry) != ResultEnum::Success) return false;
							if (entry.Type == EntryTypeEnum::Meta)
							{
								if (entry.Code == static_cast<uint8_t>(MetaEnum::StructureEnd)) return true;
								if (entry.Code == static_cast<uint8_t>(MetaEnum::StructureSeparator)) return false;
								if (entry.Code == static_cast<uint8_t>(MetaEnum::StructureBegin)
									|| entry.Code == static_cast<uint8_t>(MetaEnum::StructureBeginId))
								{
									if (!SkipStructure(decoder)) return false;
								}
								continue;
							}
							if (entry.Type == EntryTypeEnum::Numeric
								&& entry.Code == static_cast<uint8_t>(Vocabulary::NumericEnum::Code))
							{
								uint64_t id = 0;
								if (Decoder::ReadUnsigned(entry, id) != ResultEnum::Success || id > UINT32_MAX)
								{
									return false;
								}
								if (outDeviceId != nullptr) *outDeviceId = static_cast<uint32_t>(id);
							}
						}
					}

					static bool DecodeFirmwareStructure(
						Decoder& decoder,
						FirmwareVersionStruct* outFirmware)
					{
						EntryStruct entry{};
						while (true)
						{
							if (decoder.Next(entry) != ResultEnum::Success) return false;
							if (entry.Type == EntryTypeEnum::Meta)
							{
								if (entry.Code == static_cast<uint8_t>(MetaEnum::StructureEnd)) return true;
								if (entry.Code == static_cast<uint8_t>(MetaEnum::StructureSeparator)) return false;
								if (entry.Code == static_cast<uint8_t>(MetaEnum::StructureBegin)
									|| entry.Code == static_cast<uint8_t>(MetaEnum::StructureBeginId))
								{
									if (!SkipStructure(decoder)) return false;
								}
								continue;
							}
							if (entry.Type == EntryTypeEnum::Numeric)
							{
								uint64_t part = 0;
								if (entry.Code == static_cast<uint8_t>(Vocabulary::NumericEnum::VersionMajor))
								{
									if (Decoder::ReadUnsigned(entry, part) != ResultEnum::Success || part > UINT16_MAX) return false;
									if (outFirmware != nullptr) outFirmware->Major = static_cast<uint16_t>(part);
								}
								else if (entry.Code == static_cast<uint8_t>(Vocabulary::NumericEnum::VersionMinor))
								{
									if (Decoder::ReadUnsigned(entry, part) != ResultEnum::Success || part > UINT16_MAX) return false;
									if (outFirmware != nullptr) outFirmware->Minor = static_cast<uint16_t>(part);
								}
								else if (entry.Code == static_cast<uint8_t>(Vocabulary::NumericEnum::VersionPatch))
								{
									if (Decoder::ReadUnsigned(entry, part) != ResultEnum::Success || part > UINT16_MAX) return false;
									if (outFirmware != nullptr) outFirmware->Patch = static_cast<uint16_t>(part);
								}
							}
						}
					}

					static bool DecodeLogStructure(
						Decoder& decoder,
						Log::LogEntryStruct* outEntries,
						size_t maxEntries,
						size_t& outEntryCount,
						bool& outHasEntries)
					{
						EntryStruct entry{};
						while (true)
						{
							if (decoder.Next(entry) != ResultEnum::Success) return false;
							if (entry.Type == EntryTypeEnum::Meta)
							{
								if (entry.Code == static_cast<uint8_t>(MetaEnum::StructureEnd)) return true;
								if (entry.Code == static_cast<uint8_t>(MetaEnum::StructureSeparator)) return false;
								if (entry.Code == static_cast<uint8_t>(MetaEnum::StructureBegin)
									|| entry.Code == static_cast<uint8_t>(MetaEnum::StructureBeginId))
								{
									if (!SkipStructure(decoder)) return false;
								}
								continue;
							}
							if (entry.Type == EntryTypeEnum::Bytes
								&& entry.Code == static_cast<uint8_t>(Vocabulary::NumericEnum::LogEntries))
							{
								size_t fieldCount = 0;
								if (Decoder::ReadLogEntryCount(entry, fieldCount) != ResultEnum::Success
									|| fieldCount == 0
									|| fieldCount > maxEntries - outEntryCount)
								{
									return false;
								}
								for (size_t i = 0; i < fieldCount; ++i)
								{
									if (Decoder::ReadLogEntry(entry, i, outEntries[outEntryCount]) != ResultEnum::Success)
									{
										return false;
									}
									++outEntryCount;
								}
								outHasEntries = true;
							}
						}
					}
				};
			}
		}
	}
}
#endif
