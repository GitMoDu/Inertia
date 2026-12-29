#ifndef _INERTIA_MODEL_INCLUDE_h
#define _INERTIA_MODEL_INCLUDE_h

// Framework model include.
#include "Components/Core/Primitives.h"
#include "Components/Core/Checksum/Fletcher.h"

// Log model and buffer task.
#include "Components/Log/Model.h"
#include "Components/Log/BufferTask.h"

// Task profiler model and sampling profiler task.
#include "Components/TaskProfiler/Model.h"
#include "Components/TaskProfiler/SamplingProfiler.h"

// Data Source model and observable.
#include "Components/Core/DataSource/Model.h"
#include "Components/Core/DataSource/MultiObservable.h"

// Lifecycle model and generic driver task.
#include "Components/Core/Lifecycle/Model.h"
#include "Components/Core/Lifecycle/VariadicDriverTask.h"

// Hardware interface models.
#include "Components/HardwareInterface/Serial/Model.h"
#include "Components/HardwareInterface/I2c/Model.h"
#include "Components/HardwareInterface/Spi/Model.h"
#include "Components/HardwareInterface/OneWire/Model.h"
#include "Drivers/Temperature/DS18B20/Model.h"

// Surface model include.
#include "Components/Surface/Model.h"
#include "Components/Surface/ValuePack.h"

// Timestamp and DateTime sources.
#include "Components/Timestamp/Model.h"
#include "Components/Timestamp/MillisTimestampSource.h"
#include "Components/DateTime/Model.h"
#include "Components/Clock/Model.h"
#include "Components/Clock/MillisecondAccumulator.h"
#include "Components/Clock/ArduinoMillisSource.h"
#include "Components/Clock/ArduinoMicrosSource.h"
#include "Components/Clock/ElapsedClock.h"
#include "Components/Clock/SmoothedClock.h"
#include "Components/Clock/ClockTask.h"
#include "Components/Clock/TimerTune.h"

// Storage allocation model and allocator.
#include "Components/Storage/Allocation/Model.h"
#include "Components/Storage/Allocation/Allocator.h"

// Versioned storage record model, codec, and portable wire framing.
#include "Components/Storage/VersionedRecord/Model.h"
#include "Components/Storage/VersionedRecord/Codec.h"
#include "Components/Storage/VersionedRecord/WireCodec.h"

// FRAM storage model.
#include "Components/Storage/Fram/Model.h"

// SD card storage model.
#include "Components/Storage/SdCard/Model.h"

// LittleFS storage model.
#include "Components/Storage/LittleFs/Model.h"

// Append-only flash journal model.
#include "Components/Storage/FlashJournal/Model.h"
#include "Components/Storage/FlashJournal/Journal.h"
#include "Components/Storage/FlashJournal/AsyncTask.h"
#include "Components/Storage/FlashJournal/VersionedRecordJournal.h"
#include "Components/Storage/FlashJournal/AsyncVersionedRecordJournalTask.h"

// EEPROM journal component.
#include "Components/Storage/EepromJournal/Journal.h"
#include "Components/Storage/EepromJournal/Layout.h"
#include "Components/Storage/EepromJournal/VersionedRecordJournal.h"
#include "Components/Storage/EepromJournal/AsyncVersionedRecordJournalTask.h"

// Generic device odometry component.
#include "Components/Odometry/Model.h"
#include "Components/Odometry/StorageCodec.h"
#include "Components/Odometry/OdometryManager.h"

// Inertia field stream model and definitions.
#include "Components/CompactFieldStream/Model.h"
#include "Components/CompactFieldStream/Vocabulary.h"
#include "Components/CompactFieldStream/Codec.h"
#include "Components/CompactFieldStream/FixedCodec.h"
#include "Components/CompactFieldStream/Schema.h"
#include "Components/CompactFieldStream/Documents/ErrorReport.h"

// Finite one-way payload output models.
#include "Components/SmokeSignals/Model.h"
#include "Components/SmokeSignals/BufferedOutput.h"
#include "Components/SmokeSignals/Optical/MonochromeOutput.h"
#include "Components/SmokeSignals/Optical/ParallelOutput.h"
#include "Components/SmokeSignals/Optical/ParallelLaneRenderer.h"

// STM32 Maple internal flash model.
#include "Drivers/Storage/Flash/Stm32/Maple/Model.h"

// Boot counter model.
#include "Components/BootCounter/Model.h"

// UartInterface model.
#include "Components/UartInterface/Model.h"

// Link model.
#include "Components/Link/Model.h"

// AHRS model.
#include "Components/Ahrs/Model.h"

// Control Theory models.
#include "Components/Control/Pid/Model.h"

// PowerTrain actuator model.
#include "Components/PowerTrain/Model.h"

// Servo model.
#include "Components/PowerTrain/Servo/Model.h"

// PWM model
#include "Components/PowerTrain/Pwm/Model.h"

// Light model for LED, strips, etc.
#include "Components/Light/Model.h"
#include "Components/Light/Strip/Model.h"
#include "Components/Light/Strip/ExternalBufferDriver.h"

// ADC model.
#include "Components/Adc/Model.h"

// Battery calibration model.
#include "Components/Battery/Model.h"

// Battery calibration model.
#include "Components/Battery/Model.h"

// Servo actuator model, default calibration, and calibrated driver.
#include "Components/PowerTrain/ServoActuator/Model.h"
#include "Components/PowerTrain/ServoActuator/CalibratedDriver.h"

// PWM actuator model.
#include "Components/PowerTrain/PwmActuator/Model.h"
#include "Components/PowerTrain/PwmActuator/CalibratedDriver.h"

// Xio AHRS model and template driver.
#include "Components/Ahrs/Xio/Model.h"
#include "Components/Ahrs/Xio/TemplateDriver.h"

// Reefwing AHRS model and template driver.
#include "Components/Ahrs/Reefwing/Model.h"
#include "Components/Ahrs/Reefwing/TemplateDriver.h"

// Storage model for MB85RC FRAM variants.
#include "Drivers/Storage/Fram/Mb85Rc/Model.h"

// MPU6050 IMU sensor model.
#include "Drivers/Imu/MPU6050/Model.h"

// MTF-01/02 Optical Flow and Range sensor model.
#include "Drivers/OpticalFlow/MTF0X/Model.h"

// Range sources and software compensation.
#include "Components/Distance/Model.h"
#include "Components/Distance/PeriodicCalibratedRange.h"
#include "Drivers/Distance/VL6180X/Model.h"

// Kinematic model and components.
#include "Components/Kinematic/Model.h"
#include "Components/Kinematic/CalibratedAcceleration.h"
#include "Components/Kinematic/CalibratedAngularVelocity.h"
#include "Components/Kinematic/PeriodicCalibratedFlow.h"
#include "Components/Kinematic/VelocityEstimator.h"
#include "Components/Kinematic/PeriodicAngleAwareAltitudeEstimator.h"

// Component based assemblies.
#include "Assemblies/FlightController/QuadController.h"
#include "Assemblies/FlightController/QuadAltitudeHoldController.h"


#endif
