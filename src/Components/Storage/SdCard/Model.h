#ifndef _INERTIA_COMPONENTS_STORAGE_SD_CARD_MODEL_h
#define _INERTIA_COMPONENTS_STORAGE_SD_CARD_MODEL_h

#include "../../../Components/Core/Primitives.h"
#include "../../../Components/Core/Lifecycle/Model.h"

#include <stddef.h>

namespace Inertia
{
	namespace Components
	{
		namespace Storage
		{
			namespace SdCard
			{
				static constexpr uint32_t LOG_TAG = 1332291577;
				static constexpr uint32_t SECTOR_SIZE_BYTES = 512;

				static constexpr uint64_t GetCapacityBytes(const uint64_t sectorCount)
				{
					return sectorCount * SECTOR_SIZE_BYTES;
				}

				enum class LogCodeEnum : uint8_t
				{
					StartFailed,
					Started,
					Stopped,
					ReadFailed,
					WriteFailed,
					FormatFailed,
					Formatted,
					EnumCount
				};

				enum class CardTypeEnum : uint8_t
				{
					Unknown,
					SdV1,
					SdV2,
					SdHighCapacity,
					EnumCount
				};

				enum class FileSystemFormatEnum : uint8_t
				{
					Unknown,
					Fat16,
					Fat32,
					FatAuto,
					ExFat,
					EnumCount
				};

				struct SdCardInfoStruct
				{
					uint64_t CapacityBytes = 0;
					uint32_t SectorSizeBytes = SECTOR_SIZE_BYTES;
					uint64_t SectorCount = 0;
					CardTypeEnum CardType = CardTypeEnum::Unknown;
					FileSystemFormatEnum Format = FileSystemFormatEnum::Unknown;
				};

				struct ISdCardDriver : Inertia::Components::Lifecycle::ILifecycleDriver
				{
					~ISdCardDriver() = default;

					virtual bool IsStarted() const = 0;
					virtual bool GetInfo(SdCardInfoStruct& info) = 0;
					virtual bool ReadFile(const char* path, uint64_t offset, uint8_t* buffer, size_t length, size_t& bytesRead) = 0;
					virtual bool WriteFile(const char* path, uint64_t offset, const uint8_t* buffer, size_t length, size_t& bytesWritten) = 0;
					virtual bool Format(FileSystemFormatEnum format) = 0;
				};
			}
		}
	}
}
#endif
