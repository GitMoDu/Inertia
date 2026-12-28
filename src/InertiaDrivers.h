#ifndef _INERTIA_DRIVERS_INCLUDE_h
#define _INERTIA_DRIVERS_INCLUDE_h

// Task profiler timer drivers. Platform-specific timers that implement the ISamplingTimer interface.
#include "Drivers/TaskProfiler/SamplingTimers/RpPicoSamplingTimer.h"
#include "Drivers/TaskProfiler/SamplingTimers/StmSamplingTimer.h"
#include "Drivers/TaskProfiler/SamplingTimers/AvrSamplingTimer.h"

// Timer-backed counter sources. Interrupt vectors are bound explicitly by the application.
#include "Drivers/Clock/AvrTimer1InterruptCounter.h"
#include "Drivers/Clock/AvrTimer2Counter.h"

// Hardware interface driver base and helpers.
#include "Drivers/HardwareInterface/Serial/SerialInterface.h"
#include "Drivers/HardwareInterface/I2c/I2cInterface.h"
#include "Drivers/HardwareInterface/Spi/SpiInterface.h"

// Storage driver for LittleFS on SPIFFS or built in flash. Ignored if platform does not support LittleFS.
#include "Drivers/Storage/LittleFs/FileSystem.h"

// AVR EEPROM storage backed by EmbeddedStorage and rotating journals.
#include "Drivers/Storage/Eeprom/StructStore.h"
#include "Drivers/Storage/Eeprom/AsyncWriteTask.h"
#include "Drivers/Storage/Eeprom/VersionedRecordStore.h"
#include "Drivers/Storage/Eeprom/Journal.h"
#include "Drivers/Storage/Eeprom/VersionedRecordJournalStore.h"

// Maple STM32F1 internal flash backend.
#include "Drivers/Storage/Flash/Stm32/Maple/InternalFlash.h"

// Log repository drivers.
#include "Drivers/Log/Repository/LittleFsLogRepository.h"
#include "Drivers/Log/Repository/SerialOutRepository.h"
#include "Drivers/Log/Repository/FramLogRepository.h"

// Boot counter drivers.
#include "Drivers/BootCounter/Repository/NoBootCounterRepository.h"
#include "Drivers/BootCounter/Repository/LittleFsBootCounterRepository.h"

// Repository drivers for storing calibration data. 
#include "Drivers/Pwm/Repository/LittleFsRepository.h"
#include "Drivers/Pwm/Repository/FramRepository.h"
#include "Drivers/Servo/Repository/LittleFsRepository.h"
#include "Drivers/Servo/Repository/FramRepository.h"
#include "Drivers/Kinematic/Repository/Acceleration/FramRepository.h"
#include "Drivers/Kinematic/Repository/AngularVelocity/FramRepository.h"
#include "Drivers/Kinematic/Repository/Distance/FramRepository.h"
#include "Drivers/Battery/Repository/FramRepository.h"
#include "Drivers/Kinematic/Repository/Distance/FramRepository.h"
#include "Drivers/Battery/Repository/FramRepository.h"

// VG6328A UART module.
#include "Drivers/Uart/VG6328A/DeviceDriver.h" 
#include "Drivers/Uart/VG6328A/StreamDriver.h"
#include "Drivers/Uart/VG6328A/WatchDogTask.h"

// LSM6DS3 IMU sensor.
#include "Drivers/Imu/LSM6DS3.h"

// QMI8658 IMU sensor.
#include "Drivers/Imu/QMI8658.h"

// MPU6050 IMU sensor driver.
#include "Drivers/Imu/MPU6050/DeviceDriver.h"
#include "Drivers/Imu/MPU6050/SharedDriver.h"
#include "Drivers/Imu/MPU6050/MotionStepDriver.h"
#include "Drivers/Imu/MPU6050/TemperatureStepDriver.h"

// MTF-01/02 Optical Flow and Range sensor drivers.
#include "Drivers/OpticalFlow/MTF0X/DeviceDriver.h"
#include "Drivers/OpticalFlow/MTF0X/TaskDriver.h"

// VL6180X I2C time-of-flight range sensor.
#include "Drivers/Distance/VL6180X/Calibration.h"
#include "Drivers/Distance/VL6180X/Driver.h"

// Native standard-speed OneWire transports and DS18B20 temperature sensor.
#include "Drivers/HardwareInterface/OneWire/BitBangDriver.h"
#include "Drivers/HardwareInterface/OneWire/UartDriver.h"
#include "Drivers/Temperature/DS18B20/Driver.h"

// Storage drivers for MB85RC FRAM variants.
#include "Drivers/Storage/Fram/Mb85Rc/Mb85Rc256v.h"

// SPI SD card driver backed by SdFat when the library is available.
#include "Drivers/Storage/SdCard/SdFat/SdFatDriver.h"

// Servo drivers for internal peripherals.
#include "Drivers/Servo/RaspberryPiPico/SliceDriver.h"

// PWM drivers for internal peripherals.
#include "Drivers/Pwm/RaspberryPiPico/SliceDriver.h"

// Light intensity driver using PWM on Raspberry Pi Pico.
#include "Drivers/Light/Pwm/RaspberryPiPico/LightIntensitySliceDriver.h"

// LED strip drivers for addressable LEDs model.
#include "Drivers/Light/LedStrip/Ws2812b/Model.h"
#include "Drivers/Light/LedStrip/Ws2812b/Avr/BitBangDriver.h"
#include "Drivers/Light/LedStrip/Ws2812b/Avr/SpiDriver.h"
#include "Drivers/Light/LedStrip/Ws2812b/Stm32/BitBangDriver.h"
#include "Drivers/Light/LedStrip/Ws2812b/Stm32/DmaDriver.h"
#include "Drivers/Light/LedStrip/Ws2812b/RaspberryPiPico/PioDriver.h"

#include "Drivers/Light/LedStrip/Sk6812/Model.h"
#include "Drivers/Light/LedStrip/Sk6812/Avr/BitBangDriver.h"
#include "Drivers/Light/LedStrip/Sk6812/Avr/SpiDriver.h"
#include "Drivers/Light/LedStrip/Sk6812/Stm32/BitBangDriver.h"
#include "Drivers/Light/LedStrip/Sk6812/Stm32/DmaDriver.h"
#include "Drivers/Light/LedStrip/Sk6812/RaspberryPiPico/PioDriver.h"
#include "Drivers/Light/LedStrip/RepeatingFrame.h"
#include "Drivers/Light/LedStrip/Transport/Avr/RepeatingBitBangTransport.h"

#include "Drivers/Adc/RaspberryPiPico/AdcDriver.h"

// TB6612FNG H-bridge actuator driver.
#include "Drivers/PowerTrain/Tb6612Fng/Driver.h"

#endif
