#ifndef _INERTIA_DRIVERS_STORAGE_EEPROM_VERSIONED_RECORD_JOURNAL_STORE_h_
#define _INERTIA_DRIVERS_STORAGE_EEPROM_VERSIONED_RECORD_JOURNAL_STORE_h_

#if defined(ARDUINO_ARCH_AVR) \
	&& (defined(__AVR_ATmega328P__) || defined(__AVR_ATmega328p__) \
		|| defined(__AVR_atmega328p__) || defined(__AVR_ATtiny85__))

#include "Journal.h"
#include "../../../Components/Storage/EepromJournal/VersionedRecordJournal.h"
#include "../../../Components/Storage/EepromJournal/AsyncVersionedRecordJournalTask.h"

namespace Inertia
{
	namespace Drivers
	{
		namespace Storage
		{
			namespace Eeprom
			{
				template<typename CurrentCodec, size_t Capacity, uint16_t BaseAddress,
					uint16_t SlotCount, uint32_t Key = sizeof(
						Inertia::Components::Storage::VersionedRecord::Envelope<Capacity>),
					typename... LegacyCodecs>
				using VersionedRecordJournalStore = Inertia::Components::Storage::EepromJournal::VersionedRecordJournal<
					Journal<
						Inertia::Components::Storage::VersionedRecord::Envelope<Capacity>,
						BaseAddress, SlotCount, Key>,
					CurrentCodec,
					Inertia::Components::Storage::VersionedRecord::CodecRegistry<CurrentCodec, LegacyCodecs...>,
					Capacity>;

				template<typename StoreType>
				using AsyncVersionedRecordJournalSaveTask =
					Inertia::Components::Storage::EepromJournal::AsyncVersionedRecordJournalTask<StoreType>;
			}
		}
	}
}

#endif
#endif
