#ifndef _INERTIA_COMPONENTS_STORAGE_VERSIONED_RECORD_WIRE_CODEC_h_
#define _INERTIA_COMPONENTS_STORAGE_VERSIONED_RECORD_WIRE_CODEC_h_

#include <stddef.h>
#include <stdint.h>
#include "Model.h"
#include "../../Core/Checksum/Fletcher.h"

namespace Inertia
{
	namespace Components
	{
		namespace Storage
		{
			namespace VersionedRecord
			{
				/// <summary>
				/// Portable little-endian wire framing helpers for canonical VersionedRecord byte buffers:
				/// [Checksum: u32 LE][Version: u16 LE][PayloadSize: u16 LE][Payload: PayloadSize bytes].
				/// Independent of host/MCU struct ABI or padding.
				/// </summary>
				struct WireCodec
				{
					static constexpr size_t ChecksumOffset = 0;
					static constexpr size_t VersionOffset = 4;
					static constexpr size_t SizeOffset = 6;
					static constexpr size_t HeaderSize = 8;

					static void WriteLe(uint8_t* destination, uint64_t value, const uint8_t byteCount)
					{
						for (uint8_t index = 0; index < byteCount; ++index)
						{
							destination[index] = static_cast<uint8_t>(value);
							value >>= 8;
						}
					}

					static uint16_t ReadUint16Le(const uint8_t* source)
					{
						return static_cast<uint16_t>(source[0])
							| static_cast<uint16_t>(static_cast<uint16_t>(source[1]) << 8);
					}

					static uint32_t ReadUint32Le(const uint8_t* source)
					{
						return static_cast<uint32_t>(source[0])
							| (static_cast<uint32_t>(source[1]) << 8)
							| (static_cast<uint32_t>(source[2]) << 16)
							| (static_cast<uint32_t>(source[3]) << 24);
					}

					/// <summary>
					/// Writes Version, PayloadSize, and the Fletcher-32 checksum over bytes [4 .. HeaderSize + payloadSize).
					/// Caller must already have populated payload bytes at [HeaderSize .. HeaderSize + payloadSize).
					/// </summary>
					static void FinalizeHeader(uint8_t* buffer, const uint16_t version, const uint16_t payloadSize)
					{
						WriteLe(buffer + VersionOffset, version, 2);
						WriteLe(buffer + SizeOffset, payloadSize, 2);
						const uint32_t checksum = Core::Checksum::Fletcher32::ComputeBytes(
							buffer + VersionOffset, (HeaderSize - VersionOffset) + payloadSize);
						WriteLe(buffer + ChecksumOffset, checksum, 4);
					}

					static CodecResultEnum Validate(const uint8_t* buffer, const size_t bufferSize,
						const uint16_t expectedVersion)
					{
						if (buffer == nullptr) { return CodecResultEnum::InvalidArgument; }
						if (bufferSize < HeaderSize) { return CodecResultEnum::InvalidSize; }

						const uint16_t version = ReadUint16Le(buffer + VersionOffset);
						if (version != expectedVersion) { return CodecResultEnum::UnsupportedVersion; }

						const uint16_t payloadSize = ReadUint16Le(buffer + SizeOffset);
						if (bufferSize != HeaderSize + payloadSize) { return CodecResultEnum::InvalidSize; }

						const uint32_t storedChecksum = ReadUint32Le(buffer + ChecksumOffset);
						const uint32_t computedChecksum = Core::Checksum::Fletcher32::ComputeBytes(
							buffer + VersionOffset, bufferSize - VersionOffset);
						if (storedChecksum != computedChecksum) { return CodecResultEnum::ChecksumMismatch; }

						return CodecResultEnum::Success;
					}
				};
			}
		}
	}
}

#endif
