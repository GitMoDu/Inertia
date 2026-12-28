# CompactFieldStream (CFS) v1

The stream begins with the schema version encoded as ULEB128. It has an implicit root, with no root begin or end marker. Every subsequent entry starts with a 1-byte entry code whose **wire-layout band** determines its exact framing without needing a schema table:

| Entry Code Band | Wire Shape | Semantics |
|---|---|---|
| `0 .. 3` | Structural meta | `0` `StructureBegin` (no payload), `1` `StructureEnd` (no payload), `2` `StructureSeparator` (closes current child and opens an anonymous sibling), `3` `StructureBeginId` (followed by 1 ULEB128 concept ID) |
| `4 .. 7` | Reserved meta | Rejected as `InvalidArgument` by v1 encoders and decoders |
| `8 .. 15` | Length-delimited bytes | `[code][u8 length][0..255 bytes]`: `8` `Utf8`, `9` `ByteArray`, `10` `LogEntries` (packed LE 8-byte `LogEntryStruct`s, 0..31 entries), `11..15` reserved (decoded & skippable as `EntryTypeEnum::Bytes`) |
| `16 .. 23` | Fixed 2-component layout | `[code][leb0][leb1]`: `16` `Vector2XY`, `17` `GeoLatLonE7`, `18` `PulsePeriodHighUs`, `19` `RangeMinMax`, `20..23` reserved (skippable as `Layout(2)`) |
| `24 .. 31` | Fixed 3-component layout | `[code][leb0][leb1][leb2]`: `24` `Vector3XYZ`, `25` `EulerCentiDegRPY`, `26` `AccelMmPerS2XYZ`, `27` `GyroMradPerSXYZ`, `28` `MagNanoTeslaXYZ`, `29` `DateYMD`, `30` `Rgb888`, `31` reserved (skippable as `Layout(3)`) |
| `32 .. 39` | Fixed 4-component layout | `[code][leb0][leb1][leb2][leb3]`: `32` `Vector4XYZW`, `33` `QuaternionQ15XYZW`, `34` `Rgba8888`, `35` `DateTimeYmdSeconds`, `36..39` reserved (skippable as `Layout(4)`) |
| `40 .. 191` | Standard scalar varint | `[code][1 ULEB128 or SLEB128]` (152 standard slots, skippable as `EntryTypeEnum::Numeric`) |
| `192 .. 255` | Consumer scalar varint | `[code][1 ULEB128 or SLEB128]` (64 collision-free private/application scalar slots) |

Because payload framing depends solely on the entry code band, any v1 decoder can safely frame and skip unknown future byte payloads (`10..15`), unknown future 2/3/4-component layouts (`20..23`, `31`, `36..39`), and unknown future or consumer scalars (`40..255`).

## Vocabulary Design

`Vocabulary::ConceptEnum` (ULEB128 `uint64_t`) provides structural context after `StructureBeginId`, while `Vocabulary::NumericEnum` (`uint8_t`) defines concrete wire values with explicit signedness, physical unit, and integer scale:

- **Hot 1-byte core concepts (`0..127`)**: Single-byte ULEB128 IDs prioritized for auto-descriptive odometry and device reporting without app redeploys — device/lifecycle (`Device`, `Hardware`, `Serial`, `Firmware`, `Installation`, `Start`, `End`, `Odometer`, `Boot`, `Uptime`, `ActiveTime`, `IdleTime`, `Session`, `Cycle`, `Config`, `Log`, `Sample`, `Timestamp`, `Status`), qualifiers (`Min`, `Max`, `Average`, `Delta`, `Spread`, `Setpoint`, `Limit`, `Threshold`, `Warning`, `Fault`, `Error`, `Alarm`), channels/lighting/power/actuators (`Channel`, `Output`, `Input`, `Zone`, `Light`, `Led`, `Driver`, `Dimmer`, `Color`, `Battery`, `Cell`, `StateOfCharge`, `Motor`, `Relay`, `Fan`, `Pump`, `Valve`), and compute/buses/kinematics (`Cpu`, `Memory`, `Storage`, `Bus`, `Link`, `Radio`, `Ble`, `Wifi`, `Uart`, `Can`, `I2c`, `Spi`, `Optical`, `Imu`, `Gnss`, `Encoder`, `Body`, `Pose`, `Orientation`, `Position`, `Velocity`, `Acceleration`, `AngularVelocity`, `Force`, `Torque`, `Altitude`, `Heading`, `Range`, `Pulse`).
- **Extended standard concepts (`128..4095`)**: 2-byte ULEB128 IDs for secondary sensing (`Anchor`, `Solar`, `Proximity`, `Contact`, `Vibration`), HVAC/fluid/access (`Coolant`, `Filter`, `Door`, `Flow`, `LiquidLevel`), environment (`Humidity`, `AbsolutePressure`, `DifferentialPressure`, `Illuminance`, `Sound`), and core air quality (`AirQuality`, `Gas`, `CarbonDioxide`, `CarbonMonoxide`, `VolatileOrganicCompounds`, `ParticulateMatter`).
- **Consumer concepts (`4096..16383`, `WireBand::ConsumerConceptBegin`)**: 12,288 private concept slots encoding in 2 bytes (with `16384+` open for 3+ byte / hash-derived IDs).
- **Composition & combined datetime**: Compose temporal concepts like `Installation { Start { DateTimeYmdSeconds = [2026, 3, 15, 52200] } }` or `Odometer { Start { DateYMD = [2026, 3, 15] } }` (or `UnixTimestampSeconds` for UTC epoch) instead of minting flat compound concept IDs.
- **Explicit scalar units & signedness (`40..191`)**: Every physical scalar declares both its unit/scale and signedness (`U` = ULEB128, `S` = SLEB128) in `Vocabulary.h` — e.g. `DurationSeconds` (U), `LengthMillimeters` (S), `VoltageMillivolts` (S), `CurrentMilliamps` (S), `PowerMilliwatts` (S), `ResistanceMilliohms` (U), `TemperatureCentiKelvin` (U), `TemperatureDeltaCentiKelvin` (S), `PressurePascals` (S), `ConcentrationPpm` (U), `SignalStrengthDeciDbm` (S). Context is expressed via Concepts rather than duplicating unit codes (e.g., `Concept::Impedance` + `ResistanceMilliohms`, `Concept::Humidity` + `FractionUnsigned16`, `Concept::DifferentialPressure` + `PressurePascals`).
- **Normalized fractions (`52..57`)**: Unsigned `FractionUnsigned8/16/32` divide by `255`, `65535`, and `4294967295` (`0..1`); signed `FractionSigned8/16/32` divide by `128`, `32768`, and `2147483648` (`-1..1 - 1 step`). These are not IntegerSignal Q-format fractions.

## Codec (`Codec.h` & `FixedCodec.h`)

`Codec.h` provides caller-buffered `Encoder` and `Decoder` classes with zero dynamic allocation:

- Call `WriteVersion` once before entries, check every write, and call `Finish` to verify all structures are closed. Failed operations leave size and nesting depth unchanged.
- `WriteUnsigned` / `WriteSigned` accept any scalar code in `40..255` (`IsScalarCode`).
- `WriteText`, `WriteByteArray`, and `WriteBytes(code, data, length)` write length-delimited entries in `8..15` (`IsLengthDelimitedCode`), supporting `0..255` bytes and overlapping input/output buffers.
- `WriteUnsignedLayout` / `WriteSignedLayout` write fixed 2-, 3-, or 4-component layouts in `16..39` (`FixedLayoutComponentCount(code)` must match `count`).
- `Decoder::ReadVersion` must be called once before `Next`. Numeric/layout/bytes entries borrow the input buffer; decode values via `ReadUnsigned`, `ReadSigned`, `ReadUnsignedLayout`, or `ReadSignedLayout`.
- `FixedEncoder<capacity>` and `FixedDecoder<capacity>` in `FixedCodec.h` own compile-time-sized storage.

```cpp
FixedEncoder<32> encoder;
if (encoder.WriteVersion(1) != ResultEnum::Success ||
    encoder.BeginStructure(Vocabulary::ConceptEnum::Boot) != ResultEnum::Success ||
    encoder.WriteUnsigned(Vocabulary::NumericEnum::Counter, 42) != ResultEnum::Success ||
    encoder.EndStructure() != ResultEnum::Success ||
    encoder.Finish() != ResultEnum::Success) {
    // Handle failed write.
}
```

## Entry matching & Typed schemas (`Schema.h`)

- `Next<EntryTypeEnum::Numeric, byteCode>(decoder, entry, &codecResult)` reads one entry and reports whether decoding succeeded with matching type and code.
- `Schema::Object<T, version, ...>`, `Schema::Scalar`, `Schema::Structure`, and `Schema::Custom` map plain C++ structs at compile time with zero dynamic allocation. `Schema::Scalar` enforces `IsScalarCode(code)` at compile time.
- `Object::Decode` decodes into a copy and commits atomically; `Object::DecodeInto` and `Schema::ObjectDecoder<Mapping>` decode directly into caller-owned storage without copying the full struct.
- Transport framing and integrity (e.g. SmokeSignals Optical) remain outside CFS.
