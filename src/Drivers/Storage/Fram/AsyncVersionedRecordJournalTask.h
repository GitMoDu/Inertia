#ifndef _INERTIA_DRIVERS_STORAGE_FRAM_ASYNC_VERSIONED_RECORD_JOURNAL_TASK_h_
#define _INERTIA_DRIVERS_STORAGE_FRAM_ASYNC_VERSIONED_RECORD_JOURNAL_TASK_h_

#include "Journal.h"
#include "../../../Components/Storage/EepromJournal/AsyncVersionedRecordJournalTask.h"

namespace Inertia
{
	namespace Drivers
	{
		namespace Storage
		{
			namespace Fram
			{
				template<typename Store>
				using AsyncVersionedRecordJournalSaveTask =
					Inertia::Components::Storage::EepromJournal::AsyncVersionedRecordJournalTask<Store>;
			}
		}
	}
}
#endif
