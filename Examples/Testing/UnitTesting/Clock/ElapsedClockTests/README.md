# Elapsed clock unit tests

`ElapsedClockTests.ino` uses only fake counter/time sources and hardware-independent clock headers. It owns no timer or interrupt vector. Checks cover snapshot independence, 32-bit rolling values, 48-bit timestamp epochs and wrap, full elapsed overflow, conversion, source faults, and fine correction including negative debt. AVR builds also check snapshot and accumulator sizes.

Run the sketch to execute the shared checks in ClockChecks.h and report their results over Serial.

See `src/Components/Clock/README.md` for the clock API, `Examples/Testing/DriverTesting/ClockDriverTests` for device tests, and `Examples/Clock/ElapsedClockCalibration` for calibration.
