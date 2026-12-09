# Test 04 — Dual TCS34725 via TCA9548A

Both TCS34725 share I2C address 0x29, so they cannot sit on one unmodified bus. This sketch places them on channels 0 and 1 of a TCA9548A mux @0x70 and switches channels before every read.

Alternative: run two independent I2C buses (Wire SDA=8/SCL=9 and Wire1 SDA=17/SCL=18) and drop the mux. Test 12 probes both.

## Wiring
TCA9548A SDA/SCL→8/9, A0/A1/A2→GND (0x70). ch0→sensor1, ch1→sensor2 SDA/SCL.

## Libraries
TCA9548 (Rob Tillaart) + Adafruit TCS34725 + BusIO.

## Serial commands
`sample` (both), `albumin`, `creatinine`, `status`.

## Pass
`status` reports MUX OK and both sensors OK. A found address is not proof of a healthy sensor — confirm by the raw RGBC being non-zero under light.
