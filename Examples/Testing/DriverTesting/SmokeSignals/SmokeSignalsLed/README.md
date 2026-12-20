# SmokeSignals LED example

Repeats a monochrome SmokeSignals transmission using `LED_BUILTIN`, with a three-second pause between bursts. The output driver uses a digital pin and needs neither IntegerRay nor a strip. Define `SMOKE_SIGNALS_LED_PIN` or set `SMOKE_SIGNALS_LED_ACTIVE_LOW` to 1 for a different LED. Errors are printed at 115200 baud and stop the test.

```powershell
arduino-cli compile --fqbn arduino:avr:uno Examples\Testing\DriverTesting\SmokeSignals\SmokeSignalsLed
```

Keep the loop responsive: missed signalling deadlines fail the transmission. A locally completed burst does not confirm reception.
