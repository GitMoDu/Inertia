#ifndef _INERTIA_ODOMETRY_TEST_STORE_h_
#define _INERTIA_ODOMETRY_TEST_STORE_h_

#include <stdint.h>

namespace OdometryTests
{
	template<typename TData, typename TCodec>
	struct TestStore
	{
		enum class LoadStatusEnum : uint8_t { Loaded, NoValidSnapshot, Empty, EnumCount };
		enum class SaveStatusEnum : uint8_t { Idle, Pending, Completed, Failed, EnumCount };
		using SaveStatus = SaveStatusEnum;
		using DataType = TData;
		using RecordType = TData;

		struct LoadResult
		{
			Inertia::Components::Storage::VersionedRecord::CodecResultEnum CodecStatus
				= Inertia::Components::Storage::VersionedRecord::CodecResultEnum::InvalidSize;
			LoadStatusEnum JournalStatus = LoadStatusEnum::Empty;
			DataType Record{};

			bool HasRecord() const
			{
				return JournalStatus == LoadStatusEnum::Loaded
					&& CodecStatus == Inertia::Components::Storage::VersionedRecord::CodecResultEnum::Success;
			}

			bool IsEmpty() const { return JournalStatus == LoadStatusEnum::Empty; }
		};

		struct SaveOperation
		{
			DataType Value{};
			SaveStatusEnum CurrentStatus = SaveStatusEnum::Idle;
			DataType* Destination = nullptr;
			bool* DestinationHasRecord = nullptr;
			uint8_t* DestinationWriteCount = nullptr;
			bool FailPoll = false;

			SaveStatusEnum Status() const { return CurrentStatus; }

			SaveStatusEnum Step()
			{
				if (CurrentStatus != SaveStatusEnum::Pending) { return CurrentStatus; }
				if (FailPoll || TCodec::EncodeInPlace(Value)
					!= Inertia::Components::Storage::VersionedRecord::CodecResultEnum::Success)
				{
					CurrentStatus = SaveStatusEnum::Failed;
					return CurrentStatus;
				}
				*Destination = Value;
				*DestinationHasRecord = true;
				++*DestinationWriteCount;
				CurrentStatus = SaveStatusEnum::Completed;
				return CurrentStatus;
			}
		};

		DataType Data{};
		bool HasRecord = false;
		bool FailBeginSave = false;
		bool FailPoll = false;
		uint8_t WriteCount = 0;

		LoadResult Load() const
		{
			LoadResult result{};
			if (!HasRecord) { return result; }
			result.JournalStatus = LoadStatusEnum::Loaded;
			result.Record = Data;
			result.CodecStatus = TCodec::ValidateInPlace(result.Record);
			return result;
		}

		bool BeginSave(const DataType& data, SaveOperation& operation)
		{
			if (FailBeginSave || operation.Status() == SaveStatusEnum::Pending) { return false; }
			operation.Value = data;
			operation.CurrentStatus = SaveStatusEnum::Pending;
			operation.Destination = &Data;
			operation.DestinationHasRecord = &HasRecord;
			operation.DestinationWriteCount = &WriteCount;
			operation.FailPoll = FailPoll;
			return true;
		}
	};
}

#endif
