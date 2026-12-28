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
				// Structural context identifiers (ULEB128 after MetaEnum::StructureBeginId).
				//   0..127       (1 byte) : Hot core (odometry, devices, channels, power, buses, kinematics)
				//   128..4095    (2 bytes): Extended standard concepts (HVAC, environment, air quality)
				//   4096..16383  (2 bytes): Consumer private concepts (WireBand::ConsumerConceptBegin)
				enum class ConceptEnum : uint64_t
				{
					// --- 1-byte ULEB128 hot core (0..127) ---

					// Device, identity & auto-descriptive odometry (0..25)
					Id = 0,
					Device = 1,
					Hardware = 2,
					Serial = 3,
					Firmware = 4,
					Version = 5,
					Installation = 6,
					Start = 7,
					Odometer = 8,
					Boot = 9,
					Uptime = 10,
					ActiveTime = 11,
					IdleTime = 12,
					Session = 13,
					Cycle = 14,
					Reset = 15,
					Watchdog = 16,
					Config = 17,
					Calibration = 18,
					Diagnostic = 19,
					Health = 20,
					Statistics = 21,
					Log = 22,
					Sample = 23,
					Event = 24,
					Telemetry = 25,

					// Qualifiers, extremes & faults (26..46)
					Command = 26,
					Dashboard = 27,
					Min = 28,
					Max = 29,
					Average = 30,
					Delta = 31,
					Spread = 32,
					Setpoint = 33,
					Limit = 34,
					Threshold = 35,
					Actual = 36,
					Nominal = 37,
					State = 38,
					Mode = 39,
					Enabled = 40,
					Quality = 41,
					Effort = 42,
					Warning = 43,
					Fault = 44,
					Error = 45,
					Alarm = 46,

					// Channels, lighting, power, BMS & actuators (47..84)
					Channel = 47,
					Output = 48,
					Input = 49,
					Zone = 50,
					Light = 51,
					Led = 52,
					Driver = 53,
					Dimmer = 54,
					Color = 55,
					Power = 56,
					Supply = 57,
					Battery = 58,
					Cell = 59,
					CellGroup = 60,
					Module = 61,
					Charge = 62,
					Charger = 63,
					Inverter = 64,
					Grid = 65,
					Load = 66,
					Shunt = 67,
					StateOfCharge = 68,
					StateOfHealth = 69,
					StateOfFunction = 70,
					VoltageSpread = 71,
					Impedance = 72,
					Motor = 73,
					Controller = 74,
					Accelerator = 75,
					Brake = 76,
					Steering = 77,
					Relay = 78,
					Switch = 79,
					Button = 80,
					Fan = 81,
					Heater = 82,
					Pump = 83,
					Valve = 84,

					// Compute, buses & core sensing / kinematics (85..127)
					Cpu = 85,
					Memory = 86,
					Storage = 87,
					Bus = 88,
					Link = 89,
					Radio = 90,
					Ble = 91,
					Wifi = 92,
					Uart = 93,
					Can = 94,
					I2c = 95,
					Spi = 96,
					Optical = 97,
					Packet = 98,
					Sensor = 99,
					Imu = 100,
					Accelerometer = 101,
					Gyroscope = 102,
					Magnetometer = 103,
					Barometer = 104,
					Gnss = 105,
					Encoder = 106,
					OpticalFlow = 107,
					Orientation = 108,
					Position = 109,
					Velocity = 110,
					Acceleration = 111,
					End = 112,
					Timestamp = 113,
					Status = 114,
					Body = 115,
					Pose = 116,
					SpecificForce = 117,
					AngularVelocity = 118,
					Gravity = 119,
					Force = 120,
					Torque = 121,
					Wrench = 122,
					Altitude = 123,
					Depth = 124,
					Heading = 125,
					Range = 126,
					Pulse = 127,

					// --- 2-byte ULEB128 extended standard concepts (128..4095) ---

					// Extended hardware & sensing (128..132)
					Anchor = 128,
					Solar = 129,
					Proximity = 130,
					Contact = 131,
					Vibration = 132,

					// HVAC, fluid, access & environment (133..153)
					Compressor = 133,
					Damper = 134,
					Duct = 135,
					Filter = 136,
					Coolant = 137,
					Opening = 138,
					Door = 139,
					Window = 140,
					Lock = 141,
					Flow = 142,
					LiquidLevel = 143,
					Humidity = 144,
					DewPoint = 145,
					AbsolutePressure = 146,
					DifferentialPressure = 147,
					Illuminance = 148,
					Sound = 149,
					Wind = 150,
					Airspeed = 151,
					Occupancy = 152,
					Leak = 153,

					// Air quality & core gases (154..159)
					AirQuality = 154,
					Gas = 155,
					CarbonDioxide = 156,
					CarbonMonoxide = 157,
					VolatileOrganicCompounds = 158,
					ParticulateMatter = 159
				};

				// Field entry codes partitioned by WireBand. Every standard numeric entry commits
				// to explicit wire shape, signedness (U = ULEB128, S = SLEB128), unit, and scale.
				// Codes 192..255 are reserved for consumer / application-private scalar extensions.
				enum class NumericEnum : uint8_t
				{
					// --- Band 8..15: Length-delimited bytes ([code][u8 len][bytes]) ---
					Utf8 = 8,                                 // UTF-8 text (0..255 bytes)
					ByteArray = 9,                            // Raw binary bytes (0..255 bytes)
					LogEntries = 10,                          // Packed LE Inertia::Components::Log::LogEntryStruct[0..31] (8 B each)

					// --- Band 16..23: Fixed 2-component varint layouts ---
					Vector2XY = 16,                           // S: [x, y]
					GeoLatLonE7 = 17,                         // S: [lat, lon] in 1e-7 deg (WGS84)
					PulsePeriodHighUs = 18,                   // U: [period_us, high_time_us]
					RangeMinMax = 19,                         // S: [min, max]

					// --- Band 24..31: Fixed 3-component varint layouts ---
					Vector3XYZ = 24,                          // S: [x, y, z]
					EulerCentiDegRPY = 25,                    // S: [roll, pitch, yaw] in 0.01 deg
					AccelMmPerS2XYZ = 26,                     // S: [x, y, z] in mm/s^2
					GyroMradPerSXYZ = 27,                     // S: [x, y, z] in mrad/s
					MagNanoTeslaXYZ = 28,                     // S: [x, y, z] in nT
					DateYMD = 29,                             // U: [year, month, day]
					Rgb888 = 30,                              // U: [r, g, b] (0..255)

					// --- Band 32..39: Fixed 4-component varint layouts ---
					Vector4XYZW = 32,                         // S: [x, y, z, w]
					QuaternionQ15XYZW = 33,                   // S: [x, y, z, w] scaled by 32768 (2^15)
					Rgba8888 = 34,                            // U: [r, g, b, a] (0..255)
					DateTimeYmdSeconds = 35,                  // U: [year, month, day, seconds_of_day (0..86399)]

					// --- Band 40..191: Standard single-varint scalars ---

					// Primitives, identity, control & normalized fractions (40..63)
					Unsigned = 40,                            // U: generic unsigned integer
					Signed = 41,                              // S: generic signed integer
					Bool = 42,                                // U: 0 = false, 1 = true
					Counter = 43,                             // U: monotonic count
					Index = 44,                               // U: ordinal index
					Code = 45,                                // U: error, fault, or enum code
					Status = 46,                              // U: state or mode code
					Flags = 47,                               // U: bitmask (validity, fault, capability)
					Version = 48,                             // U: numeric version
					VersionMajor = 49,                        // U: semantic version major
					VersionMinor = 50,                        // U: semantic version minor
					VersionPatch = 51,                        // U: semantic version patch
					FractionUnsigned8 = 52,                   // U: numerator / 255 -> [0, 1]
					FractionUnsigned16 = 53,                  // U: numerator / 65535 -> [0, 1]
					FractionUnsigned32 = 54,                  // U: numerator / 4294967295 -> [0, 1]
					FractionSigned8 = 55,                     // S: numerator / 128 -> [-1, 1)
					FractionSigned16 = 56,                    // S: numerator / 32768 -> [-1, 1)
					FractionSigned32 = 57,                    // S: numerator / 2147483648 -> [-1, 1)

					// Time & duration (64..75)
					DurationSeconds = 64,                     // U: s
					DurationMilliseconds = 65,                // U: ms
					DurationMicroseconds = 66,                // U: us
					UnixTimestampSeconds = 67,                // S: s since 1970-01-01T00:00:00Z
					UnixTimestampMilliseconds = 68,           // S: ms since 1970-01-01T00:00:00Z

					// Geometry, kinematics & mechanics (76..99)
					LengthMeters = 76,                        // S: m
					LengthMillimeters = 77,                   // S: mm
					LengthMicrometers = 78,                   // S: um
					AngleCentiDegrees = 79,                   // S: 0.01 deg
					AngleMilliradians = 80,                   // S: mrad
					VelocityMillimetersPerSecond = 81,        // S: mm/s
					AngularVelocityMilliradPerSecond = 82,    // S: mrad/s
					RotationalSpeedRpm = 83,                  // S: rpm
					AccelerationMillimetersPerSecondSq = 84,  // S: mm/s^2
					ForceMillinewtons = 85,                   // S: mN
					TorqueMillinewtonMeters = 86,             // S: mN*m
					MassGrams = 87,                           // U: g
					DensityGramsPerCubicMeter = 88,           // U: g/m^3

					// Electrical, power & energy (100..123)
					VoltageMillivolts = 100,                  // S: mV
					VoltageMicrovolts = 101,                  // S: uV
					CurrentMilliamps = 102,                   // S: mA
					CurrentMicroamps = 103,                   // S: uA
					PowerMilliwatts = 104,                    // S: mW
					EnergyMillijoules = 105,                  // S: mJ
					EnergyMilliwattHours = 106,               // S: mWh
					ChargeMilliampHours = 107,                // S: mAh
					ResistanceMilliohms = 108,                // U: mOhm
					ResistanceMicroohms = 109,                // U: uOhm
					CapacitanceMicrofarads = 110,             // U: uF
					FrequencyHertz = 111,                     // U: Hz
					FrequencyMillihertz = 112,                // U: mHz

					// Thermal, fluid, optical, acoustic & chemical (124..155)
					TemperatureCentiKelvin = 124,             // U: 0.01 K
					TemperatureDeltaCentiKelvin = 125,        // S: 0.01 K
					PressurePascals = 126,                    // S: Pa
					VolumeMilliliters = 127,                  // U: mL
					FlowMillilitersPerMinute = 128,           // S: mL/min
					FlowLitersPerMinute = 129,                // S: L/min
					FlowCubicMetersPerHour = 130,             // S: m^3/h
					MassFlowMilligramsPerSecond = 131,        // S: mg/s
					ConcentrationPpm = 132,                   // U: ppm (by volume)
					ConcentrationPpb = 133,                   // U: ppb (by volume)
					ConcentrationMicrogramsPerCubicMeter = 134, // U: ug/m^3
					AcidityMilliPh = 135,                     // U: 0.001 pH
					ConductivityMicroSiemensPerCm = 136,      // U: uS/cm
					IlluminanceLux = 137,                     // U: lx
					IrradianceMilliwattsPerSquareMeter = 138, // U: mW/m^2
					SoundLevelDeciDecibels = 139,             // S: 0.1 dB
					ColorTemperatureKelvin = 140,             // U: K

					// RF, comms & computing diagnostics (156..175)
					SignalStrengthDeciDbm = 156,              // S: 0.1 dBm
					SnrDeciDb = 157,                          // S: 0.1 dB
					ByteCount = 158,                          // U: bytes
					BitrateBps = 159                          // U: bit/s
				};

				constexpr bool IsLengthDelimited(const uint8_t code)
				{
					return IsLengthDelimitedCode(code);
				}

				constexpr uint8_t FixedComponentCount(const uint8_t code)
				{
					return FixedLayoutComponentCount(code);
				}

				constexpr bool IsScalar(const uint8_t code)
				{
					return IsScalarCode(code);
				}

				// Compile-time verification that every vocabulary entry sits inside its wire band.
				static_assert(IsLengthDelimited(static_cast<uint8_t>(NumericEnum::Utf8))
					&& IsLengthDelimited(static_cast<uint8_t>(NumericEnum::ByteArray))
					&& IsLengthDelimited(static_cast<uint8_t>(NumericEnum::LogEntries)),
					"Length-delimited NumericEnum values must reside in WireBand::Bytes.");
				static_assert(FixedComponentCount(static_cast<uint8_t>(NumericEnum::Vector2XY)) == 2
					&& FixedComponentCount(static_cast<uint8_t>(NumericEnum::GeoLatLonE7)) == 2
					&& FixedComponentCount(static_cast<uint8_t>(NumericEnum::PulsePeriodHighUs)) == 2
					&& FixedComponentCount(static_cast<uint8_t>(NumericEnum::RangeMinMax)) == 2,
					"2-component layouts must reside in WireBand::Layout2.");
				static_assert(FixedComponentCount(static_cast<uint8_t>(NumericEnum::Vector3XYZ)) == 3
					&& FixedComponentCount(static_cast<uint8_t>(NumericEnum::EulerCentiDegRPY)) == 3
					&& FixedComponentCount(static_cast<uint8_t>(NumericEnum::AccelMmPerS2XYZ)) == 3
					&& FixedComponentCount(static_cast<uint8_t>(NumericEnum::GyroMradPerSXYZ)) == 3
					&& FixedComponentCount(static_cast<uint8_t>(NumericEnum::MagNanoTeslaXYZ)) == 3
					&& FixedComponentCount(static_cast<uint8_t>(NumericEnum::DateYMD)) == 3
					&& FixedComponentCount(static_cast<uint8_t>(NumericEnum::Rgb888)) == 3,
					"3-component layouts must reside in WireBand::Layout3.");
				static_assert(FixedComponentCount(static_cast<uint8_t>(NumericEnum::Vector4XYZW)) == 4
					&& FixedComponentCount(static_cast<uint8_t>(NumericEnum::QuaternionQ15XYZW)) == 4
					&& FixedComponentCount(static_cast<uint8_t>(NumericEnum::Rgba8888)) == 4
					&& FixedComponentCount(static_cast<uint8_t>(NumericEnum::DateTimeYmdSeconds)) == 4,
					"4-component layouts must reside in WireBand::Layout4.");
				static_assert(static_cast<uint8_t>(NumericEnum::Unsigned) == WireBand::StandardScalarBegin
					&& static_cast<uint8_t>(NumericEnum::BitrateBps) <= WireBand::StandardScalarEnd,
					"Standard scalars must reside in WireBand::StandardScalar.");
				static_assert(static_cast<uint64_t>(ConceptEnum::Pulse) == WireBand::StandardConceptShortEnd
					&& static_cast<uint64_t>(ConceptEnum::Anchor) == WireBand::StandardConceptBegin
					&& static_cast<uint64_t>(ConceptEnum::ParticulateMatter) <= WireBand::StandardConceptEnd
					&& !IsConsumerConceptId(static_cast<uint64_t>(ConceptEnum::Pulse))
					&& !IsConsumerConceptId(static_cast<uint64_t>(ConceptEnum::ParticulateMatter))
					&& IsConsumerConceptId(WireBand::ConsumerConceptBegin),
					"Standard ConceptEnum entries must respect 1-byte and 2-byte concept tiers.");
			}
		}
	}
}
#endif
