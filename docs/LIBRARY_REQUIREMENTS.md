# Renalytix — Library Requirements

All libraries are installed via **Arduino IDE 2.x → Sketch → Include Library →
Manage Libraries** (or `arduino-cli lib install`). Versions validated against
esp32 core 3.0.5.

| Library | Package name (Manager) | Used by | Notes |
|---------|------------------------|---------|-------|
| **esp32 (core)** | "esp32 by Espressif" | all | v3.0.5. Board = "ESP32S3 Dev Module" |
| **Adafruit TCS34725** | "Adafruit TCS34725" | 02, 03, 04, integrated | needs BusIO |
| **Adafruit BusIO** | "Adafruit BusIO" | TCS34725 dep | I2C/SPI transport |
| **Adafruit GFX** | "Adafruit GFX Library" | 08, integrated | graphics core |
| **Adafruit ILI9341** | "Adafruit ILI9341" | 08 | **UNVERIFIED** — swap for ST7789/TFT_eSPI if panel differs |
| **XPT2046_Touchscreen** | "XPT2046_Touchscreen" | 08 | **resistive only — UNVERIFIED** |
| **TCA9548** (Rob Tillaart) | "TCA9548" | 04, integrated | 8-ch I2C mux, addr 0x70 |
| **RTClib** | "RTClib" | 05, integrated | Adafruit RTClib, class `RTC_DS3231` |
| **SD** (built-in) | bundled with esp32 core | 07, integrated | `SD.begin(CS)` + `SD.cardSize()` |
| **SPI** (built-in) | bundled | 07, 08, 13 | — |
| **Wire** (built-in) | bundled | 02,03,04,05,12 | `Wire` + `Wire1` for second bus |

## Install command line (optional)

```bash
arduino-cli lib install "Adafruit TCS34725"
arduino-cli lib install "TCA9548"
arduino-cli lib install "RTClib"
# SD / SPI / Wire ship with the esp32 core — no install needed
```

## Version pinning

Keep the esp32 core at **3.0.5** (or newer 3.x). The `SD` library API used
here (`SD.begin(CS)`, `SD.cardSize()`, `SD.remove(path)`) is the 3.x API; the
older 2.x `SDFS::card()` style was removed.

## Not used

- **LVGL** — not required for the component tests. If the integrated UI needs
  a retained-mode UI, add the LVGL 9.x port later, but it must not block the
  13 test sketches.
- **Adafruit ST7789 / TFT_eSPI** — only if the panel is confirmed non-ILI9341.
