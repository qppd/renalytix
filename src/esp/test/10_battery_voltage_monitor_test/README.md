# Test 10 — Battery Voltage Monitor (2S Li-ion)

Reads the 7.4 V pack through a 100k/22k divider on GPIO4, converts to volts, estimates charge level, and warns at low/critical thresholds.

## Wiring
VBAT+ → 100k → GPIO4 → 22k → GND; 100nF on GPIO4 to GND.
**Never connect the pack directly to the pin.** Measure R1/R2 and update the constants + `CAL_OFFSET` if needed.

## Expected output
```
Voltage: 7.82 V  Level: ~80%
```

## Pass
Reading matches a multimeter within ~0.1 V after calibration. 0 V / absurdly high → divider not wired or wrong values.
