# Versioned journals

A schema version and a journal's physical identity are separate. Reserve a fixed `VersionedRecord::Envelope<Capacity>` and keep its capacity, storage region, slot geometry and checksum key/seed unchanged across record-schema upgrades. Deriving these from `sizeof(CurrentRecord)` can make historical entries undiscoverable before a codec is called. Every registered record must fit the reserved capacity. Growing that capacity or changing ABI requires a separate physical-layout migration.

## Codec registration

Use `VersionedRecord::CodecRegistry<CurrentCodec, HistoricalCodec1, HistoricalCodec2>` as the typed journal's dispatcher. With no historical formats, use `CodecRegistry<CurrentCodec>`. The registry exposes `MaximumRecordSize` and checks unique versions and complete consecutive migration chains at compilation. Each historical codec supplies its exact old `StorageType`, `HeaderType`, `FormatVersion`, `Decode`, `NextCodec` and `MigrateToNext(source, destination)`. Existing `Codec<Record, HeaderStruct, Version>` provides encoding and validation.

Migration validates historical bytes before applying conversions. A conversion returning false reports `MigrationFailed`. Loading is read-only and returns a RAM record; saving with the current codec creates a new committed journal snapshot. Do not edit historical structs when adding fields to the current schema. Native structs retain their original ABI/endianness requirements; the canonical header does not make arbitrary payloads portable.

## Load outcomes

EEPROM and flash raw journals now distinguish:

- `Loaded`: newest valid committed snapshot (a damaged/uncommitted latest slot may be skipped in favor of a previous valid one).
- `Empty`: no valid snapshot and **every byte in the reserved region is erased (`0xFF`)**.
- `NoValidSnapshot`: no valid snapshot, but the region is not erased; this includes corrupt, mismatched-key, foreign-layout and interrupted-first-save data.
- Flash additionally reports `StorageUnavailable` when its backend rejects access to the region.

Existing status values are retained; `Empty` is appended. Typed `VersionedRecordJournal::LoadResult` exposes `IsEmpty()` separately from `HasRecord()`, and retains separate `JournalStatus` and `CodecStatus`. Only `IsEmpty()` is safe evidence for automatic first-use initialization. Never treat every `!HasRecord()` as fresh storage. A committed unknown schema is returned as `UnsupportedVersion`, not silently replaced with an older supported snapshot.

These policies do not prevent an explicit caller from saving over invalid storage: journal `Save` is a primitive, and the application owns recovery/reset authorization. In particular, interrupted first-use initialization can need deliberate maintenance. EEPROM's byte-read interface has no transport-error channel; checksum validation catches detectable damage but cannot distinguish an all-`0xFF` read fault from erased storage.

## Tests

- `examples/Testing/UnitTesting/Storage/FlashJournalTest`: RAM-flash regression sketch, including erased/incomplete/unavailable status and typed migration checks. No physical flash required.
- `Examples/Testing/UnitTesting/Odometry/OdometryCompatibilityTests`: RAM EEPROM byte-store integration sketch. Exercises two-step migration, typed boot policy, read/save failures and power cuts at every migration byte boundary, including rotated slots.
- `examples/Testing/UnitTesting/Storage/EepromStoreTest`: existing physical EEPROM tests; **destructive**, not suitable for a deployed device holding data.
