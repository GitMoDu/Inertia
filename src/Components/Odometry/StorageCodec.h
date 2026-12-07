#ifndef _INERTIA_COMPONENTS_ODOMETRY_STORAGE_CODEC_h_
#define _INERTIA_COMPONENTS_ODOMETRY_STORAGE_CODEC_h_

#include "Model.h"
#include "../Storage/VersionedRecord/Codec.h"

namespace Inertia
{
	namespace Components
	{
		namespace Odometry
		{
			namespace Codec
			{
				template<typename installationOdometryType,
					uint16_t formatVersion = 1
				>
				struct StorageCodec : Storage::VersionedRecord::Codec<
					OdometryStorageStruct<installationOdometryType>, OdometryHeader, formatVersion>
				{
					using InstallationOdometryType = installationOdometryType;
				};
			}
		}
	}
}
#endif
