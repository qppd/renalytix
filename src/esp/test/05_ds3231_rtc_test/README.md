# Test 05 — DS3231 RTC

Initializes the DS3231 over I2C, reads time, reports the lost-power flag, and accepts a `set` command to load time.

## Wiring
SDA→GPIO8, SCL→GPIO9, VDD→3V3, GND. Address 0x68. Add a coin cell on VBAT for battery backing.

## Libraries
RTClib (Adafruit), class `RTC_DS3231`.

## Serial commands
`time`, `set HH MM DD MON YYYY`, `status`.

## Pass
`lostPower` false and time advances between reads. If lost power, set the time, then confirm it keeps running.
