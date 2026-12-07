# OpticalOutputTest (Standalone Inertia)

Pure `Inertia::Components::OpticalOutput` unit tests with **zero `IntegerRay` dependency**. Covers 4B/5B encoding, v2/Fletcher-16 packet framing and bounds, 1-lane `MonochromeTransmitter` / `ParallelTransmitter` equivalence, the exact README single-region RGB (`0x68`) discovery and payload waveform vector, and mono/RGB round-trip decoding.

```powershell
arduino-cli compile --fqbn arduino:avr:uno Examples\Testing\UnitTesting\OpticalOutput\OpticalOutputTest
```

Mega builds additionally exercise larger mono/RGB region counts (up to 64 regions / 192 RGB streams).
