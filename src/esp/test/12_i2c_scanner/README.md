# Test 12 — I2C Scanner

Scans Bus 1 (SDA=8/SCL=9) and optionally Bus 2 (SDA=17/SCL=18), lists responding addresses, and hints at known devices.

## Expected hints
0x29 TCS34725, 0x68 DS3231, 0x70 TCA9548A, 0x38 FT6236.

## Note
Devices behind the TCA9548A are NOT seen by a raw bus scan — only the mux (0x70) and non-muxed devices. A found address ≠ a healthy device; confirm with an ID register read.

## Serial commands
`rescan`.
