# SmokeSignals

SmokeSignals is Inertia's family of signalling components for finite, opaque byte payloads over simple, potentially slow, one-way physical channels. It is intended for occasional reports, not a live link. Local output completion means transmission and backend cleanup finished; it does not confirm that a receiver received or decoded the payload. Embedded optical reception is planned, not yet implemented.

Synchronous-driver optical outputs are available for one monochrome lane and for parallel monochrome or RGB lanes. The broader output contract is still being refined. SmokeSignals owns its signalling engine and uses MicroPrimitive for the Fletcher checksum and 4B/5B codec. SmokeSignals lifecycle types live in `SmokeSignals/Model.h`; optical-specific errors live in `SmokeSignals/Optical/Model.h`. An acoustic model will be defined with an actual acoustic backend, not speculated in advance.

## Boundaries

- SmokeSignals outputs accept bytes without knowing about odometry, report schemas, installations, or retry policy. Optical and acoustic outputs own their respective framing, signalling, and timing. Audible and ultrasonic output can share the acoustic family where appropriate; their physical designs are not yet specified.
- A future embedded optical input should decode opaque payloads independently of application schemas, using interchangeable sensor drivers such as a GPIO-connected photodiode circuit or a lux sensor. Sensor acquisition and capabilities belong in the driver; discovery, timing, decoding, and checksum validation belong in the optical input. Sensor suitability and supported profiles must be established by real hardware tests; a single light sensor must not be assumed to receive every parallel or RGB profile.
- Odometry remains focused on measurement, persistence, and installation-specific extension points. Generic structured documents are authored directly with [CompactFieldStream](../CompactFieldStream/README.md) (either via `Encoder` or `Schema::Object`) and passed as opaque bytes to SmokeSignals.
- `SmokeSignals::BufferedOutput<OutputType, Capacity>` owns a fixed payload buffer so callers can copy or encode payloads directly into the buffer (`BeginPayload()` / `StartPayload(size)` or `Start(bytes, size)`) and retry without re-encoding, while keeping SmokeSignals independent of CompactFieldStream, odometry, and application schemas.
- IntegerRay remains a peer strip drawing engine. A consumer-owned or separate optional integration may depend on both libraries and must manage exclusive access, any required frame confirmation, and restoration. Neither core depends on the other.
- HomeLight and its installations configure and compose lamp-oriented assemblies, startup policy, and installation-specific record schemas.

See the [optical wire protocol](Optical/Protocol/README.md) for current framing details and [buffered output tests](../../../Examples/Testing/UnitTesting/SmokeSignals/BufferedOutputTests/README.md) for CompactFieldStream and retry composition examples.

## Proposed compile-time output contract

Backends need not inherit from a base class. The following operations describe the intended common surface; concrete backend error types and details remain backend-specific.

- `using ErrorType = ...;` exposes the backend's error enum/type so wrappers like `OutputTask` and `BufferedOutput` can forward `GetLastError()` directly.
- `Start(const uint8_t* bytes, uint16_t size)` returns `StartResultEnum`: `Accepted`, `Busy`, or `Rejected`. A start while active or cancelling returns `Busy` without interrupting the transmission or overwriting its diagnostics. An inactive backend may reject a request and exposes the reason separately.
- `Update(uint32_t nowMicros)` advances transmission and any cleanup. Timestamps use the same monotonic microsecond clock for a transmission, with unsigned 32-bit wraparound. The caller must update often enough for the backend's timing requirements.
- `GetState()` returns `StateEnum`. Accepted work is `Active`, then reaches `Completed` or `Failed`; cancellation may pass through `Cancelling` and reaches `Cancelled` or `Failed` once cleanup is finished. `Idle`, `Completed`, `Failed`, and `Cancelled` are not active. Rejected starts do not replace the state of the previous operation.
- `Cancel()` requests cancellation of active work. Continue calling `Update` while cancellation or cleanup is pending. Further cancellation requests while cancelling and cancellation of an inactive backend have no effect. Completion, failure, and cancellation are terminal only after the backend has relinquished acquired resources or reported that cleanup failed.
- The backend exposes its last transport failure separately from the lifecycle state and from report encoding errors. A successful new start clears the previous transport failure; a rejected start replaces it with the rejection reason even though the previous lifecycle state remains unchanged.

For an accepted start, the caller keeps the payload memory valid and unchanged until the backend reaches a terminal state. Even if cleanup fails, the backend must stop accessing the buffer before reporting a terminal state. A backend may copy the payload internally, but callers must not depend on earlier release. For a busy or rejected start, the backend does not retain the supplied buffer. Each backend documents its size limits, timing requirements, and failure details.

The [Arduino optical tests](../../../Examples/Testing/UnitTesting/SmokeSignals/SmokeSignalsOpticalTests/README.md) exercise this lifecycle with a simulated output driver.

## Buffered output and retries

Include `<InertiaSmokeSignals.h>` (or `<Components/SmokeSignals/BufferedOutput.h>`) and construct `BufferedOutput<OutputType, Capacity>` around any SmokeSignals output or `OutputTask`.

- `Start(bytes, size)` / `Start(PayloadView)` copies opaque bytes into the internal buffer and forwards to the underlying output.
- `BeginPayload()` / `StartPayload(size)` exposes the internal buffer directly when idle so encoders such as `CompactFieldStream::Encoder` or `CompactFieldStream::Schema::Object::Encode` can serialize zero-copy without allocating a second buffer.
- `Retry()` re-transmits the last staged payload without re-encoding, including after transient backend rejection or failure.
- `GetBufferError()` (`BufferErrorEnum`) reports local buffer validation issues (`InvalidPayload`, `BufferTooSmall`, `NoPayload`) separately from backend `GetLastError()`.

## Scheduled output

For normal cooperative use, include `<Components/SmokeSignals/OutputTask.h>` and construct `OutputTask<OutputType> task(scheduler, output)` with an idle output. If TaskScheduler is included earlier, define `_TASK_OO_CALLBACKS` before its first include. Call `task.Start(bytes, size)`, `task.Cancel()`, `task.GetState()` and `task.GetLastError()`; call `scheduler.execute()` frequently in the application loop. The task advances the output every 1 ms using `micros()`, starts on accepted work, and disables itself only after completion, failure, or cancellation cleanup. It does not own the output, scheduler, driver, or payload: all must remain valid for their required lifetimes. Access backend-specific diagnostics through the output. Do not separately start, update, or cancel the output while the task manages it; do not destroy the task or stop the scheduler until work has reached a terminal state.

To combine cooperative scheduling with payload buffering and retries, wrap the `OutputTask` in `BufferedOutput<OutputTask<OutputType>, Capacity>`: calls to `Start`, `StartPayload`, and `Retry` schedule the task automatically.

Scheduling is cooperative, not a real-time guarantee. For optical v1, cells are 50 ms with a maximum 12.5 ms late step; callback interval, scheduler latency, and blocking work must fit that budget. Other backends may have different timing requirements. A delayed callback can still fail with `TimingOverrun`. The standalone output API remains available for applications using another scheduler or execution model.

## Monochrome optical output

Include `<InertiaSmokeSignals.h>` and construct `Optical::MonochromeOutput<MaxPayloadBytes>` with an `Optical::IMonochromeDriver` reference. It uses the same v1 signalling engine as the single-lane monochrome parallel output while preserving a simple boolean driver interface. The output copies the payload and uses the existing v1 framing and timing. The shared conservative buffer lifetime rule above still applies. Payloads must contain 1 through `MaxPayloadBytes` bytes. The balanced 4B/5B codebook is protocol-specific; MicroPrimitive's standard codebook has different symbols.

The driver must outlive the output. The interfaces are non-owning and must not be deleted through an interface pointer. The synchronous driver implements `bool BeginOpticalOutput()`, `bool WriteOpticalLevel(bool high)`, and `bool EndOpticalOutput()`. `BeginOpticalOutput` acquires resources; failure must leave none acquired. `WriteOpticalLevel` applies the logical signal level before returning, and is called only on the first update or a level change. `EndOpticalOutput` attempts to switch off and release resources before returning, including after cancellation or failure. If it returns false, cleanup has failed and the application must recover the physical output before reuse; a later `BeginOpticalOutput` must reject if resources remain unavailable. Driver operations must finish promptly enough to meet signalling deadlines. A successful write is a synchronous application of the level, not merely a queued request. Drivers requiring asynchronous black-frame confirmation or restoration need a different integration, not this synchronous interface.

When using the task-free API, call `Update(micros())` promptly and frequently from the same clock through terminal state, including after `Cancel`. The first update starts the signal; late signalling steps fail with `TimingOverrun`. A driver write failure is `WriteFailed`; `HasCleanupFailed()` also reports cleanup failure if both transmission and cleanup fail. `GetLastError()` retains the primary failure, or `CleanupFailed` when cleanup is the only failure. A busy start leaves active diagnostics unchanged. None of these methods are safe to call concurrently without external synchronization.

## Parallel optical output

`Optical::ParallelOutput<Lanes, MaxPayloadBytes, LaneMode>` takes an `Optical::IParallelDriver` reference and provides the same lifecycle for 1, 2, 4, 8, 16, 32, or 64 regions. `Optical::LaneModeEnum::Monochrome` (the default) carries one stream per region; `Optical::LaneModeEnum::Rgb` carries three independent streams per region. For example, `Optical::ParallelOutput<4, 16, Optical::LaneModeEnum::Rgb>` selects four RGB regions with a 16-byte maximum payload. The lane count and payload capacity remain numeric sizes. The existing OpticalOutput v1 discovery, framing, checksum, timing, and termination remain unchanged. The payload is copied internally.

The parallel driver's synchronous `WriteOpticalLanes(const uint8_t* masks, uint8_t count)` receives exactly `Lanes` masks valid only for the call. Bits 2, 1, and 0 denote high red, green, and blue; monochrome masks are 0 or 7. The driver must render all regions as one frame. It must not retain the pointer. `BeginOpticalOutput` and `EndOpticalOutput` have the same acquisition and cleanup requirements described above. The optional `Components::SmokeSignals::Optical::ParallelStripAdapter` converts lane masks into RGB or RGBW strip frames, with configurable region size, black gaps, brightness and native channel order. `MonochromeStripAdapter` uses the same renderer for a single monochrome region. Both delegate physical output to a strip transport whose `Push` must complete synchronously. A failed black-frame cleanup is latched and requires recovery before reuse. These adapters do not coordinate ownership with another strip engine.

See the [LED example](../../../Examples/Testing/DriverTesting/SmokeSignals/SmokeSignalsLed/README.md), [Uno strip test](../../../Examples/Testing/DriverTesting/SmokeSignals/SmokeSignalsStrip/README.md), and [optical tests](../../../Examples/Testing/UnitTesting/SmokeSignals/SmokeSignalsOpticalTests/README.md). The strip example can emit mono and RGB profiles to the AndroidEmbedded sample scanner. Logical waveform tests do not establish physical timing or receiver interoperability on a particular device.

## Seeded packet identity (planned)

Do not add a general identity header to application payloads. Evaluate replacing the current seeded Fletcher-16 checksum (not a CRC) with a CRC having at least 32 bits of internal state and a defined 16-bit wire result. Each purpose selects a known, stable initial seed/state; no seed is transmitted and the checksum trailer remains two bytes. SmokeSignals remains unaware of lamp or drone schemas; consumers configure their purpose and scanners maintain a registry of known purposes and seeds. This is format recognition, not device authentication.

The receiver must validate the complete payload and tag against its registered seeds, dispatch only a unique match, and reject unknown or ambiguous matches. It cannot recognize a purpose from the first bytes alone. A 32-bit state does not provide 32-bit identity strength when only 16 bits are transmitted: seed collisions and false acceptance remain possible. For an unrelated uniformly random 16-bit tag and K candidate seeds, acceptance probability is at most K/65536, not 1/2^32. Structured corruption requires separate analysis.

MicroPrimitive supplies a configurable CRC and CRC-32C, but the polynomial and 32-to-16-bit projection are not selected yet. CRC seed effects are linear and depend on packet length: under a linear projection, a colliding seed pair at a given length collides for every payload of that length. Check the registry across all supported lengths, rather than only testing sample payloads. Simple truncation does not inherit the full CRC-32 error-detection guarantees; evaluate single-bit, burst, nibble-swap and optical lane-orientation errors, length limits, and AVR cost. Specify polynomial, reflection, initial-state representation, final XOR, projection and trailer byte order with cross-language golden vectors before adoption.

Current optical v1 continues to use Fletcher-16 unchanged. Replacing it requires a distinguishable protocol version/profile and coordinated receiver changes; do not silently reinterpret existing v1 packets or use a permissive checksum fallback.

## Development plan

1. Evaluate and select seeded packet identity as described above, then implement configuration and receiver matching with golden vectors, registry collision checks and corruption tests. Keep the two-byte trailer with no general identity header.
2. Migrate IntegerRay and HallLamp consumers off the removed legacy optical API. Put any integration depending on both peers in the consumer or a separate integration library; retain no optical or odometry code in IntegerRay core. Verify exclusive handover, frame confirmation, restoration and selectable idle-level repeating sessions on hardware.
3. HomeLight defines its lamp payload schema and stable purpose seed after the checksum design is selected. Compose odometry output with installation startup policy and migrate the receiver together. A drone boot-error payload uses its own stable purpose seed and schema.
4. Design acoustic framing and timing for a real backend, then exercise the common output contract.
5. Design and implement embedded optical input for a concrete sensor and use case. Evaluate GPIO photodiode circuits and lux sensors, sampling rate and latency, calibration, ambient light, timing recovery, supported profiles, bounded buffers, and explicit sensor and decoding errors. Define the input lifecycle and payload ownership from that use case, then test decoding and checksum failures and verify interoperability with an optical output on real hardware.
6. Explore additional protocol profiles using on-off keying (OOK) and frequency-shift keying (FSK) for acoustic output and, where useful, optical output. Define framing, timing, hardware and receiver requirements for concrete use cases, and verify interoperability on real hardware.
