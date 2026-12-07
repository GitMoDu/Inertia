#ifndef _INERTIA_COMPATIBILITY_RAM_BYTE_STORE_h_
#define _INERTIA_COMPATIBILITY_RAM_BYTE_STORE_h_

#include <stdint.h>
#include <string.h>

namespace OdometryCompatibilityTests
{
	struct RamByteStore
	{
		enum class AsyncByteWriteResult : uint8_t { Started, Unchanged, Busy, Failed };
		static constexpr uint32_t CapacityBytes = 256;
		static uint8_t Bytes[CapacityBytes];
		static bool Active;
		static int16_t WritesRemaining;
		static uint16_t WriteAttempts;

		static void Reset()
		{
			memset(Bytes, UINT8_MAX, sizeof(Bytes));
			Active = false;
			WritesRemaining = -1;
			WriteAttempts = 0;
		}

		static uint8_t ReadByte(const uint32_t address) { return Bytes[address]; }
		static bool IsWriteAvailable() { return !Active; }
		static bool IsAsyncWriteBusy() { return false; }
		static void EndAsyncWrite() { Active = false; }

		static bool TryBeginAsyncWrite()
		{
			if (Active) { return false; }
			Active = true;
			return true;
		}

		static bool WriteByte(const uint32_t address, const uint8_t value)
		{
			++WriteAttempts;
			if (address >= CapacityBytes || WritesRemaining == 0) { return false; }
			if (WritesRemaining > 0) { --WritesRemaining; }
			Bytes[address] = value;
			return true;
		}

		static AsyncByteWriteResult TryStartAsyncWriteByte(const uint32_t address, const uint8_t value)
		{
			if (!Active) { return AsyncByteWriteResult::Busy; }
			return WriteByte(address, value) ? AsyncByteWriteResult::Started : AsyncByteWriteResult::Failed;
		}
	};

	uint8_t RamByteStore::Bytes[RamByteStore::CapacityBytes];
	bool RamByteStore::Active = false;
	int16_t RamByteStore::WritesRemaining = -1;
	uint16_t RamByteStore::WriteAttempts = 0;
}

#endif
