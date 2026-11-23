# Optical-flow calibration tools

Browser-side tools for calibrating optical flow against a scrolling screen.
They are not embedded drivers and do not require the Android application.

- `optical_flow_calibrator.html`: automated motion sweeps with USB serial capture,
  per-axis scale/alignment analysis, saturation estimates, and CSV export.
- `optical_flow_test_pattern.html`: standalone manually controlled scrolling
  pattern for inspection and experiments without automated serial capture.

The automated calibrator uses six independent texture scales: approximately
14, 7, 3.5, 1.75, 0.875 and 0.44 mm. Features are rounded to screen pixels with
a two-pixel minimum, so the finest scales depend on effective PPI. The static
texture is cached and translated as a whole; fine detail does not flicker or
regenerate during a sweep. The manual pattern is unchanged.

## Setup

Open the automated calibrator in a desktop browser supporting Web Serial, such
as Chrome or Edge. Use a secure context: localhost or HTTPS if direct local-file
access does not expose Web Serial. For example, from this folder run
`python -m http.server 8000 --bind 127.0.0.1`, then open the calibrator on localhost
port 8000. Close serial monitors before connecting; only one application can own
the serial port. No external web service is needed.

Firmware must provide raw, unscaled optical-flow samples over USB at 115200 baud:

```text
FLOW,1,sequence,t_us,x,y,quality
```

`sequence` is the accepted source packet counter, `t_us` is the unsigned
microsecond acquisition timestamp, `x` and `y` are signed raw sensor counts,
and `quality` is 0..255. Do not feed already height-scaled or filtered velocity
back into this calibration. The page consumes FLOW rows; status/log rows are not
calibration samples. During a sweep the page aborts on malformed FLOW rows,
sequence gaps/duplicates, or source timestamp gaps of at least 500 ms (unsigned
32-bit counter/timestamp wrap is accepted). It also aborts if the page is hidden,
the stream is disconnected, or no packet arrives for 500 ms. Each completed step
requires at least three packets spanning more than 150 ms, mean quality >=50,
and nonzero flow response for moving steps. Stationary zero-flow steps are valid.
These are capture-integrity checks, not proof of correct axis mapping or scale.

Xgv2 supplies this stream through its opt-in `USE_FLOW_DIAGNOSTICS` build flag
and `Xgv2FlowDiagnosticsOutput.h`. The browser does not configure or flash firmware.

## Procedure

1. Secure the vehicle so motors cannot start during the bench procedure.
2. Calibrate effective screen PPI using the page's ruler and a physical ruler.
   Browser zoom, display scaling, or moving to another screen requires rechecking.
3. Position the optical-flow camera level above the display with its viewing cone
   fully covered by the scrolling area. Keep the vehicle fixed during each pass.
4. Enter the measured camera lens-to-screen distance as base height plus added
   height. The prefilled base height is an example, not vehicle calibration.
5. Connect USB, select the device, and confirm incoming packet rate and quality.
6. Select a sweep profile and run the automated test. Keep the page visible and
   avoid moving the vehicle or changing browser/display settings during capture.
7. Inspect results, export the pass CSV, and repeat at additional measured heights.
   Export all-height history before clearing browser storage or changing origins.

## Axis matching

Select **Axis Check** for a short seven-step run: stationary, screen right/left,
stationary, screen down/up, stationary. Keep the vehicle fixed and select its
actual nose direction. Unlike normal simulated-vehicle sweeps, this profile
commands literal screen X/Y motion regardless of nose direction. Export
**Download Pass CSV**, not only the multi-height history: its signed raw X/Y
rates, command frame and nose direction are needed to determine axis mapping.
Opposite screen directions should give opposite sensor response. A moving ground
pattern corresponds to the opposite vehicle motion over stationary ground.

This diagnostic does not publish skew/flip recommendations or save a scale result
in history. Normal sweep skew/flip recommendations remain heuristic and require
independent physical sign checks. On an integrity abort, screen motion stops and
no new result is offered; correct the reported problem and rerun.

## Applying results

Review per-axis scale, alignment, fit quality and saturation before changing
firmware. The copy button provides flip/rotation calls and result comments; it
does not automatically apply a focal constant, persist vehicle configuration,
or activate a controller mode. Apply the physical scaling to the firmware's
calibrated flow model separately and verify signs/axes with controlled motion.

Settings/history use browser local storage. Moving these pages from the driver
folder can change their storage origin, so export any existing results first.
Display refresh rate, rendering delays, packet loss and poor tracking limit the
measurement; the page title is not a guarantee of actual refresh rate or accuracy.
