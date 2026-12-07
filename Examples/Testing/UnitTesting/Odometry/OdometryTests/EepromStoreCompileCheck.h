#ifndef _INERTIA_ODOMETRY_EEPROM_STORE_COMPILE_CHECK_h_
#define _INERTIA_ODOMETRY_EEPROM_STORE_COMPILE_CHECK_h_

#include <Drivers/Storage/Eeprom/VersionedRecordJournalStore.h>
#include <TSchedulerDeclarations.hpp>

namespace OdometryTests
{
	template<typename Codec, size_t Capacity, uint16_t BaseAddress = 0>
	struct EepromStoreCompileCheck
	{
		using Store = Inertia::Drivers::Storage::Eeprom::VersionedRecordJournalStore<Codec, Capacity, BaseAddress, 4>;
		using AsyncTask = Inertia::Drivers::Storage::Eeprom::AsyncVersionedRecordJournalSaveTask<Store>;

		static bool ExerciseApi(TS::Scheduler& scheduler, Store& store, typename Store::RecordType& record)
		{
			AsyncTask task(scheduler, store);
			if (!task.RequestSave(record)) { return false; }
			return task.IsSaveActive() && !store.Load().HasRecord();
		}
	};
}

#endif
