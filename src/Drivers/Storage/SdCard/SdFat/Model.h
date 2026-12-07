#ifndef _INERTIA_DRIVERS_STORAGE_SD_CARD_SDFAT_MODEL_h
#define _INERTIA_DRIVERS_STORAGE_SD_CARD_SDFAT_MODEL_h

#include "../../../../Components/Core/Primitives.h"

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
					static constexpr uint32_t LOG_TAG = 421838085;
					static constexpr uint8_t CARD_TYPE_SD1 = 1;
					static constexpr uint8_t CARD_TYPE_SD2 = 2;
					static constexpr uint8_t CARD_TYPE_SDHC = 3;
					static constexpr uint8_t FAT_TYPE_FAT16 = 16;
					static constexpr uint8_t FAT_TYPE_FAT32 = 32;
					static constexpr uint8_t FAT_TYPE_EXFAT = 64;
				}
			}
		}
	}
}
#endif
