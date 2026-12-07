#ifndef _INERTIA_COMPONENTS_CORE_CHECKSUM_FLETCHER_h_
#define _INERTIA_COMPONENTS_CORE_CHECKSUM_FLETCHER_h_

#include <stddef.h>
#include <stdint.h>

namespace Inertia
{
	namespace Components
	{
		namespace Core
		{
			namespace Checksum
			{
				/// <summary>
				/// Header-only Fletcher-16 checksum (modulo 255, little-endian word layout: (sum2 << 8) | sum1).
				/// Bit-compatible with Rob Tillaart's Fletcher16 library, including seeded Begin(s1, s2).
				/// </summary>
				class Fletcher16
				{
				private:
					static constexpr uint16_t Modulus = 255U;

					uint8_t Sum1 = 0;
					uint8_t Sum2 = 0;

				public:
					constexpr Fletcher16() = default;

					void Begin(const uint8_t s1 = 0, const uint8_t s2 = 0)
					{
						Sum1 = (s1 == Modulus) ? 0 : s1;
						Sum2 = (s2 == Modulus) ? 0 : s2;
					}

					void Add(const uint8_t value)
					{
						uint16_t s1 = static_cast<uint16_t>(Sum1) + value;
						if (s1 >= Modulus) { s1 -= Modulus; }
						Sum1 = static_cast<uint8_t>(s1);

						uint16_t s2 = static_cast<uint16_t>(Sum2) + Sum1;
						if (s2 >= Modulus) { s2 -= Modulus; }
						Sum2 = static_cast<uint8_t>(s2);
					}

					void Add(const uint8_t* data, const size_t length)
					{
						if (data == nullptr) { return; }
						for (size_t index = 0; index < length; ++index)
						{
							Add(data[index]);
						}
					}

					uint16_t Get() const
					{
						return static_cast<uint16_t>((static_cast<uint16_t>(Sum2) << 8) | Sum1);
					}

					static uint16_t Update(const uint16_t checksum, const uint8_t value)
					{
						uint16_t sum1 = (checksum & 0xFFU) + value;
						if (sum1 >= Modulus) { sum1 -= Modulus; }
						uint16_t sum2 = (checksum >> 8) + sum1;
						if (sum2 >= Modulus) { sum2 -= Modulus; }
						return static_cast<uint16_t>((sum2 << 8) | sum1);
					}

					static uint16_t Compute(const uint8_t* data, const size_t length,
						const uint8_t s1 = 0, const uint8_t s2 = 0)
					{
						Fletcher16 hasher{};
						hasher.Begin(s1, s2);
						hasher.Add(data, length);
						return hasher.Get();
					}
				};

				/// <summary>
				/// Header-only Fletcher-32 checksum (modulo 65535, little-endian word layout: (sum2 << 16) | sum1).
				/// Bit-compatible with Rob Tillaart's Fletcher32 library, including seeded Begin(s1, s2).
				/// </summary>
				class Fletcher32
				{
				private:
					static constexpr uint32_t Modulus = 0xFFFFUL;

					uint16_t Sum1 = 0;
					uint16_t Sum2 = 0;

				public:
					constexpr Fletcher32() = default;

					void Begin(const uint16_t s1 = 0, const uint16_t s2 = 0)
					{
						Sum1 = (s1 == Modulus) ? 0 : s1;
						Sum2 = (s2 == Modulus) ? 0 : s2;
					}

					void BeginSeed(const uint32_t seed)
					{
						Begin(static_cast<uint16_t>(seed), static_cast<uint16_t>(seed >> 16));
					}

					void Add(const uint16_t value)
					{
						uint32_t s1 = static_cast<uint32_t>(Sum1) + value;
						if (s1 >= Modulus) { s1 -= Modulus; }
						Sum1 = static_cast<uint16_t>(s1);

						uint32_t s2 = static_cast<uint32_t>(Sum2) + Sum1;
						if (s2 >= Modulus) { s2 -= Modulus; }
						Sum2 = static_cast<uint16_t>(s2);
					}

					void Add(const uint16_t* data, const size_t wordCount)
					{
						if (data == nullptr) { return; }
						for (size_t index = 0; index < wordCount; ++index)
						{
							Add(data[index]);
						}
					}

					void AddUint32(const uint32_t value)
					{
						Add(static_cast<uint16_t>(value));
						Add(static_cast<uint16_t>(value >> 16));
					}

					/// <summary>
					/// Feeds a byte slice as little-endian 16-bit words, zero-padding the final high byte if length is odd.
					/// </summary>
					void AddBytes(const uint8_t* data, const size_t length)
					{
						if (data == nullptr) { return; }
						for (size_t index = 0; index < length; index += 2)
						{
							uint16_t word = data[index];
							if (index + 1 < length)
							{
								word |= static_cast<uint16_t>(data[index + 1]) << 8;
							}
							Add(word);
						}
					}

					uint32_t Get() const
					{
						return (static_cast<uint32_t>(Sum2) << 16) | Sum1;
					}

					static uint32_t ComputeBytes(const uint8_t* data, const size_t length,
						const uint16_t s1 = 0, const uint16_t s2 = 0)
					{
						Fletcher32 hasher{};
						hasher.Begin(s1, s2);
						hasher.AddBytes(data, length);
						return hasher.Get();
					}
				};
			}
		}
	}
}

#endif
