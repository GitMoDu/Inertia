# CompactFieldStream tests

Compile and upload the existing `CompactFieldStreamTests` sketch. To fit smaller boards, it runs one profile per upload, selected by `CFS_TEST_PROFILE` at the top of the sketch:

1. Codec semantics, numeric boundaries, structures, errors and fixed buffers.
2. Fixed numeric layouts, UTF-8, byte arrays and typed schema regression.
3. Eight scenario round trips and the simulated snapshot demo.
4. Documents (`LogEntries` and `ErrorReport` including `Extended`, `ExtendedError`, and `Compose`).

The separate `CompactFieldStreamSchemaExample` sketch compares manually and automatically encoded golden bytes and cross-decodes a nested report at 115200 baud. Automatic decoding fills the exposed `Value` of a `Schema::ObjectDecoder` directly, without copying the report back. Schema tests include version, ordering, concept, range and malformed-input failures with unchanged destination values for atomic decoding, plus hosted no-copy decoding and its partial-update failure behavior.

Run all four profiles for the full suite. Each reports its profile and result at 115200 baud; a passed result applies only to the selected profile. The test name is sent before the test runs, making a stall identifiable. Scenario fixtures are stored in program memory on AVR to reduce SRAM use. No additional test project is required.

This test corpus targets the new entry codec:

- The stream starts with one ULEB128 schema version. `Decoder::ReadVersion` must succeed before `Next` may be called.
- The root is implicit and anonymous. Structure begin codes open children; structure end closes one. `StructureBeginId` carries a ULEB128 concept identifier. An ordinary numeric entry can represent a number inside a child.
- `StructureSeparator` closes the current sibling and opens an anonymous sibling at the same nesting depth. It is valid only inside a structure and carries no payload. A named child inside that sibling can provide explicit context; the sibling does not inherit the previous concept.
- Entry codes are partitioned by wire-layout band (`WireBand` in `Model.h`): `0..3` defined metadata (`4..7` reserved meta rejected with `InvalidArgument`), `8..15` length-delimited bytes (`Utf8 = 8`, `ByteArray = 9`), `16..23` 2-component layouts, `24..31` 3-component layouts, `32..39` 4-component layouts, `40..191` standard single-varint scalars, and `192..255` consumer single-varint scalars.
- Because wire framing depends solely on the entry code band, decoders can safely frame and skip unknown future byte payloads (`10..15`), unknown 2/3/4-component layouts (`20..23`, `31`, `35..39`), and unknown/consumer scalars (`40..255`). Concept IDs reserve `0..111` (1-byte standard), `112..127` (1-byte consumer short), `128..4095` (2-byte standard), and `4096..16383` (2-byte consumer).
- Fixed layouts use dedicated numeric codes (`Vector2XY`, `GeoLatLonE7`, `PulsePeriodHighUs`, `RangeMinMax`, `Vector3XYZ`, `EulerCentiDegRPY`, `AccelMmPerS2XYZ`, `GyroMradPerSXYZ`, `MagNanoTeslaXYZ`, `DateYMD`, `Rgb888`, `Vector4XYZW`, `QuaternionQ15XYZW`, `Rgba8888`). Each code is followed directly by its prescribed number of ULEB128 or SLEB128 components. `FixedLayoutComponentCount(code)` returns 2, 3, or 4 for codes in `16..39`, and 0 otherwise.
- Layout tests cover exact signed Euler and quaternion bytes, signed and unsigned endpoints, unsupported codes, mismatched component counts, malformed and truncated data with atomic decoder retry, reader failure atomicity, and fixed buffers. Layout writes require a version.
- `Utf8` and `ByteArray` use a one-byte length and up to 255 raw bytes; text is conventionally UTF-8 without an implicit terminator. Tests cover exact bytes, empty and maximum values, embedded zeroes, overlapping writes, truncation, error atomicity and subsequent entries.
- Decoder tests cover 64-bit identifiers and values, integer boundaries, bounded non-minimal ULEB/SLEB payloads, truncated and overflowing varints, invalid structural depth, and retrying an errored entry without advancing. Encoder tests ensure failed writes leave the stream unchanged and `Finish` rejects an unbalanced tree or a missing version.
- `FixedEncoder<N>` and `FixedDecoder<N>` use their fixed-capacity buffer accessors; the sketch exercises those APIs as well.

Each scenario checks exact wire bytes and every decoded entry:

- Battery and flow: a cell's resistance and state of charge, followed by a flow rate.
- Lamp odometry: boot counter, uptime, on-time and output temperature.
- Drone odometry: boot counter and two motor siblings with index, run time and temperature.
- Lamp and drone boot errors: boot count and one or two error siblings with source and code.
- Configuration update: reporting interval and alarm enable/temperature threshold.
- Vehicle log: session and two sample siblings with elapsed time, signed steering and throttle.
- Lamp snapshot: an implicit root containing an identified `Device`, an identified `Motor`, and an anonymous child with a numeric index and temperature.

A separator replaces an end and an anonymous begin; after each separator the next motor, error or sample concept is represented by a named child of the anonymous sibling. The same temperature numeric code represents an output reading, motor reading or alarm threshold depending on its enclosing context. Additional scenario concepts and numeric codes are local illustrative choices, not a standardized vocabulary. The demo prints the encoded bytes and decoded entries; displayed 64-bit values are truncated to 32 bits because Arduino `Print` has no portable 64-bit integer overload.

```powershell
arduino-cli compile --fqbn arduino:avr:uno --build-property "compiler.cpp.extra_flags=-DCFS_TEST_PROFILE=1" Examples\Testing\UnitTesting\CompactFieldStream\CompactFieldStreamTests
arduino-cli compile --fqbn arduino:avr:uno --build-property "compiler.cpp.extra_flags=-DCFS_TEST_PROFILE=2" Examples\Testing\UnitTesting\CompactFieldStream\CompactFieldStreamTests
arduino-cli compile --fqbn arduino:avr:uno --build-property "compiler.cpp.extra_flags=-DCFS_TEST_PROFILE=3" Examples\Testing\UnitTesting\CompactFieldStream\CompactFieldStreamTests
arduino-cli compile --fqbn arduino:avr:uno --build-property "compiler.cpp.extra_flags=-DCFS_TEST_PROFILE=4" Examples\Testing\UnitTesting\CompactFieldStream\CompactFieldStreamTests
arduino-cli compile --fqbn arduino:avr:uno Examples\Testing\UnitTesting\CompactFieldStream\CompactFieldStreamSchemaExample
```
