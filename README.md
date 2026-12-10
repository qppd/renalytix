# Renalytix — Portable Home-Use Urine Test Strip Optical Analyzer

**Renalytix** is a portable, home-based **semi-quantitative urine test strip
optical analyzer** that computes **uACR** (urine albumin-to-creatinine ratio)
and tracks **trends** over time. It reads the InSight Microalbumin /
Creatinine strip with two TCS34725 colour sensors under controlled white-LED
illumination, stamps every result with a DS3231 RTC, persists records to a
MicroSD card, and exposes a user interface on a TFT touchscreen.

- **MCU:** ESP32-S3
- **IDE:** Arduino IDE 2.x (esp32 core 3.0.5) — **PlatformIO is NOT used**
- **Dev folder:** `src/esp/`
- **Docs folder:** `docs/`

> ⚠️ **The firmware is a development / screening tool.** Semi-quantitative
> uACR is advisory, not a laboratory diagnostic. Clinically significant
> results should be confirmed by a lab.

---

## Repository layout

```
renalytix/
├── docs/                        # project documentation (read these)
│   ├── README.md                # dev guide (this is the starting point)
│   ├── HARDWARE_INVENTORY.md
│   ├── PIN_ASSIGNMENTS.md
│   ├── WIRING_DIAGRAM.md
│   ├── POWER_REQUIREMENTS.md
│   ├── SENSOR_DATASHEETS.md
│   ├── LIBRARY_REQUIREMENTS.md
│   ├── FIRMWARE_TEST_PROCEDURES.md
│   ├── VALIDATION_REPORT.md
│   ├── TROUBLESHOOTING.md
│   ├── OPTICAL_CALIBRATION.md
│   ├── UACR_ALGORITHM.md
│   ├── UI_DESIGN.md
│   └── SYSTEM_INTEGRATION.md
├── src/esp/
│   ├── renalytix_config.h       # shared pin / config map
│   ├── 01_esp32s3_basic_test/01_esp32s3_basic_test.ino
│   ├── 02_tcs34725_albumin_test/02_tcs34725_albumin_test.ino
│   ├── 03_tcs34725_creatinine_test/03_tcs34725_creatinine_test.ino
│   ├── 04_tcs34725_dual_sensor_test/04_tcs34725_dual_sensor_test.ino
│   ├── 05_ds3231_rtc_test/05_ds3231_rtc_test.ino
│   ├── 06_white_led_test/06_white_led_test.ino
│   ├── 07_microsd_test/07_microsd_test.ino
│   ├── 08_touchscreen_test/08_touchscreen_test.ino
│   ├── 09_button_test/09_button_test.ino
│   ├── 10_battery_voltage_monitor_test/10_battery_voltage_monitor_test.ino
│   ├── 11_power_supply_test/11_power_supply_test.ino
│   ├── 12_i2c_scanner/12_i2c_scanner.ino
│   ├── 13_spi_diagnostic/13_spi_diagnostic.ino
│   ├── RenalytixScreen/          # phase-10 touchscreen UI shell (HMI only)
│   │   ├── RenalytixScreen.ino
│   │   └── README.md
│   └── integrated/
│       ├── renalytix_main/renalytix_main.ino   # integrated sketch (scaffold)
│       ├── include/                             # shared headers (phases 7–13)
│       └── lib/                                 # private helper libs
├── tools/
│   └── calibrate_touch.py       # GT911 touch calibration over serial
└── README.md                    # this file
```

---

## Quick start (Arduino IDE)

1. **Install** Arduino IDE 2.x + the **esp32** board package ("esp32 by
   Espressif", v3.0.5+).
2. **Install libraries** (Sketch → Include Library → Manage Libraries):
   `Adafruit TCS34725`, `Adafruit BusIO`, `Adafruit GFX`,
   `Adafruit ILI9341`, `XPT2046_Touchscreen`, `TCA9548` (Rob Tillaart),
   `RTClib`. `SD`, `SPI`, `Wire` ship with the core.
3. **Board menu:**
   - Board → **ESP32S3 Dev Module**
   - USB CDC On Boot → **Enabled**
   - Flash Size → **16MB (128Mb)**, PSRAM → **OPI PSRAM**
4. **Open a test** — `File → Open` the `.ino` in its folder.
5. **Compile** — `Sketch → Verify`. **Upload** — `Tools → Port` → `Sketch → Upload`.
   (Hold **BOOT** if it won't enter download mode.)
6. Open the **Serial Monitor at 115200** and run the test's serial commands.

Full step-by-step: `docs/README.md`.

## CLI equivalent

```bash
arduino-cli compile --fqbn "esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M" \
  src/esp/01_esp32s3_basic_test/01_esp32s3_basic_test.ino
```

---

## Development workflow (15 phases)

The project follows a strict phase order — **do not skip phases.**

| Phase | Work | Gate |
|-------|------|------|
| 1–3 | Hardware ID, datasheet research, folder skeleton | docs drafted |
| 4–5 | Independent component firmware + compile | this repo (done) |
| 6 | **Physical** hardware tests 01–13 | `VALIDATION_REPORT.md` all PASS |
| 7–9 | Optical calibration, classification, uACR | `OPTICAL_CALIBRATION.md`, `UACR_ALGORITHM.md` |
| 10–12 | UI, MicroSD DB, web dashboard | — |
| 13–15 | Integration, system validation, final docs | — |

A green compile does **not** equal a hardware pass. Integration
(`integrated/renalytix_main`) must not be trusted on hardware until phase 6
is complete.

---

## Hardware status

- **Verified in this build:** ESP32-S3 (core 3.0.5), TCS34725 ×2 (via TCA9548A
  or dual bus), DS3231, MicroSD, 4× white LED (MOSFET-driven), 3 buttons.
- **UNVERIFIED — identify before wiring:** the **TFT + touch controller**
  (do not assume ILI9341/XPT7789/capacitive). Test 08 is a best-effort
  ILI9341+XPT2046 starting point.
- **To be measured:** voltage-divider resistor values (tests 10/11) and the
  InSight strip's concentration colour chart (calibration).

## Clinical / safety notes

- This is a **screening / trend** device, not a diagnostic lab instrument.
- The battery is a **2 S Li-ion pack** — charge it with a proper 2 S charger;
  never drive an ADC pin above 3.3 V; never drive the white LEDs directly
  from GPIOs.
