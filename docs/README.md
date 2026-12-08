# Renalytix — Arduino IDE Development Guide

Renalytix is a **portable, home-based, semi-quantitative urine test strip
optical analyzer** that computes uACR (urine albumin-to-creatinine ratio) and
tracks trends. The firmware targets the **ESP32-S3** and is developed in the
**Arduino IDE** (Arduino ESP32 core 3.0.5) — **not** PlatformIO.

This folder (`src/esp/`) contains 13 independent test sketches that must each
compile, upload, and be validated on real hardware **before** the integrated
firmware in `src/esp/integrated/` is trusted.

> ⚠️ **Hardware is partially UNVERIFIED.** The TCS34725 ×2, DS3231, MicroSD,
> and 4× white LEDs are well-defined. The **touchscreen controller is NOT yet
> identified** — do not assume ILI9341/ST7789 or a resistive/capacitive touch
> driver until you confirm the panel. See `docs/TROUBLESHOOTING.md`.

---

## 1. Arduino IDE setup (do this once)

1. Install **Arduino IDE 2.x** from https://www.arduino.com/software.
2. Install the **esp32** board package:
   - IDE 2.x: *Boards Manager* → search "esp32 by Espressif" → install the
     latest **esp32** (v3.0.x is what this project was validated against).
   - *Alternatively* add the URL `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
     and install from there.
3. Install the required third-party libraries (see
   `docs/LIBRARY_REQUIREMENTS.md`).
4. Pick the board: **Tools → Board → esp32 → "ESP32S3 Dev Module"**.

### Board menu settings for EVERY sketch

| Menu setting      | Value               |
|-------------------|---------------------|
| USB CDC On Boot   | **Enabled**         |
| CPU Frequency     | 240 MHz             |
| Flash Size        | 16MB (128Mb)        |
| PSRAM             | OPI PSRAM           |
| Partition Scheme  | Default 4MB with spiffs |
| Upload Speed      | 921600              |

**USB CDC On Boot = Enabled** is required so `Serial` prints over the native
USB port. Without it you must use the UART0 (GPIO43/44) port.

---

## 2. How to open & upload a test

Each test lives in its own folder with a `.ino` file of the same name:

```
src/esp/01_esp32s3_basic_test/01_esp32s3_basic_test.ino
src/esp/02_tcs34725_albumin_test/02_tcs34725_albumin_test.ino
...
```

- **Open:** *File → Open* and select the `.ino` file (the whole folder is the
  sketch).
- **Compile:** *Sketch → Verify* (or `arduino-cli compile` — see below).
- **Upload:** *Tools → Board Port* → select the ESP32-S3 COM port →
  *Sketch → Upload*.
  - If upload fails, hold the **BOOT** (GPIO0) button while plugging USB, or
    click *Retry* to force boot-into-loader.

### CLI alternative (used to validate every sketch in this repo)

```bash
arduino-cli compile \
  --fqbn "esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M" \
  src/esp/01_esp32s3_basic_test/01_esp32s3_basic_test.ino
```

`PSRAM=opi` sets PSRAM to OPI; if your module is QPI, use `PSRAM=enabled`.
Add `FlashSize=16M` to match a 16 MB part; use `8M` if yours is 8 MB.

---

## 3. Build status

| # | Test sketch                       | Compiles (esp32-s3, 3.0.5) | Hardware verified |
|---|-----------------------------------|----------------------------|-------------------|
| 01| `01_esp32s3_basic_test`           | ✅                          | not yet           |
| 02| `02_tcs34725_albumin_test`        | ✅                          | not yet           |
| 03| `03_tcs34725_creatinine_test`     | ✅                          | not yet           |
| 04| `04_tcs34725_dual_sensor_test`    | ✅                          | not yet           |
| 05| `05_ds3231_rtc_test`              | ✅                          | not yet           |
| 06| `06_white_led_test`               | ✅                          | not yet           |
| 07| `07_microsd_test`                 | ✅                          | not yet           |
| 08| `08_touchscreen_test`             | ✅ (UNVERIFIED controller)  | not yet           |
| 09| `09_button_test`                  | ✅                          | not yet           |
| 10| `10_battery_voltage_monitor_test` | ✅                          | not yet           |
| 11| `11_power_supply_test`            | ✅                          | not yet           |
| 12| `12_i2c_scanner`                  | ✅                          | not yet           |
| 13| `13_spi_diagnostic`               | ✅                          | not yet           |

A green "Compiles" means the sketch builds cleanly against the toolchain; it
does **not** mean the physical hardware has been validated.

---

## 4. Recommended testing order

1. **01** board brings up + serial + GPIO.
2. **12** I2C scanner — see which sensors are actually wired & responding.
3. **04** dual TCS34725 (needs the TCA9548A mux) — or wire the two sensors on
   two separate buses and use a modified 04.
4. **05** RTC, **07** MicroSD, **13** SPI diagnostic.
5. **06** LEDs, **09** buttons, **10** battery, **11** power rails.
6. **08** touchscreen — only after you've identified the controller.

Then run `docs/FIRMWARE_TEST_PROCEDURES.md` and update
`docs/VALIDATION_REPORT.md` with real results.

---

## 5. Pin map

The full, authoritative pin assignment is in
`src/esp/renalytix_config.h` and `docs/PIN_ASSIGNMENTS.md`. The important
constraint: **verify every GPIO against your perfboard before powering up**,
and never feed >3.3 V into an ADC pin.
