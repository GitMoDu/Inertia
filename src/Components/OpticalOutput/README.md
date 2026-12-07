# Inertia Optical Output (Layer 1 Transport v1)

Hardware-independent Layer 1 optical transport for opaque byte payloads (`1..MaxPayloadBytes`). Higher-level application schemas (odometry, telemetry, device identity, errors) live above this layer.

## Physical Line Coding (Direct-NRZ Balanced 4B/5B)

- **Cell period:** `T = 50,000 us` (20 Hz).
- **Direct NRZ (OOK):** `1 = HIGH`, `0 = LOW` (no NRZI differential encoding).
- **Balanced 4B/5B table** (weight 2 or 3, >= 2 transitions per symbol, max flat run <= 4 cells, exact complement symmetry `Encode(n ^ 0xF) == Encode(n) ^ 0x1F`):
  - `0x0..0x7`: `00101`, `00110`, `01001`, `01010`, `01011`, `01100`, `01101`, `01110`
  - `0x8..0xF`: `10001`, `10010`, `10011`, `10100`, `10101`, `10110`, `11001`, `11010`
  - Out-of-band **`T` (Terminate):** `00111` (`0x07`).

## Discovery Preamble (14 cells = 700 ms)

1. **Sync + Hold-Count Version (`1 0 1 0` + `1 x (Version + 1)` + `0`):**
   - For v1: **`1 0 1 0 1 1 0`** (7 cells = 350 ms).
   - Higher versions hold `1` for one additional cell per version before the `0` kick edge (`v2 = 10101110`, `v3 = 101011110`, ...).
2. **Profile (`v1`, 5 cells = 250 ms):**
   - Single balanced 4B/5B nibble: `0x0..0x6` = Mono `1..64` regions; `0x8..0xE` = RGB `1..64` regions (`3 * regions` streams); `0x7`, `0xF` reserved.
3. **Handover (2 cells = 100 ms):**
   - Dark `LOW` (`0`), after which payload nibble 0 begins immediately.

**RGB discovery color cycle:** HIGH cells during discovery cycle `W(7), Y(6), C(3), M(5), G(2), R(4), B(1)` (R=4, G=2, B=1). Sync pulses emit bright `W, Y, C, M` and every RGB profile produces 6-7 HIGH cells across discovery, calibrating at least `000, W, Y, C, M, G, R` (and all 8 colors including `B` on weight-3 profiles).

## Link Frame (0-bit Header, 2-Byte Trailer + `T`)

- Wire data bytes: `[Opaque Payload (N bytes)] [Fletcher-16 LE (2 bytes)]`, where seeded `Fletcher-16` (`s1 = 1, s2 = 0`) covers `Payload[0 .. N-1]` (`Check("123456789") = 27DF`).
- **Nibble-per-stream mapping:** High nibble first per byte; group `g`, stream `s` carries nibble `g * StreamCount + s` encoded via balanced 4B/5B.
- **Termination:** Out-of-band `T` (`00111`) fills all unused trailing streams of the final group (or forms one final all-`T` group if `(2N + 4) % StreamCount == 0`).
- **Trailing pause:** 2 cells (100 ms) dark `LOW`.

## Separation of Responsibilities

- `Inertia::Components::OpticalOutput` (`<InertiaOpticalOutput.h>`): `Packet<MaxPayloadBytes>`, `MonochromeTransmitter<MaxPayloadBytes>`, `ParallelTransmitter<Lanes, MaxPayloadBytes, Rgb>`.
- `IntegerRay::OpticalOutput` (`<IntegerRayOpticalOutput.h>`): `Levels`, `RayDrawer`, `MonochromeRayDrawer`, `EngineTransmitter`.
- `AndroidEmbedded`: `com.dogecoding.android_embedded.inertia.components.optical_output`.
