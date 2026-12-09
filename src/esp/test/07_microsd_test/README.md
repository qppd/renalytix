# Test 07 — MicroSD Module

Mounts the SD card, reports capacity, and exercises write / read / append / delete on `/renalytix_test.csv`.

## Wiring
SCK→12, MISO→13, MOSI→11, CS→10, VDD→3V3, GND. Module must be a 3.3 V / level-shifted part.

## Libraries
SD (built into esp32 core 3.x — `SD.begin(CS)`, `SD.cardSize()`).

## Expected output
```
Card detected: YES (15.x GB)
Test file written ...
MICROSD TEST: OK
```

## Fail
`Card detection FAILED` → card / CS / level shifter.
