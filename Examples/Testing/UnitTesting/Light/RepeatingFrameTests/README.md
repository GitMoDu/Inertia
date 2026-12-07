# Compact repeating frame tests

Standalone C++14 host tests; no Arduino hardware, EEPROM access or third-party test framework is required. Keep assertions enabled (do not define `NDEBUG`).

From a Visual Studio Developer Command Prompt at the Inertia repository root:

```bat
cl /nologo /EHsc /W4 /WX /std:c++14 /I src Examples\Testing\UnitTesting\Light\RepeatingFrameTests\RepeatingFrameTests.cpp /Fo:%TEMP%\RepeatingFrameTests.obj /Fe:%TEMP%\RepeatingFrameTests.exe
%TEMP%\RepeatingFrameTests.exe
```

Expected output: `RepeatingFrame tests passed.`

Checks compare every output byte, total physical length and chunk count for RGBW/RGB, aligned multi-tile layouts (e.g. 143 physical pixels: three prefix pixels and five 28-pixel tiles with no suffix; 71 pixels: one prefix and five 14-pixel tiles), legacy exact/partial tiles, prefix preservation, no prefix, a one-pixel tile, zero/nonzero black suffix, partial tiles with a suffix, non-repeating black padding, mode handover, and null/wrong-sized buffer rejection without emitting bytes.

The AVR transport uses this tested chunk writer and Inertia's existing cycle-timed byte sender. These host tests do not execute AVR assembly or prove wire timing on hardware.
