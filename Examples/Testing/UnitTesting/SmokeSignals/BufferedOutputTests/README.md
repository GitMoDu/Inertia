# Buffered output tests

This Arduino sketch verifies `SmokeSignals::BufferedOutput<OutputType, Capacity>`:

- Buffer capacity and payload validation (`BufferErrorEnum`), opaque byte copying, busy protection, cancellation, and stable retry bytes.
- Zero-copy payload staging via `BeginPayload()` / `StartPayload(size)`.
- Composition with `SmokeSignals::Optical::MonochromeOutput` and cooperative `SmokeSignals::OutputTask`.
- Zero-copy encoding of both declarative `CompactFieldStream::Schema::Object` (with `Schema::Custom` subtrees) and dynamic `CompactFieldStream::Encoder` documents directly into the output buffer.

It does not use hardware output. Open Serial Monitor at 115200 baud; success prints `RESULT: PASS`.

```powershell
arduino-cli compile --fqbn arduino:avr:uno Examples\Testing\UnitTesting\SmokeSignals\BufferedOutputTests
```
