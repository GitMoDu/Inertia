# Versioned journals

A schema version and a journal's physical identity are separate. The application must explicitly choose and retain its original `VersionedRecord::Envelope<Capacity>` reservation, storage region, slot geometry and checksum key/seed across all record-schema upgrades. Deriving these from `sizeof(CurrentRecord)` can make historical entries undiscoverable before a codec is called. Every registered record must fit the original reserved capacity. Expanding the reservation is a new physical layout and requires an application-managed data reset; the journal does not migrate or automatically reset it. Changing ABI likewise requires an application-managed reset unless compatibility is independently assured.

Compile-time checks compare schemas with the capacity configured in the current build; they cannot detect that an application changed that constant since an earlier release. Keeping the original reservation unchanged is an application responsibility.

## Codec registration

Use `VersionedRecord::CodecRegistry<CurrentCodec, HistoricalCodec1, HistoricalCodec2>` as the typed journal's dispatcher. With no historical formats, use `CodecRegistry<CurrentCodec>`. The registry exposes `MaximumRecordSize` and checks unique versions and complete consecutive migration chains at compilation. EEPROM, flash and FRAM typed journals reject compilation if any registered record exceeds the explicitly configured fixed envelope capacity. Custom dispatchers must expose an accurate `MaximumRecordSize`. Choose and retain the reservation independently of all schema sizes; using `MaximumRecordSize` itself as the capacity would silently change the physical layout on upgrade. Each historical codec supplies its exact old `StorageType`, `HeaderType`, `FormatVersion`, `Decode`, `NextCodec` and `MigrateToNext(source, destination)`. Existing `Codec<Record, HeaderStruct, Version>` provides encoding and validation.

Migration validates historical bytes before applying conversions. A conversion returning false reports `MigrationFailed`. Loading is read-only and returns a RAM record; saving with the current codec creates a new committed journal snapshot. Do not edit historical structs when adding fields to the current schema. Native structs retain their original ABI/endianness requirements; the canonical header does not make arbitrary payloads portable.

## Expanding the reservation

If a new schema does not fit, compilation fails while the original reservation is retained. Increasing the reservation changes the physical layout and requires a data reset managed by the application. The application must explicitly provision the new region, handle any old data and coordinate overlapping allocations or flash erase units; the library does not automatically erase, relocate or transfer ownership of existing data. Do not treat a changed layout as a normal schema migration or overwrite nonempty storage without an authorized reset.

## Load outcomes

EEPROM, flash and the FRAM journal distinguish:

- `Loaded`: newest valid committed snapshot (a damaged/uncommitted latest slot may be skipped in favor of a previous valid one).
- `Empty`: no valid snapshot and **every byte in the reserved region is erased (`0xFF`)**.
- `NoValidSnapshot`: no valid snapshot, but the region is not erased; this includes corrupt, mismatched-key, foreign-layout and interrupted-first-save data.
- Flash and FRAM additionally report `StorageUnavailable` when their backend rejects a required access.

Existing status values are retained; `Empty` is appended. Typed `VersionedRecordJournal::LoadResult` exposes `IsEmpty()` separately from `HasRecord()`, and retains separate `JournalStatus` and `CodecStatus`. Only `IsEmpty()` is safe evidence for automatic first-use initialization. Never treat every `!HasRecord()` as fresh storage. A committed unknown schema is returned as `UnsupportedVersion`, not silently replaced with an older supported snapshot.

All three raw journals refuse saves when no valid snapshot exists and the region is nonempty; flash incremental saves report `NoValidSnapshot`. The application owns recovery and reset authorization. In particular, interrupted first-use initialization can need deliberate maintenance. A valid older snapshot is returned as `Loaded` even if a newer slot was damaged: this can roll back odometry, and the current API does not report that fallback or distinguish corruption from an interrupted write. Subsequent saves may overwrite damaged slots. Raw EEPROM and flash saves do not check whether a checksum-valid latest snapshot has a supported schema; callers must check the typed load result before writing. EEPROM's byte-read interface has no transport-error channel; checksum validation catches detectable damage but cannot distinguish an all-`0xFF` read fault from erased storage. Fletcher checksums can also miss some multi-bit or correlated corruption.

## FRAM journal

`Drivers/Storage/Fram/Journal.h` provides `Journal<Envelope, CapacityBytes, BaseAddress, SlotCount, Key>` over a started `IFramDriver`, and `VersionedRecordJournalStore<CurrentCodec, EnvelopeCapacity, CapacityBytes, BaseAddress, SlotCount, Key, LegacyCodecs...>`. Construct the raw journal with the driver, then the typed store with the journal. Include `Drivers/Storage/Fram/AsyncVersionedRecordJournalTask.h` and use `AsyncVersionedRecordJournalSaveTask<Store>` with `OdometryManagerTask` for scheduled writes. Each scheduler step performs a synchronous single-byte driver write; this is incremental, not nonblocking I2C.

At least two fixed slots are required. The journal rotates slots, invalidates the target marker, writes a sequence and checksummed payload, commits last, and verifies the result. It rejects saves if the region is neither loaded nor entirely `0xFF`, or if a required read fails. The typed store additionally refuses saves when the latest record cannot be decoded or migrated; the raw journal cannot enforce codec compatibility. FRAM is not guaranteed to be erased when new: provision a reserved region deliberately before first use, and never automatically erase nonempty data. An interrupted first save can require explicit recovery. The journal and driver must outlive an in-flight operation; separate instances using the same physical region need external coordination. Supply the actual device capacity and reserve the complete configured range.

The safety model assumes a single writer, byte writes that do not alter unrelated addresses, and a functioning driver that reports access failures; checksums cannot detect every possible corruption. The journal does not make the older `CircularStore` or `StructStore` transactional. Version changes still require registered codecs, fixed geometry and capacity for every historical record; expansion requires an application-managed data reset as described above. Verify electrical brownout behavior on the target hardware.

## Tests

The fault-injection tests model interruption at each write and selected partial-bit outcomes for the affected byte or flash half-word. They also flip each bit in the older and newest committed record's sequence, meaningful payload, checksum and marker, and check recovery or refusal when no valid snapshot remains. They include failures where a commit marker reaches its final value even though the write reports failure: after restart, that committed record can be visible. Flash tests also model partially erased pages. The model assumes unrelated storage is not changed, writes complete in order, and reads are reliable; it does not model every possible torn value, erase pattern, checksum collision, voltage-dependent peripheral behavior or failure affecting unrelated cells. Hardware brownout behavior still needs separate validation.

- `Examples/Testing/UnitTesting/Storage/FramJournalRamTests`: Arduino RAM-driver migration and interruption regression; uploading replaces the current sketch, but the test does not write EEPROM or external storage.
- `examples/Testing/UnitTesting/Storage/FlashJournalTest`: RAM-flash regression sketch, including torn programming, partial page erases, erased/incomplete/unavailable status and typed migration checks. Its independent checksum fixture requires the Arduino Fletcher library. No physical flash required.
- `Examples/Testing/UnitTesting/Odometry/OdometryCompatibilityTests`: RAM EEPROM byte-store integration sketch. Exercises two-step migration, typed boot policy, read/save failures, interrupted and torn writes, including first saves and rotated slots.
- `examples/Testing/UnitTesting/Storage/EepromStoreTest`: existing physical EEPROM tests; **destructive**, not suitable for a deployed device holding data.
