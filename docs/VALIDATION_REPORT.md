# Renalytix — Validation Report

Master validation matrix. **Compilation status reflects the toolchain build
only** (esp32 core 3.0.5, arduino-cli, 2026-12-08). Hardware status is filled
in only after a physical test is actually performed. A ✅ in *Compilation*
means "builds clean"; it is **not** a hardware pass.

| Test | Sketch | Compilation | Hardware Test | Status |
|------|--------|-------------|---------------|--------|
| ESP32-S3 basic | 01_esp32s3_basic_test | ✅ | not yet | PENDING HW |
| TCS34725 albumin | 02_tcs34725_albumin_test | ✅ | not yet | PENDING HW |
| TCS34725 creatinine | 03_tcs34725_creatinine_test | ✅ | not yet | PENDING HW |
| Dual TCS34725 (TCA9548A) | 04_tcs34725_dual_sensor_test | ✅ | not yet | PENDING HW |
| DS3231 RTC | 05_ds3231_rtc_test | ✅ | not yet | PENDING HW |
| White LEDs ×4 | 06_white_led_test | ✅ | not yet | PENDING HW |
| MicroSD | 07_microsd_test | ✅ | not yet | PENDING HW |
| TFT touchscreen | 08_touchscreen_test | ✅ (UNVERIFIED ctrl) | not yet | PENDING HW + ID |
| Buttons ×3 | 09_button_test | ✅ | not yet | PENDING HW |
| Battery monitor | 10_battery_voltage_monitor_test | ✅ | not yet | PENDING HW |
| Power supply | 11_power_supply_test | ✅ | not yet | PENDING HW |
| I2C scanner | 12_i2c_scanner | ✅ | not yet | PENDING HW |
| SPI diagnostic | 13_spi_diagnostic | ✅ | not yet | PENDING HW |

## Per-test results (fill as you go)

| Test | Date | Result | Notes / fix |
|------|------|--------|-------------|
| 01 | | | |
| 02 | | | |
| 03 | | | |
| 04 | | | |
| 05 | | | |
| 06 | | | |
| 07 | | | |
| 08 | | | controller identified: ______ |
| 09 | | | |
| 10 | | | divider measured: R1=____ R2=____ |
| 11 | | | dividers installed: Y/N |
| 12 | | | devices found: ______ |
| 13 | | | card responds: Y/N |

## Sign-off

Do **not** sign off integration (`integrated/renalytix_main`) until every row
above has a hardware PASS. The integrated firmware assumes the optical, RTC,
storage, and UI subsystems each work.
