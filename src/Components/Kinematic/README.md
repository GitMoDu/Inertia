# Kinematic components

## PeriodicAngleAwareAltitudeEstimator

Assumes a body-down range beam and locally level ground. `SetSensorOffset()`
specifies the sensor optical origin relative to the clearance reference in
millimetres: x forward, y left, z up. The default zero offset preserves the
original sensor-origin geometry. With right-handed ZYX body-to-world Euler
angles, reference clearance is:

```text
h = (range - z) * cos(pitch) * cos(roll)
	+ x * sin(pitch) - y * cos(pitch) * sin(roll)
```

Yaw does not affect vertical projection. Distance limits clamp this compensated
clearance before base-distance subtraction; do not subtract mounting height a
second time through the base distance. Both raw and filtered outputs carry the
accepted range sample's timestamp and quality. Filter factor zero bypasses
smoothing. Sensor mounting dimensions remain application configuration.
Each 16-bit range/offset component is fraction-scaled before summation in 32 bits,
avoiding 64-bit intermediates. Component-wise integer rounding can differ from
a single final rounding by a few millimetres.

Board regression sketch (no physical sensor required), from the repository root:
`Examples\Testing\UnitTesting\Kinematic\AngleAwareAltitudeEstimatorTest`.

## Sample availability

Altitude getters recheck source availability and range/orientation acquisition
age, including between calls to `Step()`. Zero-quality ranges and inputs at least
500 ms old are unavailable; an upstream source can expire sooner. False leaves
output unchanged. The output timestamp is the accepted range acquisition time,
not the last scheduler pass.

Calibrated flow also preserves acquisition time and checks both its cache age and
source availability when read. A newer raw packet does not withdraw a still-fresh
calibrated sample, but can conservatively lower its reported quality until the
next step processes that packet. Raw MTF0X caches expire at 500 ms; low tracking
quality is retained in raw flow for diagnostics and must be rejected by consumers
using their configured quality threshold.

`PeriodicVelocityEstimator` needs two fresh positions with distinct timestamps.
It differentiates using source time, processes each sample once, and preserves
the latest position timestamp. Source loss or a gap of at least 500 ms withdraws
velocity and re-primes its baseline; it does not infer motion across the outage.
Getters recheck source availability and age without requiring another `Step()`.
No cached velocity is returned after expiry or stop. Fresh positions with unchanged
coordinates produce valid zero velocity, not missing data.

Board regression sketch (fake clock and sources; no physical sensor required):
`Examples\Testing\UnitTesting\Kinematic\SensorFreshnessTest`. It covers deadlines,
source loss, recovery, timestamp wrap, stationary samples, and raw MTF cache expiry.
Compile it, then explicitly upload and run on a board for the serial pass/fail report.
