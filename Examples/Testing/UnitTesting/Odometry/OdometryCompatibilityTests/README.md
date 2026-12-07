# OdometryCompatibilityTests

Open `OdometryCompatibilityTests.ino`, select an Arduino target (Uno supported), upload and open Serial Monitor at **115200 baud**. The suite runs once after a two-second delay and prints 13 checks followed by `RESULT: PASS` or `RESULT: FAIL` and counts. Each check starts with a `RUN:` line that is flushed before the check executes, followed by its `PASS:`/`FAIL:` result and duration. If output stops, retain the final `RUN:` line; preceding passes alone do not establish a complete run. The whole suite should finish in seconds, not minutes, on a 16 MHz Uno.

**RAM only: no EEPROM/flash erases, writes, LED drivers or external hardware.** Uploading still replaces the board's sketch. Unlike the older `OdometryTests` sketch, this suite never selects a physical persistence backend.

The tests compose the real Inertia EEPROM journal, typed record wrapper, checked codec registry, asynchronous save task and Inertia odometry manager over a 256-byte controllable byte store. Synthetic v1/v2/v3 schemas exercise a widened metric and an added field; they are not production historical formats.

## Checks

- An erased reserved region is empty; bytes outside it are ignored. Non-erased incomplete data is not empty.
- Fresh boot initializes once; reboot increments the boot count and preserves metrics.
- A two-step migration preserves date, 64-bit boot count/uptime and installation data, initializes the new field, writes the current version on boot and survives another reboot.
- A newer unknown version blocks boot even when an older supported snapshot exists. Unregistered historical versions also block boot.
- An explicitly unavailable read, malformed envelope lengths, inconsistent inner size, checksum damage and rejected migration report typed errors. No reset callback, boot callback, write request or byte mutation occurs on failed loads.
- Physical corruption of the newest slot falls back to the preceding valid committed snapshot. If none survives, boot stops without writing.
- Power loss is simulated before the first byte and after every byte write in a migration, including commit, with all slots occupied and the target slot being reused. Recreated storage recovers either the old snapshot or the fully committed new one, never a partial record, and a subsequent save succeeds.
- An interrupted first save is non-empty and cannot silently reset counters.
- An injected asynchronous migration-save failure reports `SaveFailed`, keeps odometry inactive and leaves the old committed record recoverable.

With the fixed 64-byte test capacity, the migration test covers **77 interruption positions**, and first-save testing covers **75 incomplete positions**. Slots, capacity and key are shared by all synthetic versions, independently of native record size. Tests use counters larger than 32 bits to catch accidental narrowing.

The public `CodecRegistry<CurrentCodec, HistoricalCodecs...>` rejects duplicate versions and missing consecutive migration registrations at compilation. The hardware `VersionedRecordJournalStore` accepts historical codecs after its fixed key argument.

On the Uno, `AvrCompileChecks.h` also compile-checks the hardware `VersionedRecordJournalStore` migration signature without constructing hardware devices or running the hardware API.

## Limits

The byte store completes writes immediately; it models byte-level loss/failure, not AVR electrical behavior or timer timing. The reported-unavailable case is a test adapter, not fault detection added to AVR's byte-read hardware API. Run the separate Inertia `FlashJournalTest` sketch for RAM-flash format/status, page rotation, interruption and ownership checks. The updated `OdometryTests` defaults to RAM-only operation; its `USE_RAM_EEPROM=0` mode still contains destructive physical-backend tests and must not run on an installation holding valuable data.

Native odometry records are ABI-dependent. This suite is usable on AVR and in a host harness, but does not assert that host and AVR struct bytes are interchangeable. Physical power cuts, brownout behavior and stack headroom on the real installation remain bench checks.
