#ifndef _INERTIA_COMPONENTS_STORAGE_EEPROM_JOURNAL_LAYOUT_h_
#define _INERTIA_COMPONENTS_STORAGE_EEPROM_JOURNAL_LAYOUT_h_

#include <stddef.h>
#include <stdint.h>
#include "../VersionedRecord/Model.h"

namespace Inertia
{
	namespace Components
	{
		namespace Storage
		{
			namespace EepromJournal
			{
				/// <summary>
				/// Compile-time geometry and wear-leveling lifetime helpers for rotating VersionedRecord EEPROM journals.
				/// </summary>
				template<size_t RecordSize, size_t ReservedEnvelopeCapacityBytes,
					uint32_t EepromCapacityBytes, uint16_t EepromBaseAddress,
					template<typename, uint16_t> class JournalTemplate>
				struct LayoutConfiguration
				{
					static constexpr size_t EnvelopeCapacityBytes = ReservedEnvelopeCapacityBytes;
					static_assert(RecordSize <= EnvelopeCapacityBytes,
						"Record schema exceeds its fixed EEPROM envelope; a physical storage migration is required.");

					using EnvelopeType = VersionedRecord::Envelope<EnvelopeCapacityBytes>;
					using JournalLayoutType = JournalTemplate<EnvelopeType, 2>;

					static constexpr size_t EnvelopeFutureMarginBytes = EnvelopeCapacityBytes - RecordSize;
					static constexpr size_t EnvelopeSizeFieldBytes =
						sizeof(decltype(((EnvelopeType*)nullptr)->Size));
					static constexpr uint32_t EnvelopeStorageBytes = sizeof(EnvelopeType);
					static constexpr uint32_t JournalEntryBytes = JournalLayoutType::EntrySize;
					static constexpr uint32_t JournalSlotSizeBytes = JournalLayoutType::SlotSizeBytes;
					static constexpr uint32_t JournalSlotOverheadBytes =
						JournalSlotSizeBytes - JournalEntryBytes;
					static constexpr uint16_t JournalSlotCount = static_cast<uint16_t>(
						(EepromCapacityBytes - EepromBaseAddress) / JournalSlotSizeBytes);
					static constexpr uint32_t JournalTotalUsageBytes = JournalSlotCount * JournalSlotSizeBytes;
					static constexpr uint32_t EepromUnusedBytes =
						EepromCapacityBytes - EepromBaseAddress - JournalTotalUsageBytes;
					static constexpr uint16_t WearLevelingSlotCount = JournalSlotCount;
					static constexpr bool WearLevelingEnabled = WearLevelingSlotCount > 1;

					static_assert(EnvelopeCapacityBytes <= UINT16_MAX,
						"EEPROM envelope capacity must fit its size field.");
					static_assert(JournalSlotCount >= 2,
						"EEPROM journal requires at least two rotating slots.");
				};

				static constexpr uint32_t DefaultEepromEnduranceCyclesPerCell = 100000UL;
				static constexpr uint8_t DefaultJournalCommitMarkerWritesPerSave = 2;

				constexpr uint64_t EstimateLifetimeSaveCount(const uint16_t rotatingSlotCount,
					const uint32_t enduranceCyclesPerCell = DefaultEepromEnduranceCyclesPerCell,
					const uint8_t writesPerSlotPerSave = DefaultJournalCommitMarkerWritesPerSave)
				{
					return rotatingSlotCount == 0 || writesPerSlotPerSave == 0
						? 0
						: (static_cast<uint64_t>(rotatingSlotCount) * enduranceCyclesPerCell)
						/ writesPerSlotPerSave;
				}

				constexpr uint64_t EstimateLifetimeDays(const uint64_t saveCount,
					const uint32_t writePeriodMillis)
				{
					return (saveCount * writePeriodMillis) / (1000ULL * 60ULL * 60ULL * 24ULL);
				}
			}
		}
	}
}

#endif
