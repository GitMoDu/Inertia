# FRAM journal RAM tests

This sketch exercises the FRAM journal and versioned migration on Arduino without a physical FRAM device. It uses a RAM-backed driver, checks interruption at each save step before and after slot rotation, refuses to initialize nonempty invalid storage, and verifies a scheduler-driven odometry boot migration. Open the serial monitor at 115200 baud and look for `RESULT: PASS` or `RESULT: FAIL`.

Uploading replaces the board's current sketch. The test itself does not read or write EEPROM or external storage. It models byte-level interruptions, not physical I2C faults or brownout behavior.
