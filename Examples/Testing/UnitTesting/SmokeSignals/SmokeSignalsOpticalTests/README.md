# SmokeSignals optical tests

This Arduino sketch groups optical output, scheduled task and strip adapter checks. It verifies scheduler-driven completion, cancellation and failures, all balanced 4B/5B symbols, a Fletcher golden vector and 256 packets against an independent checksum calculation. It also exercises discovery, payload, checksum and termination waveforms across clock wrap; equivalence between monochrome and one-lane parallel drivers for several binary payload sizes; start, cancellation and failure handling; RGB and RGBW strip frames, region gaps and the output-to-strip-adapter path. Uno tests mono and RGB profiles with 1, 2 and 4 regions; Mega also tests 8, 16, 32 and 64 regions. No LED is needed. Upload to the board and open Serial Monitor at 115200 baud: success prints `RESULT: PASS`; a failure prints its line number.

```powershell
arduino-cli compile --fqbn arduino:avr:uno Examples\Testing\UnitTesting\SmokeSignals\SmokeSignalsOpticalTests
arduino-cli compile --fqbn arduino:avr:mega Examples\Testing\UnitTesting\SmokeSignals\SmokeSignalsOpticalTests
```

These tests verify logical levels and lifecycle, not physical LED timing or reception.
