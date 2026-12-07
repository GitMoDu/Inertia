# OpticalOutputLed

Minimal standalone 1-lane `Inertia::Components::OpticalOutput` transmitter driving `LED_BUILTIN` (or a configured digital/PWM pin) with **zero `IntegerRay` dependency**.

Transmits the 10-byte OpticalOutput v1 mono-1 (`0x00`) payload (`"Inertia v1"`, 12-byte wire frame including seeded Fletcher-16, nominal duration `6.85 s`) repeatedly with serial controls (`s` = start, `c` = steady alignment, `x` = stop/off, `?` = help) at **115200 baud**.

```powershell
arduino-cli compile --fqbn arduino:avr:uno Examples\Testing\DriverTesting\OpticalOutputLed
```

Override `OPTICAL_LED_PIN`, `OPTICAL_LED_ACTIVE_LOW`, or `OPTICAL_LED_USE_PWM` via build flags if targeting a dedicated PWM LED pin or active-low board LED.
