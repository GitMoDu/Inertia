# Compensated clock calibration

This sketch runs deterministic clock checks on startup, then measures an AVR clock while pushing black LED frames. It does not access EEPROM. Every frame turns a connected strip off; the strip need not be connected to measure transmission timing. The sketch does not reproduce an application's rendering or scheduler workload.

## Configure the transport

Edit `TransportConfig.h` before compiling, or override `CLOCK_TEST_DRIVER`, `CLOCK_TEST_LED_COUNT` and `CLOCK_TEST_OUTPUT_PIN` with compiler definitions. Defaults are driver 1, 143 LEDs and pin 12. Select the same MCU, clock frequency, Arduino core, driver, LED count and pin as the system being characterized.

| Driver | Transport | Channels | Output |
|---|---|---:|---|
| 1 | SK6812 RGBW bit-bang | 4 | Configured pin |
| 2 | SK6812 RGB bit-bang | 3 | Configured pin |
| 3 | WS2812B RGB bit-bang | 3 | Configured pin |
| 4 | SK6812 RGBW SPI | 4 | Hardware MOSI |
| 5 | WS2812B RGB SPI | 3 | Hardware MOSI |

SPI drivers select their encoding according to `F_CPU`; use a supported AVR clock. The configured output pin is ignored for SPI. Bit-bang drivers also require a compatible clock: for example, the SK6812 bit-bang timing fails its compile-time timing check at 8 MHz. The page displays the actual compiled driver, LED count, output pin and frequency; each CSV row includes them. Changing hardware configuration requires rebuilding and uploading the sketch. For another driver, add a preset with the correct include, transport alias, channel count and readiness check; `Start()` and `Push(buffer, size)` must report success, and asynchronous drivers must report readiness before another push. Large LED counts may exceed AVR RAM; check the build's memory report and stack headroom.

## Run with the calibration page

1. Upload `CompensatedClockTests.ino` to the AVR and close any serial monitor. Power the board and any connected strip safely. The strip need not be connected to measure transmission timing.
2. Open `calibration.html` in Chrome or Edge. Web Serial requires a secure context: `localhost` works; support for opening a local file directly depends on browser settings. If necessary, from this directory run `python -m http.server 8000 --bind 127.0.0.1` and open `http://localhost:8000/calibration.html`. Stop the server afterward.
3. Connect and check that self-tests pass and the displayed driver, LED count, output pin and `F_CPU` match the intended hardware. Opening the serial port can reset the board. The browser will ask you to select the port.
4. Run the no-push baseline, then the uncompensated-push measurement. Each runs for at least 60 seconds of **board `millis()` time**, so wall time can be much longer. The push interval is measured with the AVR's uncorrected `micros()` and is not an independent time reference.
5. The page estimates missing microseconds per push using the baseline rate to separate oscillator drift from push-related loss. Applied rate compensation defaults to **0 ppm**; optionally check the box to use the measured baseline rate when calibrating that particular board. Run verification with the suggested values, then repeat at longer durations and different intervals. The page never writes a calibration into the device. Download the results as CSV before closing the page.

Keep the computer awake, the page visible, and the USB connection stable. **Disconnect remains available during a measurement**: it cancels the page's pending measurement, releases the serial port, and preserves completed results for CSV export. It does not send an abort command; the board may keep pushing frames until its run finishes. Reset the board before reconnecting after an interrupted run. Read errors, closed input, protocol failures and timeouts also release the connection; a failed port close is reported and can be retried with Disconnect. Do not send serial commands during measurement.

The sketch sends a `BEGIN` marker before sampling its start and an `END` marker just after sampling its end. Approximately every five board seconds it sends and flushes a progress report between pushes. This adds small pauses and changes the workload; the progress percentage uses reported raw board time, while elapsed wall time and the remaining estimate use the browser clock. The ETA is only an extrapolation from the most recent report. The displayed serial log retains only its latest 16,384 characters to avoid unbounded growth.

The browser timestamps marker receipt with `performance.now()`. USB buffering, UART transfer, browser scheduling and computer clock accuracy introduce unknown endpoint error; neither one run nor the displayed decimals prove accuracy. The wall/monotonic check catches some sleep or clock changes, not all. Repeat runs and compare their spread, and use an independent reference if precise accuracy is required. A fixed per-frame estimate is an average: timer phase and the actual workload can change the error. A reference board's oscillator can differ from another board even when rate compensation is zero.

## Serial protocol

At 115200 baud, send `HELLO` to receive `READY <failed-checks> <transport-ready> <F_CPU> <driver> <LED-count> <output-pin>`. Only start runs if checks passed and transport is ready. `RUN <mode> <raw-duration-ms> <interval-us> <rate-ppm> <missed-us-per-frame>` starts a run: mode 0 means no pushes, mode 1 pushes the frame; duration is 60000–3600000, interval 1000–1000000, rate -999999–1000000 and offset 0–1000000. The board emits `BEGIN`, periodic `TICK <raw-elapsed-ms> <frames>`, then `END`, then `DATA <mode> <duration> <interval> <rate> <offset> <raw-elapsed-ms> <adjusted-elapsed-ms> <frames>`, or an explicit `ERROR`. Do not send further commands during a run.

## Deterministic tests

Open `CompensatedClockPageTests.html` through the same local server to run browser regression tests. They exercise calibration, cancellation during a run or startup, stream closure, read/write/open/close failures, timeouts, reconnecting and the bounded log using simulated serial streams. They do not exercise a physical serial port and are not calibration evidence.
