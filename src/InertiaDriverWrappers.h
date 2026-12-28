#ifndef _INERTIA_DRIVER_WRAPPERS_INCLUDE_h
#define _INERTIA_DRIVER_WRAPPERS_INCLUDE_h

// Drivers wrapping external third-party libraries.

// AVR EEPROM storage backed by EmbeddedStorage and rotating journals.
#if !defined(__has_include) || __has_include(<EmbeddedStorage.h>)
#include "Drivers/Storage/Eeprom/StructStore.h"
#include "Drivers/Storage/Eeprom/AsyncWriteTask.h"
#include "Drivers/Storage/Eeprom/VersionedRecordStore.h"
#include "Drivers/Storage/Eeprom/Journal.h"
#include "Drivers/Storage/Eeprom/VersionedRecordJournalStore.h"
#endif

// LSM6DS3 IMU sensor wrapper.
#include "Drivers/Imu/LSM6DS3.h"

// QMI8658 IMU sensor wrapper.
#include "Drivers/Imu/QMI8658.h"

// SPI SD card driver backed by SdFat when the library is available.
#include "Drivers/Storage/SdCard/SdFat/SdFatDriver.h"

#endif
