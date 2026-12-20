# SmokeSignals optical protocol tests

These tests cover the balanced 4B/5B codebook, seeded Fletcher-16 packet framing and bounds, the single-region RGB discovery vector, and mono/RGB round-trip decoding. The sibling `SmokeSignalsOpticalTests` sketch covers output lifecycle and monochrome/parallel equivalence.

```powershell
arduino-cli compile --fqbn arduino:avr:uno Examples\Testing\UnitTesting\SmokeSignals\OpticalProtocolTests
```

Mega builds additionally exercise larger mono/RGB region counts (up to 64 regions / 192 RGB streams).
