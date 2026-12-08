# Renalytix — System Integration Guide

Integration follows the 15-phase workflow in `docs/README.md`. The component
tests (01–13) gate every later phase.

## Phase gate (do not skip)

```
PHASE 1–3  Hardware ID + datasheets + folder skeleton        [docs done]
PHASE 4–5  Component firmware + compile                      [this repo]
PHASE 6    Physical hardware tests 01–13                     [VALIDATION_REPORT.md]
PHASE 7    Optical calibration routines                      [OPTICAL_CALIBRATION.md]
PHASE 8    Albumin / creatinine classification
PHASE 9    uACR computation                                  [UACR_ALGORITHM.md]
PHASE 10   Touchscreen UI
PHASE 11   MicroSD database
PHASE 12   Local web dashboard
PHASE 13   Integrate all components
PHASE 14   System-level validation
PHASE 15   Final documentation
```

## What integration means in practice

1. **One sketch, clean layers.** `renalytix_main.ino` owns setup/loop and
   delegates to header modules in `integrated/include/`:
   - `optical.h` — TCS34725 read + LED control + baseline correction
   - `calibration.h` — load/verify `calibration.json`, interval mapping
   - `uacr.h` — range math + A1/A2/A3 + indeterminate/diluted handling
   - `storage.h` — SD record/profile writers + integrity checks
   - `ui.h` — TFT + touch screen state machine
   - `web.h` — local dashboard (optional, phase 12)
2. **No blocking `delay()` in hot paths.** Use `millis()` scheduling; keep
   sensor integration time and LED PWM on dedicated timers.
3. **Every I2C / SPI / SD transaction has a timeout + error code.** A lost
   sensor must degrade the test (report `SENSOR FAULT`) rather than hang.
4. **Calibration version is stamped on every record** so old data remains
   interpretable after a re-calibration.
5. **uACR is interval-based** — see `docs/UACR_ALGORITHM.md`. Never emit a
   single "precise" value from a semi-quantitative strip.

## Record format (MicroSD)

`records.csv` (one line per test) — timestamp, user, albumin interval,
creatinine interval, uACR interval, A-class, flags, calibration version.
`profiles.json` — user list (id, name, optional notes). `calibration.json`
— sensor references + concentration tables + version.

Use atomic writes: write to a temp file, close, rename. Keep a CRC or
line-count check on read so a power-loss mid-write is detectable.
