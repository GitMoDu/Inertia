#ifndef _INERTIA_ODOMETRY_COMPATIBILITY_AVR_CHECKS_h_
#define _INERTIA_ODOMETRY_COMPATIBILITY_AVR_CHECKS_h_

#if defined(ARDUINO_ARCH_AVR) && defined(__AVR_ATmega328P__)
#include <Drivers/Storage/Eeprom/VersionedRecordJournalStore.h>

namespace OdometryCompatibilityTests
{
	using HardwareMigrationStore = Inertia::Drivers::Storage::Eeprom::VersionedRecordJournalStore<
		CurrentCodec, Capacity, BaseAddress, SlotCount, Key, CodecV1, CodecV2>;

	// Compile the actual hardware alias's migration API without constructing or accessing a device.
	bool CompileHardwareMigrationApi(HardwareMigrationStore& storage)
	{
		return storage.Load().HasRecord();
	}
}
#endif

#endif
