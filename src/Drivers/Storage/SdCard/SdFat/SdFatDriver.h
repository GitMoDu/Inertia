#ifndef _INERTIA_DRIVERS_STORAGE_SD_CARD_SDFAT_DRIVER_h
#define _INERTIA_DRIVERS_STORAGE_SD_CARD_SDFAT_DRIVER_h

#include "Model.h"
#include "../../../../Components/Storage/SdCard/Model.h"
#include "../../../../Components/Log/Model.h"

#include <stddef.h>

#if defined(ARDUINO) && defined(__has_include)
#if __has_include(<SdFat.h>)

#include <SPI.h>
#include <SdFat.h>

namespace Inertia
{
	namespace Drivers
	{
		namespace Storage
		{
			namespace SdCard
			{
				namespace SdFat
				{
					template<typename FileSystemType, typename SpiTransportType, typename FormatterType>
					class SdFatDriver : public Inertia::Components::Storage::SdCard::ISdCardDriver
					{
					public:
						Inertia::Model::ILogListener* LogListener = nullptr;
						uint8_t InstanceId = 0;

					private:
						FileSystemType& FileSystem;
						SpiTransportType& SpiTransport;
						FormatterType& Formatter;
						const uint8_t ChipSelectPin;
						const uint8_t SpiClockMhz;
						bool Started = false;

					public:
						SdFatDriver(FileSystemType& fileSystem, SpiTransportType& spiTransport, FormatterType& formatter,
							const uint8_t chipSelectPin, const uint8_t spiClockMhz = 25)
							: FileSystem(fileSystem)
							, SpiTransport(spiTransport)
							, Formatter(formatter)
							, ChipSelectPin(chipSelectPin)
							, SpiClockMhz(spiClockMhz)
						{}

						bool Start() override
						{
							if (Started)
								return true;

							Started = FileSystem.begin(::SdSpiConfig(ChipSelectPin, DEDICATED_SPI,
								SD_SCK_MHZ(SpiClockMhz), &SpiTransport));
							Log(Started ? Inertia::Components::Storage::SdCard::LogCodeEnum::Started
								: Inertia::Components::Storage::SdCard::LogCodeEnum::StartFailed,
								Started ? Inertia::Model::LogTypeEnum::Info : Inertia::Model::LogTypeEnum::Error);
							return Started;
						}

						void Stop() override
						{
							if (!Started)
								return;

							FileSystem.end();
							Started = false;
							Log(Inertia::Components::Storage::SdCard::LogCodeEnum::Stopped, Inertia::Model::LogTypeEnum::Info);
						}

						bool IsStarted() const override
						{
							return Started;
						}

						bool GetInfo(Inertia::Components::Storage::SdCard::SdCardInfoStruct& info) override
						{
							if (!Started || FileSystem.card() == nullptr || FileSystem.vol() == nullptr)
								return false;

							const uint64_t sectorCount = FileSystem.card()->sectorCount();
							info.SectorCount = sectorCount;
							info.SectorSizeBytes = Inertia::Components::Storage::SdCard::SECTOR_SIZE_BYTES;
							info.CapacityBytes = Inertia::Components::Storage::SdCard::GetCapacityBytes(sectorCount);

							const uint8_t cardType = FileSystem.card()->type();
							if (cardType == CARD_TYPE_SD1)
								info.CardType = Inertia::Components::Storage::SdCard::CardTypeEnum::SdV1;
							else if (cardType == CARD_TYPE_SD2)
								info.CardType = Inertia::Components::Storage::SdCard::CardTypeEnum::SdV2;
							else if (cardType == CARD_TYPE_SDHC)
								info.CardType = Inertia::Components::Storage::SdCard::CardTypeEnum::SdHighCapacity;
							else
								info.CardType = Inertia::Components::Storage::SdCard::CardTypeEnum::Unknown;

							const uint8_t fatType = FileSystem.vol()->fatType();
							if (fatType == FAT_TYPE_FAT16)
								info.Format = Inertia::Components::Storage::SdCard::FileSystemFormatEnum::Fat16;
							else if (fatType == FAT_TYPE_FAT32)
								info.Format = Inertia::Components::Storage::SdCard::FileSystemFormatEnum::Fat32;
							else if (fatType == FAT_TYPE_EXFAT)
								info.Format = Inertia::Components::Storage::SdCard::FileSystemFormatEnum::ExFat;
							else
								info.Format = Inertia::Components::Storage::SdCard::FileSystemFormatEnum::Unknown;

							return true;
						}

						bool ReadFile(const char* path, const uint64_t offset, uint8_t* buffer, const size_t length, size_t& bytesRead) override
						{
							bytesRead = 0;
							if (!Started || path == nullptr || (buffer == nullptr && length > 0))
								return false;

							auto file = FileSystem.open(path, O_RDONLY);
							if (!file || !file.seekSet(offset))
							{
								if (file)
									file.close();
								Log(Inertia::Components::Storage::SdCard::LogCodeEnum::ReadFailed, Inertia::Model::LogTypeEnum::Warning);
								return false;
							}

							const int readResult = file.read(buffer, length);
							file.close();
							if (readResult < 0)
							{
								Log(Inertia::Components::Storage::SdCard::LogCodeEnum::ReadFailed, Inertia::Model::LogTypeEnum::Warning);
								return false;
							}

							bytesRead = static_cast<size_t>(readResult);
							return true;
						}

						bool WriteFile(const char* path, const uint64_t offset, const uint8_t* buffer, const size_t length, size_t& bytesWritten) override
						{
							bytesWritten = 0;
							if (!Started || path == nullptr || (buffer == nullptr && length > 0))
								return false;

							auto file = FileSystem.open(path, O_RDWR | O_CREAT);
							if (!file || !file.seekSet(offset))
							{
								if (file)
									file.close();
								Log(Inertia::Components::Storage::SdCard::LogCodeEnum::WriteFailed, Inertia::Model::LogTypeEnum::Warning);
								return false;
							}

							bytesWritten = file.write(buffer, length);
							file.flush();
							file.close();
							const bool succeeded = bytesWritten == length;
							if (!succeeded)
								Log(Inertia::Components::Storage::SdCard::LogCodeEnum::WriteFailed, Inertia::Model::LogTypeEnum::Warning);
							return succeeded;
						}

						bool Format(const Inertia::Components::Storage::SdCard::FileSystemFormatEnum format) override
						{
							if (!Started || format == Inertia::Components::Storage::SdCard::FileSystemFormatEnum::Unknown
								|| format == Inertia::Components::Storage::SdCard::FileSystemFormatEnum::EnumCount)
								return false;

							FileSystem.end();
							Started = false;
							const bool formatted = Formatter.Format(FileSystem, SpiTransport, ChipSelectPin, SpiClockMhz, format);
							const bool restarted = Start();
							if (!formatted)
							{
								Log(Inertia::Components::Storage::SdCard::LogCodeEnum::FormatFailed, Inertia::Model::LogTypeEnum::Error);
								return false;
							}

							Log(Inertia::Components::Storage::SdCard::LogCodeEnum::Formatted, Inertia::Model::LogTypeEnum::Info);
							return restarted;
						}

					private:
						void Log(const Inertia::Components::Storage::SdCard::LogCodeEnum code,
							const Inertia::Model::LogTypeEnum type)
						{
							if (LogListener != nullptr)
								LogListener->OnLog(Inertia::Model::LogEntryStruct{
									.Tag = LOG_TAG,
									.Instance = InstanceId,
									.Type = type,
									.Code = static_cast<uint8_t>(code),
									.Value = 0 });
						}
					};
				}
			}
		}
	}
}

#endif
#endif

#endif
