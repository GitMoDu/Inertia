#ifndef _INERTIA_COMPONENTS_ODOMETRY_MODEL_h_
#define _INERTIA_COMPONENTS_ODOMETRY_MODEL_h_

#include <stddef.h>
#include <stdint.h>
#include "../DateTime/Model.h"
#include "../Storage/VersionedRecord/Model.h"

namespace Inertia
{
	namespace Components
	{
		namespace Odometry
		{
			static constexpr uint32_t LOG_TAG = 1056187761UL; // Random unique tag for Odometry logs.

			using counter_t = uint64_t;

			using duration_seconds_t = uint64_t;

			enum class OdometryErrorEnum : uint8_t
			{
				None,
				InvalidOdometryStartDate,
				SaveRequestFailed,
				SaveFailed,
				LoadFailed,
				UnsupportedVersion,
				InvalidRecord,
				MigrationFailed,
				EnumCount
			};

			struct OdometryBaseStruct
			{
				DateTime::TextDateStruct OdometryStartDate;
				counter_t BootCounter;
				duration_seconds_t UpTimeSeconds;
			};

			using OdometryHeader = Storage::VersionedRecord::HeaderStruct;

			template<typename InstallationOdometryType>
			struct OdometryStorageStruct
			{
				OdometryHeader Header;

				// Base odometry data, common to all installations.
				OdometryBaseStruct Base;

				// Installation-specific odometry data, defined by the installation type.
				InstallationOdometryType Installation;
			};

			template<typename InstallationOdometryType>
			struct OdometryStorageLayout
			{
				using StorageType = OdometryStorageStruct<InstallationOdometryType>;

				static constexpr size_t HeaderSize = sizeof(OdometryHeader);
				static constexpr size_t DataSize = sizeof(StorageType) - HeaderSize;
				static constexpr size_t InstallationOffset = offsetof(StorageType, Installation);
				static constexpr size_t InstallationPadding =
					InstallationOffset - (HeaderSize + sizeof(OdometryBaseStruct));

				static_assert(offsetof(StorageType, Header) == 0
					&& offsetof(StorageType, Base) == sizeof(OdometryHeader),
					"Unexpected padding between the odometry header and data.");
				static_assert(DataSize <= UINT16_MAX,
					"Odometry data structure size exceeds maximum allowed size of 65535 bytes.");
			};

			template<typename InstallationOdometryType>
			struct IOdometryInstallationManager
			{
				virtual ~IOdometryInstallationManager() = default;

				/// <summary>
				/// Called when the odometry manager successfully loads the odometry record from storage.
				/// </summary>
				virtual void OnBootSuccess(InstallationOdometryType& installationOdometry) = 0;

				/// <summary>
				/// Called when the odometry manager is about to update the odometry record.
				/// </summary>
				virtual void OnOdometryUpdate(InstallationOdometryType& installationOdometry) = 0;

				/// <summary>
				/// Called when the odometry manager is about to reset the odometry record to default values.
				/// </summary>
				virtual void OnDataReset(InstallationOdometryType& installationOdometry) = 0;

				/// <summary>
				/// Gets the odometry start date. Only used when the odometry record is first created and saved to storage.
				/// </summary>
				virtual DateTime::TextDateStruct GetOdometryStartDate() const = 0;

				/// <summary>
				/// Called when an unrecoverable error occurs during odometry management.
				/// </summary>
				virtual void OnError(OdometryErrorEnum error) = 0;
			};
		}
	}
}
#endif
