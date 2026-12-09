# Test 02 — TCS34725 Albumin Sensor

Reads raw RGBC from the albumin-channel TCS34725 and prints normalized RGB once per second. Does **not** invent a concentration — colour → concentration mapping happens later in calibration (see docs/OPTICAL_CALIBRATION.md).

## Wiring
SDA→GPIO8, SCL→GPIO9, VDD→3V3, GND. Address fixed 0x29. If the second sensor shares the bus, route through TCA9548A ch0.

## Libraries
Adafruit TCS34725 + Adafruit BusIO.

## Expected output
```
ALBUMIN SENSOR INITIALIZED
R: .. G: .. B: .. C: ..
Normalized RGB: ..
Sensor Status: OK
```

## Fail
`ERROR: TCS34725 not found at 0x29` → pull-ups / power / mux not addressed.
