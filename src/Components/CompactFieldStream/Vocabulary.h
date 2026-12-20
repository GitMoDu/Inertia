#ifndef _INERTIA_COMPONENTS_COMPACT_FIELD_STREAM_VOCABULARY_h
#define _INERTIA_COMPONENTS_COMPACT_FIELD_STREAM_VOCABULARY_h

#include <limits.h>
#include <stdint.h>
#include "Model.h"

namespace Inertia
{
	namespace Components
	{
		namespace CompactFieldStream
		{
			namespace Vocabulary
			{
				enum class ConceptEnum : uint64_t
				{
					Id,
					Device,
					Firmware,
					Version,
					Boot,
					Odometer,
					Body,
					Installation,
					StartDate,
					Motor,
					Battery,
					Sensor,
					Controller,
					Output,
					Error,
					Sample,
					Accelerometer,
					Gyroscope,
					Magnetometer,
					Charge,
					Command,
					Dashboard,
					Telemetry,
					Accelerator,
					Brake,
					Steering,
					Orientation,
					AngularVelocity,
					Cpu,
					Imu,
					OpticalFlow,
					Log,
					Cell,
					CellGroup,
					Module,
					Coolant,
					Inverter,
					Grid,
					Load,
					Shunt,
					Duct,
					Filter,
					Damper,
					Valve,
					Pump,
					AirQuality,
					Gas,
					LiquidLevel,
					Flow,
					StateOfCharge,
					StateOfHealth,
					StateOfFunction,
					Cycle,
					VoltageSpread,
					CarbonDioxide,
					CarbonMonoxide,
					VolatileOrganicCompounds,
					ParticulateMatter,
					Opening
				};

				enum class NumericEnum : uint8_t
				{
					Utf8 = static_cast<uint8_t>(MetaEnum::EnumCount),
					ByteArray,
					Version,
					VersionMajor,
					VersionMinor,
					Counter,
					DateTime,
					Uptime,
					Index,
					DistanceMeters,
					DistanceMillimeters,
					HeightMeters,
					HeightMillimeters,
					Temperature,
					PositionInVehicle,
					Quality,
					Code,
					Status,
					Validity,
					FractionUnsigned8,
					FractionUnsigned16,
					FractionUnsigned32,
					VoltageVolts,
					VoltageMillivolts,
					Current,
					Power,
					Energy,
					TemperatureDifference,
					TemperatureKelvin,
					TemperatureCentiKelvin,
					TemperatureDifferenceKelvin,
					TemperatureDifferenceCentiKelvin,
					AbsolutePressure,
					DifferentialPressure,
					RelativeHumidity,
					Duration,
					Frequency,
					Angle,
					Velocity,
					Acceleration,
					SpecificForce,
					Timestamp,
					FractionSigned8,
					FractionSigned16,
					FractionSigned32,
					Enabled,
					Effort,
					AngularVelocity,
					Vector2XY,	// Fixed component with 2 values
					Vector3XYZ,	// Fixed component with 3 values
					Vector4XYZW,// Fixed component with 4 values
					EulerRollPitchYaw, // Fixed component with 3 values
					QuaternionXYZW, // Fixed component with 4 values
					ResistanceMilliohms,
					ResistanceMicroohms,
					ImpedanceMilliohms,
					VoltageDifferenceMillivolts,
					FlowLitersPerMinute,
					FlowCubicMetersPerHour,
					ConcentrationPartsPerMillion,
					ConcentrationMicrogramsPerCubicMeter,
					LevelMillimeters
				};

				constexpr bool IsLengthDelimited(const uint8_t code)
				{
					return code == static_cast<uint8_t>(NumericEnum::Utf8)
						|| code == static_cast<uint8_t>(NumericEnum::ByteArray);
				}

				
				template<NumericEnum code, uint8_t count>
				struct NumericFixedComponent : FixedComponent<static_cast<uint8_t>(code), count>
				{
					static_assert(!IsLengthDelimited(static_cast<uint8_t>(code)), "Fixed component code must not be length-delimited.");
				};

				using FixedComponents = FixedComponentSet<
					NumericFixedComponent<NumericEnum::Vector2XY, 2>,
					NumericFixedComponent<NumericEnum::Vector3XYZ, 3>,
					NumericFixedComponent<NumericEnum::Vector4XYZW, 4>,
					NumericFixedComponent<NumericEnum::EulerRollPitchYaw, 3>,
					NumericFixedComponent<NumericEnum::QuaternionXYZW, 4>>;

				constexpr uint8_t FixedComponentCount(uint8_t code)
				{
					return FixedComponents::Count(code);
				}

				static_assert(static_cast<uint16_t>(MetaEnum::EnumCount) <= UINT8_MAX,
					"Metadata codes must leave at least one numeric code.");
				static_assert(static_cast<uint8_t>(NumericEnum::Utf8) == static_cast<uint8_t>(MetaEnum::EnumCount),
					"Numeric codes must start after metadata codes.");

			}
		}
	}
}
#endif
