# DS18B20 LED status example

Minimal board-agnostic DS18B20 hardware example that reports acquisition status through `LED_BUILTIN` blink codes instead of serial logging. Because it does not use `Serial` for output, it works directly with UART OneWire even on single-UART boards such as Arduino Uno, Nano, and Pro Mini.

## Wiring

- **UART mode (`DS18B20_USE_UART = 1`, default):** Uses `Serial1` when available, otherwise `Serial`. Connect sensor data directly to RX, Schottky diode anode to data and cathode (stripe) to TX, and one pull-up (typically 4.7 kOhm) from data to VCC. Never tie push-pull TX directly to data. On single-UART boards, temporarily disconnect the sensor from RX while uploading if the bootloader cannot sync.
- **Bitbang mode (`DS18B20_USE_UART = 0`):** Connect sensor data and pull-up to `DS18B20_DATA_PIN` (default pin 3 on AVR, pin 27 otherwise).

Power the DS18B20 externally with common ground (single sensor on the bus).

## Configuration

Override before compiling if needed:

- `DS18B20_USE_UART` — `1` for UART OneWire (default), `0` for bitbang
- `DS18B20_UART_SERIAL` — serial port instance (default `Serial1` if available, else `Serial`)
- `DS18B20_DATA_PIN` — bitbang data pin
- `DS18B20_LED_PIN` — status LED pin (default `LED_BUILTIN`)
- `DS18B20_LED_ACTIVE_LOW` — set to `1` for active-low built-in LEDs

## LED blink codes

Repeated every 3 seconds:

| Blinks | Meaning |
|---|---|
| Off | Waiting for first acquisition |
| 1 | Valid temperature reading |
| 2 | No sensor presence (`Error::NoPresence`) |
| 3 | Bus transport error (`Error::Transport` — wiring, pull-up, diode, or echo failure) |
| 4 | Scratchpad CRC or invalid reading (`Error::Checksum` / `Error::InvalidReading`) |
| 5 | Timeout, conversion not ready, or bus start failure |

See [DS18B20](../../../../src/Drivers/Temperature/DS18B20/README.md) for driver details and [Ds18b20Temperature](../Ds18b20Temperature/README.md) for the serial-logged test sketch.
