# Renalytix — Integrated Firmware (`integrated/`)

The full, system-level Renalytix firmware. **Do not run on hardware until the
13 component tests pass** (see `docs/VALIDATION_REPORT.md`).

## Layout

```
integrated/
├── renalytix_main/          # the integrated sketch (renalytix_main.ino)
│   └── renalytix_main.ino
├── include/                 # shared headers (uacr.h, calibration.h, storage.h…)
└── lib/                     # any private helper libraries
```

## Subsystems to be completed (phases 7–13)

| Block | Status | Notes |
|-------|--------|-------|
| A. Optical reading (2×TCS34725 + 4 LEDs, baseline correction, normalization) | scaffold | needs calibrated `calibration.json` |
| B. Optical calibration (InSight strip tables, reference colors, versioning) | NOT STARTED | physical calibration required |
| C. uACR computation (interval math, A1/A2/A3, indeterminate/diluted handling) | scaffold | see `docs/UACR_ALGORITHM.md` |
| D. UI (welcome, profile, dashboard, results, history, trends, settings) | NOT STARTED | uses TFT + touch |
| E. Patient data storage (profiles, test records → MicroSD) | scaffold | CSV / structured JSON |
| F. Web dashboard (mobile-responsive local web UI) | NOT STARTED | local Wi-Fi only; document security limits |

The scaffold `renalytix_main.ino` currently demonstrates the uACR interval
math and a sensor-pair capture loop. It compiles; it is **not** a finished
product.

## Security note (phase 12)

Any web dashboard is **local-network only**. There is no TLS by default and
no strong authentication on the ESP32; patient records are exposed to any
client on the same LAN. Document this explicitly before connecting to a real
network, and prefer a per-session passphrase / MAC allow-list.
