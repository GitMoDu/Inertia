# OdometryTests

`OdometryTests` validates storage-independent odometry manager behavior against interchangeable typed storage backends. It currently provides a RAM fake, AVR EEPROM journal tests, and STM32F1 Maple internal-flash journal tests. LittleFS and other platform-specific flash backends are not covered yet. It prints one `PASS` or `FAIL` line per check at 115200 baud.

`USE_RAM_EEPROM` is the single backend setting near the top of `OdometryTests.ino`, defaulting to **1 (RAM only)**. It can also be supplied as a build macro. With `1`, manager tests use the RAM fake and all direct physical journal tests are skipped: no device EEPROM/flash reads, erases or writes run. There are seven checks in this mode. With `0`, manager tests use the selected target's physical backend and direct physical checks also run. **This mode is destructive**, and serial metadata warns before tests start. Invalid values, multiple matching physical backends, or selecting `0` without a supported backend are compile-time errors. Earlier revisions ran physical checks even with `1`; use the updated sketch for RAM-only safety. AVR physical tests use the first four journal slots starting at address 0, so reserve that range; Maple uses four 1 KiB pages at the end of the declared flash map, with linked-image overlap checks. Manager failure-injection tests do not write to physical storage. Serial output reports platform/backend metadata, a flushed `RUN` marker before each check, results and durations, and a final summary.

## Checks

- Initialize a new typed odometry record, including odometry tracking start date and installation metrics.
- Load a typed record and increment the lifetime boot count.
- Verify subsecond elapsed-time remainders carry across consume passes.
- Verify uptime and installation metrics are persisted after a periodic update.
- Verify manager handling of rejected save requests and simulated async-save failures. Physical-backend failures are injected by the test adapter before hardware writes; they do not test hardware write failures.
- Verify manager failures report typed reasons.

## Typed persistence model

`OdometryManagerTask<Codec, Store, SaveTask>` works with typed records independently of the persistence medium. The manager owns odometry tracking start date, lifetime boot count, uptime accumulation, and installation callbacks; each backend owns typed record persistence and its medium-specific behavior. Use a distinct `UpdatePeriodMillis` on the codec when an installation needs a different persistence interval.

## Current backends

- **RAM fake:** `TestStore.h` provides a deterministic store for manager policy and failure-injection tests; it does not persist across resets.
- **AVR EEPROM:** `Inertia::Drivers::Storage::Eeprom::VersionedRecordJournalStore` composes Inertia's rotating EEPROM journal with its typed versioned-record wrapper. `AsyncWriteTask` / `StoreSaveTask` accepts a save immediately and rejects additional requests while active; rejected requests are not queued or overwritten. The journal stores checksummed, committed snapshots and rotates across its reserved slots. Only an entirely erased journal region initializes a fresh record. Unsupported versions, invalid records, failed migrations and backend load failures stop the manager without resetting or requesting a save. Register historical codecs after the fixed key: `VersionedRecordJournalStore<CurrentCodec, Capacity, BaseAddress, SlotCount, Key, V1Codec, V2Codec>`; omit the historical types when none exist.
- **STM32F1 Maple flash:** Inertia's `VersionedRecordJournal<...>` composes the generic FlashJournal with the Inertia odometry codec and Maple `InternalFlash`. Pair it with `AsyncVersionedRecordJournalTask` for manager saves; the task advances the journal operation incrementally through scheduler callbacks. The Maple driver is available only on Roger's STM32F1 Maple core.

## AVR EEPROM journal coverage

On supported AVR targets with `USE_RAM_EEPROM=0`, the sketch directly checks that the journal starts empty, typed records round-trip with the expected sequence, corruption of the newest committed payload falls back to the previous valid snapshot, and saves rotate and recover across more than one complete slot cycle. These are physical EEPROM checks; injected hardware interruption is not simulated here. For non-destructive migration and power-loss tests, run the sibling `OdometryCompatibilityTests` sketch. It uses the actual Inertia journal with a RAM byte store, not device EEPROM.

## STM32F1 Maple Mini flash journal coverage

When built with Roger's Maple core for STM32F1 (`ARDUINO_ARCH_STM32F1`, `__STM32F1__`, and without `STM32_CORE_VERSION`), the sketch composes Inertia's typed FlashJournal with its `InternalFlash` adapter. The test reserves four 1 KiB pages at the end of the declared 128 KiB flash map and checks empty state, typed round-trip, recovery after corrupting the newest payload, and rotation across pages. Before journal operations or test-only erase/corruption, the Maple flash driver checks `IsStorageRegionAvailable`, which rejects a region overlapping the linked image. Confirm the board's physical flash capacity and linker configuration before running; the configured maximum is 128 KiB.

STM32 flash journal tests run only with `USE_RAM_EEPROM=0`; manager tests then also use Maple flash. AVR flash journaling beyond this Maple STM32F1 adapter and LittleFS are not covered yet. Common RAM-backed manager tests remain platform-independent.
