# Renalytix — Optical Calibration (InSight Microalbumin / Creatinine Strip)

## Principles

The TCS34725 does **not** measure albumin or creatinine directly. It
measures the **colour of the reagent pad** under the four white LEDs. The
reagent pad colour encodes a *semi-quantitative* concentration category. The
firmware maps the measured colour onto a concentration **interval**, then
computes uACR from the interval — it never fabricates a precise number.

## Required (physical, do not fabricate)

1. **InSight Microalbumin Creatinine test strip** — the actual strip used in
   the device.
2. **Manufacturer colour chart / reference table** from the InSight package
   insert. This is the ground truth that maps pad colour → concentration
   category (e.g. albumin "trace / 1+ / 2+ / 3+", or mg/dL ranges).
3. A **white reference** (blank pad / white card) and a **dark reference**
   (opaque cover over the sensor, LEDs at a known setting).

> **Do not invent calibration values.** Every table below is a *structure*
> with placeholder slots. Fill it in from the manufacturer's chart and from
> real strip measurements. Until it is filled, the classification output is
> `CALIBRATION MISSING` — the firmware must not silently assume numbers.

## Two-stage calibration

### Stage 1 — Sensor reference (white / dark)

Per sensor, per LED setting, capture:
- **Dark reference:** sensor covered, LEDs ON at the operating duty.
- **White reference:** a white card under identical illumination.

These give per-channel offsets and gains. The integrated firmware stores them
in `calibration.json` with a `version` tag and a capture timestamp.

### Stage 2 — Concentration table

For each reagent pad, for each concentration category on the chart, capture
the normalized RGB under the fixed LED illumination, and record:
```
category        : "trace", "1+", "2+", "3+"
albumin_mgL_low : 30
albumin_mgL_high: 300
ref_R           : 0.21
ref_G           : 0.40
ref_B           : 0.59
ref_C           : 1.00   (normalized clear)
captured_at     : 2026-12-08T10:00:00Z
captured_leds   : duty=128, ch0..3
```

The albumin and creatinine tables live in the same JSON, separate keys.

## Repeatability

For each category capture **N = 5** repeats; store mean ± σ of the normalized
RGB. The classifier rejects a reading whose distance from the nearest table
entry exceeds a threshold (e.g. > 2σ from every entry = "indeterminate").

## Gain / integration time

Store the TCS34725 gain + integration time used at capture in
`calibration.json` so the runtime matches the calibration conditions. If you
change gain or LEDs after calibrating, re-capture the tables.

## Validation

- Repeatability: σ of a fixed pad across 5 runs must stay within the
  instrument's declared repeatability.
- Linearity: verify the chart's category boundaries are distinguishable in
  RGB under your illumination; if two adjacent categories overlap, report
  that as reduced resolution (see `UACR_ALGORITHM.md`).
