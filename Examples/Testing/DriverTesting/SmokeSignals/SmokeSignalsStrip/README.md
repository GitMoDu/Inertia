# SmokeSignals strip test

This standalone Arduino Uno test repeatedly sends the ASCII payload `SmokeSignals` (`53 6D 6F 6B 65 53 69 67 6E 61 6C 73`) using the OpticalOutput v1 wire protocol. AndroidEmbedded's sample **OpticalOutput Scanner** can display the opaque bytes; this payload is not an odometry report. The SmokeSignals engine uses MicroPrimitive and does not depend on IntegerRay.

Default hardware: ATmega328P Uno, pin 12, 15 SK6812 GRBW LEDs, 5/40 low/high RGB intensity, white channel off. Set `SMOKE_SIGNALS_STRIP_PIN`, `SMOKE_SIGNALS_STRIP_LED_COUNT`, and `SMOKE_SIGNALS_STRIP_RGBW` at build time as appropriate. Set `SMOKE_SIGNALS_STRIP_RGBW=0` for a GRB RGB strip such as WS2812B. Connect a suitable strip power supply and common ground; do not assume the Uno can power the strip. Follow the strip's electrical and logic-level requirements.

```powershell
arduino-cli compile --fqbn arduino:avr:uno Examples\Testing\DriverTesting\SmokeSignals\SmokeSignalsStrip
arduino-cli compile --fqbn arduino:avr:uno --build-property "build.extra_flags=-DSMOKE_SIGNALS_STRIP_RGBW=0" Examples\Testing\DriverTesting\SmokeSignals\SmokeSignalsStrip
```

Upload the build matching your strip. At 115200 baud the sketch announces the result; it starts after three seconds and repeats after each burst. Send `x` to cancel or stop, and `s` to start again. On a failed black-frame push the sketch refuses to restart; check the hardware and reset. The Arduino bit-bang driver cannot detect a disconnected strip, so a successful local push or completion does not prove that the LEDs lit or the receiver captured a packet.

The default is one RGB region using the whole strip. Set `SMOKE_SIGNALS_LANES` to a power of two from 1 to 64 and `SMOKE_SIGNALS_COLOR_LANES` to 1 for RGB streams, or 0 for mono. Set `SMOKE_SIGNALS_REGION_LEDS` and `SMOKE_SIGNALS_GAP_LEDS` to match your strip. The layout must fit. For example, append `--build-property "build.extra_flags=-DSMOKE_SIGNALS_LANES=4 -DSMOKE_SIGNALS_COLOR_LANES=1"` to the compile command for four RGB regions on the default 15-LED strip. Combine all desired defines into one `build.extra_flags` property.

`IdleDriver.h` keeps the active regions at the selected idle level before the first burst and between repeated bursts. Set `IdleLevel` in the sketch to `IdleLevelEnum::High` (the default, RGB intensity 40) or `IdleLevelEnum::Low` (intensity 5) to compare scanner tracking. Signalling low/high levels and timing within each burst are unchanged; gaps and unused LEDs remain black, and the white channel stays off. The example owns the strip for the entire repeating session; `x` and failures request a black frame and release it. Start the scanner before the burst and aim at the illuminated strip; adjust exposure, distance and configuration as needed. This is a hardware validation example, not a production IntegerRay handover or a guarantee of camera interoperability. LED updates disable interrupts briefly on AVR; actual timing, especially with larger strip lengths, must be checked on the target.

The strip output adapter is also covered by `Examples\Testing\UnitTesting\SmokeSignals\SmokeSignalsOpticalTests`, which runs without a strip.
