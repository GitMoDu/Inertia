# Repeating strip tester

Standalone Arduino sketch for bench-testing `Inertia::Drivers::Light::LedStrip::Transport::Avr::RepeatingBitBangTransport`. Strip geometry and transport configuration live in the local `Device.h`.

## Hardware

Default configuration targets a 16 MHz ATmega328P board (Arduino Uno) with an SK6812 RGBW strip on D4. Set `LedCount` in `Device.h` to match the strip. Any positive active LED count within the transport's size limits is supported; the final repeated tile is shortened when necessary. Provide a suitably rated external LED supply, level shifter, and common ground. The sketch transmits native **GRBW** bytes at low fixed brightness (`16/255`).

Upload `RepeatingStripTester.ino` and open the serial monitor at **115200 baud**. The sketch sends a black frame at startup, then holds each selected frame until the next command:

| Command | Expected result |
|---|---|
| `0` | All LEDs black; repeating mode. |
| `1` | First up to three compact-frame pixels red, green, blue; all others black. |
| `2` | Red at the first pattern pixel and blue at its last pixel (when distinct); the pattern repeats along the strip. |
| `3` | Repeating pattern with red, green, blue and white sections sized to the configured tile. A shortened final tile may not show every section. |
| `4` | Non-repeating mode: white pairs across the compact frame, red at its last pixel, and black padding through the physical strip end. |
| `h` or `?` | Print help. |

LED indices are zero-based starting at data-in. Switch between `2`, `4`, and `2` to exercise both mode transitions (a black frame is pushed before and after each mode change). A rejected transport start or frame push prints an error, lights `LED_BUILTIN`, and halts.
