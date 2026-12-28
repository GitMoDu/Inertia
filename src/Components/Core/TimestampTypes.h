#ifndef _INERTIA_COMPONENTS_CORE_TIMESTAMP_TYPES_h_
#define _INERTIA_COMPONENTS_CORE_TIMESTAMP_TYPES_h_
#include <stdint.h>

namespace Inertia
{
	namespace Model
	{
		struct overflow_timestamp16_t
		{
			uint32_t timestamp;
			uint16_t overflows;
			overflow_timestamp16_t(const uint32_t timestamp, const uint16_t overflows)
				: timestamp(timestamp), overflows(overflows) {}
		};
		struct overflow_timestamp32_t
		{
			uint32_t timestamp;
			uint32_t overflows;
			overflow_timestamp32_t(const uint32_t timestamp, const uint32_t overflows)
				: timestamp(timestamp), overflows(overflows) {}
		};
	}
}
#endif
