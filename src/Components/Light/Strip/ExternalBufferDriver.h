#ifndef _INERTIA_COMPONENTS_LIGHT_STRIP_EXTERNAL_BUFFER_DRIVER_h_
#define _INERTIA_COMPONENTS_LIGHT_STRIP_EXTERNAL_BUFFER_DRIVER_h_

#include <stddef.h>
#include <stdint.h>
#include "Model.h"

namespace Inertia
{
	namespace Components
	{
		namespace Light
		{
			namespace Strip
			{
				/**
				 * Pure abstract interface for a strip driver that stages a caller-owned native
				 * output buffer before pushing it to the underlying transport.
				 */
				struct IExternalBufferDriver : Inertia::Components::Lifecycle::ILifecycleDriver
				{
					~IExternalBufferDriver() = default;

					virtual uint16_t GetCount() const = 0;
					virtual uint8_t GetChannelCount() const = 0;
					virtual bool IsReady() const = 0;
					virtual bool SetBuffer(const uint8_t* buffer, const size_t size) = 0;
					virtual bool Push() = 0;
					virtual uint32_t GetFrameCount() const = 0;
				};

				/**
				 * Reusable staged external-buffer driver wrapping any Inertia ILightColorDriver
				 * transport, validating frame byte count and counting successfully pushed frames.
				 */
				template<typename Driver, typename Format, uint16_t LedCount>
				class ExternalBufferDriver : public IExternalBufferDriver
				{
				private:
					static constexpr uint8_t ChannelCount = Format::ChannelCount;
					static_assert(ChannelCount > 0, "Strip color format must define at least one channel.");
					static_assert(LedCount > 0, "The strip must contain at least one LED.");
					static_assert(uint64_t(LedCount) * ChannelCount <= uint64_t(static_cast<size_t>(-1)),
						"Strip buffer size exceeds addressable memory.");
					static constexpr size_t ExpectedBufferSize = size_t(LedCount) * ChannelCount;

					Driver& WrappedDriver;
					const uint8_t* Buffer = nullptr;
					size_t BufferSize = 0;
					uint32_t FrameCount = 0;

				public:
					explicit ExternalBufferDriver(Driver& driver)
						: WrappedDriver(driver)
					{}

					Driver& GetTransport()
					{
						return WrappedDriver;
					}

					const Driver& GetTransport() const
					{
						return WrappedDriver;
					}

					bool Start() override
					{
						return WrappedDriver.Start();
					}

					void Stop() override
					{
						Buffer = nullptr;
						BufferSize = 0;
						WrappedDriver.Stop();
					}

					uint16_t GetCount() const override
					{
						return LedCount;
					}

					uint8_t GetChannelCount() const override
					{
						return ChannelCount;
					}

					bool IsReady() const override
					{
						return WrappedDriver.IsReady();
					}

					uint32_t GetFrameCount() const override
					{
						return FrameCount;
					}

					bool SetBuffer(const uint8_t* buffer, const size_t size) override
					{
						if (buffer == nullptr || size != ExpectedBufferSize)
							return false;
						Buffer = buffer;
						BufferSize = size;
						return true;
					}

					bool Push() override
					{
						if (Buffer == nullptr || BufferSize != ExpectedBufferSize || !IsReady())
							return false;
						if (!WrappedDriver.Push(Buffer, BufferSize))
							return false;
						Buffer = nullptr;
						BufferSize = 0;
						++FrameCount;
						return true;
					}
				};
			}
		}
	}
}

#endif
