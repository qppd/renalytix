# Renalytix — Power Requirements

## Rails

| Rail | Source | Tolerance | Loads |
|------|--------|-----------|-------|
| 12 V input | DC supply / wall | −10 %..+10 % | step-down converter |
| 5 V | step-down / charger | ±10 % | ESP32 5 V pin, logic, TFT backlight, SD |
| 3 V3 | LDO / regulator | ±5 % | all logic, I2C pull-ups, sensors |
| 2S VBAT (7.4 V) | 5 000 mAh Li-ion | 6.6–8.4 V | runtime battery; sensed via divider on GPIO4 |

## Consumption estimate (typical)

| Load | Approx |
|------|--------|
| ESP32-S3 (no Wi-Fi) | 50–80 mA @ 3 V3 |
| ESP32-S3 (Wi-Fi TX burst) | up to 400 mA transient |
| 4 × white LED (optical illumination) | 200–1 200 mA total, on 2 S @ ~0.5 A per LED for a 3 W part |
| TCS34725 ×2 | ~5 mA each, only during integration |
| TFT + touch | ~50–100 mA typical |
| MicroSD module | ~20–50 mA during writes |
| DS3231 | ~1 µA (battery-backed) |

Budget the battery for the worst-case simultaneous case: LEDs on + Wi-Fi scan.
The 5 000 mAh 2 S pack at 7.4 V ≈ 37 Wh. With ~2 W average, that's a few
hours of mixed use; with illumination bursts it's less.

## Charging

- Use a **2 S (7.4 V / 8.4 V) Li-ion charger** with proper charge-termination
  (CC/CV). The 8.4 V module in the inventory is intended for this.
- Never charge a Li-ion pack with a plain "wall wart" — it needs the charge
  IC (TP4056 2 S equivalent) for cell balancing and termination.

## Sensing safety

- **Never connect 7.4 V or 12 V directly to a GPIO.** Only the divider output
  (≤3.3 V at max rail) reaches the ESP32. See `docs/PIN_ASSIGNMENTS.md`.
- Add 100 nF caps at each sense node.
- Verify divider ratios with a multimeter before running test 10 / 11.
