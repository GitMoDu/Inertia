# DS18B20 hardware test

No external OneWire library is required.

- **STM32F1 (Maple Mini):** defaults to native OneWire-over-`Serial1` while USB `Serial` logs results. Connect sensor data directly to RX1 (pin 25), diode anode to data and cathode (stripe) to TX1 (pin 26), and one pull-up (typically 4.7 kOhm) from data to 3.3 V. Use a suitable low-forward-drop Schottky diode; never tie push-pull TX directly to data. To use bitbang on pin 27 instead, set `DS18B20_USE_UART` to `0`.
- **AVR (Uno / Nano / Pro Mini):** defaults to bitbang on pin 3 so `Serial` remains free for logging. To exercise the UART OneWire driver on single-UART boards without serial logging, use [Ds18b20TemperatureLed](../Ds18b20TemperatureLed/README.md).

Connect exactly one externally powered sensor with common ground. Parasite power and multiple sensors are not supported yet.

## AVR 16/8 MHz UART timing profiles

`UartDriver` selects its timing profile automatically from AVR `F_CPU`. Requested baud rates remain 9600 for reset and 115200 for data; no UART registers are accessed. Under Arduino AVR's U2X divider calculation:

| Clock | Actual reset baud | Actual data baud | Reset/data software guard |
|---|---|---|---|
| 16 MHz | about 9615 | about 117647 | 209 / 18 us (tested profile) |
| 8 MHz | about 9615 | about 111111 | 217 / 26 us (prepared, hardware unverified) |

## Usage

Upload and open the serial monitor at 115200 baud. On startup, the sketch runs software checks covering signed decoding and resolutions, CRC/configuration/range rejection, transport failures, readiness retries, deadlines/rollover, and UART software blanking/recovery (plus native presence and interrupt restoration in bitbang mode).

It then starts an acquisition every three seconds, steps the transport-agnostic driver cooperatively, and prints signed sixteenths plus exact Celsius using integer arithmetic along with max `Step()` duration and pending loop counts. Named sensor/bus errors are reported and retried on the next interval.

See the [driver documentation](../../../../src/Drivers/Temperature/DS18B20/README.md) for bus API, timing, validation, and error semantics. This is a hardware example; a missing sensor reports an error, not a pass.
