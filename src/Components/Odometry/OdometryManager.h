#ifndef _INERTIA_COMPONENTS_ODOMETRY_MANAGER_h_
#define _INERTIA_COMPONENTS_ODOMETRY_MANAGER_h_

#define _TASK_OO_CALLBACKS
#include <TSchedulerDeclarations.hpp>
#include "../DateTime/ArduinoMillisSource.h"
#include "../DateTime/MillisecondAccumulator.h"
#include "Model.h"

namespace Inertia
{
	namespace Components
	{
		namespace Odometry
		{
			/// <summary>
			/// Manages odometry state by loading persisted data at boot, updating runtime metrics, and periodically saving records through asynchronous storage.
			/// </summary>
			template<typename CurrentCodec,
				typename StoreType,
				typename AsyncWriteTaskType,
				uint32_t updatePeriodMillis = 1000UL * 1UL,
				uint32_t writePeriodMillis = 1000UL * 60UL * 60UL,
				typename TimeSourceType = DateTime::ArduinoMillisSource
			>
			class OdometryManagerTask : private TS::Task
			{
			private:
				static_assert(updatePeriodMillis > 0, "OdometryManagerTask update period must be greater than zero.");
				static_assert(writePeriodMillis > 0, "OdometryManagerTask write period must be greater than zero.");
				static_assert(writePeriodMillis >= updatePeriodMillis, "OdometryManagerTask write period must be greater than or equal to the update period.");

			public:
				static constexpr uint32_t WritePeriodMillis = writePeriodMillis;
				static constexpr uint32_t InternalUpdatePeriodMillis = updatePeriodMillis;

			private:
				using InstallationOdometryType = typename CurrentCodec::InstallationOdometryType;
				using StorageType = typename CurrentCodec::StorageType;
				using SaveStatusEnum = typename StoreType::SaveStatus;

			private:
				enum class StateEnum : uint8_t
				{
					Unloaded,
					Active,
					WritePending,
					Error,
					EnumCount
				};

				DateTime::MillisecondAccumulator UptimeAccumulator{};
				StorageType CurrentRecord{};
				uint32_t LastWriteMillis = 0;
				uint32_t LastInternalUpdateMillis = 0;
				uint32_t LastTimeUpdateMillis = 0;

				IOdometryInstallationManager<InstallationOdometryType>& InstallationManager;
				StoreType& Storage;
				TimeSourceType& TimeSource;

				AsyncWriteTaskType AsyncStorage;
				StateEnum State = StateEnum::Unloaded;

			public:
				OdometryManagerTask(TS::Scheduler& scheduler,
					IOdometryInstallationManager<InstallationOdometryType>& installationManager,
					StoreType& storage)
					: OdometryManagerTask(scheduler, installationManager, storage, DefaultTimeSource())
				{}

				OdometryManagerTask(TS::Scheduler& scheduler,
					IOdometryInstallationManager<InstallationOdometryType>& installationManager,
					StoreType& storage, TimeSourceType& timeSource)
					: TS::Task(InternalUpdatePeriodMillis, TASK_FOREVER, &scheduler, false)
					, InstallationManager(installationManager)
					, Storage(storage)
					, TimeSource(timeSource)
					, AsyncStorage(scheduler, storage)
				{}

				bool OnBoot()
				{
					const uint32_t nowMillis = millis();
					LastTimeUpdateMillis = TimeSource.Millis();
					LastInternalUpdateMillis = nowMillis;
					UptimeAccumulator.Reset();

					const auto loaded = Storage.Load();
					if (loaded.HasRecord())
					{
						CurrentRecord = loaded.Record;
						++CurrentRecord.Base.BootCounter;
						InstallationManager.OnBootSuccess(CurrentRecord.Installation);
					}
					else if (loaded.IsEmpty())
					{
						CurrentRecord = StorageType{};
						CurrentRecord.Base.BootCounter = 1;
						CurrentRecord.Base.OdometryStartDate = InstallationManager.GetOdometryStartDate();
						CurrentRecord.Base.UpTimeSeconds = 0;
						InstallationManager.OnDataReset(CurrentRecord.Installation);

						if (CurrentRecord.Base.OdometryStartDate.Year == 0
							|| CurrentRecord.Base.OdometryStartDate.Month == 0
							|| CurrentRecord.Base.OdometryStartDate.Day == 0)
						{
							return Fail(OdometryErrorEnum::InvalidOdometryStartDate);
						}
					}
					else
					{
						using JournalStatus = decltype(loaded.JournalStatus);
						using CodecResult = Storage::VersionedRecord::CodecResultEnum;
						if (loaded.JournalStatus != JournalStatus::Loaded)
						{
							return Fail(OdometryErrorEnum::LoadFailed);
						}
						if (loaded.CodecStatus == CodecResult::UnsupportedVersion)
						{
							return Fail(OdometryErrorEnum::UnsupportedVersion);
						}
						if (loaded.CodecStatus == CodecResult::MigrationFailed)
						{
							return Fail(OdometryErrorEnum::MigrationFailed);
						}
						return Fail(OdometryErrorEnum::InvalidRecord);
					}

					if (!RequestWrite()) { return Fail(OdometryErrorEnum::SaveRequestFailed); }
					State = StateEnum::WritePending;
					TS::Task::enableDelayed(0);
					return true;
				}

				bool IsActive() const
				{
					return State == StateEnum::Active;
				}

				const StorageType& GetCurrentRecord() const
				{
					return CurrentRecord;
				}

				bool Callback() final
				{
					const uint32_t nowMillis = millis();
					switch (State)
					{
					case StateEnum::Active:
						// Periodically write the current record to permanent storage.
						if (nowMillis - LastWriteMillis >= WritePeriodMillis)
						{
							UpdateCurrentRecord(); // Just before writing, ensure the record is up-to-date.

							if (RequestWrite())
							{
								State = StateEnum::WritePending;
								TS::Task::delay(0);
							}
							else
							{
								Fail(OdometryErrorEnum::SaveRequestFailed);
							}
						}
						// Regularly update the current record with elapsed time and installation-specific metrics.
						else if (nowMillis - LastInternalUpdateMillis >= InternalUpdatePeriodMillis)
						{
							UpdateCurrentRecord();
							LastInternalUpdateMillis = nowMillis;
							TS::Task::delay(0);
						}
						else
						{
							TS::Task::delay(InternalUpdatePeriodMillis);
						}
						break;
					case StateEnum::WritePending:
						if (!AsyncStorage.IsSaveActive())
						{
							if (AsyncStorage.GetLastCompletedStatus() == SaveStatusEnum::Completed)
							{
								State = StateEnum::Active;
								LastWriteMillis = millis();
								LastInternalUpdateMillis = LastWriteMillis;
								TS::Task::delay(0);
							}
							else
							{
								Fail(OdometryErrorEnum::SaveFailed);
							}
						}
						else
						{
							TS::Task::delay(0);
						}
						break;
					case StateEnum::Error:
					case StateEnum::Unloaded:
					default:
						TS::Task::disable();
						break;
					}

					return true;
				}

			private:
				static TimeSourceType& DefaultTimeSource()
				{
					static TimeSourceType source{};
					return source;
				}

				bool RequestWrite()
				{
					return AsyncStorage.RequestSave(CurrentRecord);
				}

				bool Fail(const OdometryErrorEnum error)
				{
					State = StateEnum::Error;
					TS::Task::disable();
					InstallationManager.OnError(error);
					return false;
				}

				void ConsumeElapsedTime()
				{
					const uint32_t currentMillis = TimeSource.Millis();
					const uint32_t elapsedMillis = currentMillis - LastTimeUpdateMillis;
					LastTimeUpdateMillis = currentMillis;
					UptimeAccumulator.Accumulate(elapsedMillis);
					CurrentRecord.Base.UpTimeSeconds += UptimeAccumulator.ConsumeSeconds();
				}

				void UpdateCurrentRecord()
				{
					ConsumeElapsedTime();
					InstallationManager.OnOdometryUpdate(CurrentRecord.Installation);
				}
			};
		}
	}
}
#endif
