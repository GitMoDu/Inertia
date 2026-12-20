# CompactFieldStream tests

Compile and upload the existing `CompactFieldStreamTests` sketch. To fit smaller boards, it runs one profile per upload, selected by `CFS_TEST_PROFILE` at the top of the sketch:

1. Codec semantics, numeric boundaries, structures, errors and fixed buffers.
2. Fixed numeric layouts, UTF-8, byte arrays and typed schema regression.
3. Eight scenario round trips and the simulated snapshot demo.

The separate `CompactFieldStreamSchemaExample` sketch compares manually and automatically encoded golden bytes and cross-decodes a nested report at 115200 baud. Automatic decoding fills the exposed `Value` of a `Schema::ObjectDecoder` directly, without copying the report back. Schema tests include version, ordering, concept, range and malformed-input failures with unchanged destination values for atomic decoding, plus hosted no-copy decoding and its partial-update failure behavior.

Run all three profiles for the full suite. Each reports its profile and result at 115200 baud; a passed result applies only to the selected profile. The test name is sent before the test runs, making a stall identifiable. Scenario fixtures are stored in program memory on AVR to reduce SRAM use. No additional test project is required.

This test corpus targets the new entry codec:

- The stream starts with one ULEB128 schema version. `Decoder::ReadVersion` must succeed before `Next` may be called.
- The root is implicit and anonymous. Structure begin codes open children; structure end closes one. `StructureBeginId` carries a ULEB128 concept identifier. An ordinary numeric entry can represent a number inside a child.
- `StructureSeparator` closes the current sibling and opens an anonymous sibling at the same nesting depth. It is valid only inside a structure and carries no payload. A named child inside that sibling can provide explicit context; the sibling does not inherit the previous concept.
- Numeric codes begin at 4 with `Utf8` and `ByteArray`; scalar entries start at 6 and use a one-byte code followed by one ULEB128 or SLEB128 value. The decoder exposes scalar payloads as opaque bytes, so unknown scalar codes can be skipped. Consumers interpret signedness from their vocabulary.
- Fixed layouts use dedicated numeric codes (`Vector2XY`, `Vector3XYZ`, `Vector4XYZW`, `EulerRollPitchYaw`, and `QuaternionXYZW`). Each code is followed directly by its two, three, or four ULEB128 or SLEB128 components, with no metadata marker, component count, per-axis codes, or concept lookup. `FixedComponentCount(code)` returns the component count, or zero for other codes; writers require a matching explicit count. `Decoder::Next` identifies these known codes and returns a layout entry with its code, component count, and borrowed encoded payload. Layout readers require the matching count. Unknown numeric codes are treated as scalars, so unknown future multi-value or length-delimited codes cannot be skipped safely.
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
arduino-cli compile --fqbn arduino:avr:uno Examples\Testing\UnitTesting\CompactFieldStream\CompactFieldStreamSchemaExample
```
