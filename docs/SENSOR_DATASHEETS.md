# Renalytix — Sensor & Component Datasheet References

Primary datasheet URLs for every part. Do not rely on blogs for electrical
limits — always check the manufacturer PDF.

| Component | Manufacturer | Model | Key spec | Datasheet |
|-----------|--------------|-------|----------|-----------|
| Main MCU | Espressif | ESP32-S3 | 240 MHz dual-core, 3.3 V, 4.5 V ADC max | https://www.espressif.com/sites/default/files/documentation/esp32-s3_datasheet_en.pdf |
| Colour sensor | AMS (formerly Taos) | TCS34725 | 16-bit RGBC, I2C 0x29, VDD 2.7–3.6 V | https://ams.com/osram/products/part/ams-tcs34725 (or taos.com) |
| I2C mux | Texas Instruments | TCA9548A | 8-ch, 0x70–0x77, 3–5 V | https://www.ti.com/lit/ds/symlink/tca9548a.pdf |
| RTC | Maxim (now ADI) | DS3231 | I2C 0x68, battery-backed | https://www.analog.com/media/datasheet/ds3231.pdf |
| Display | Varies (verify panel) | **UNVERIFIED** | ILI9341 / ST7789 / capacitive touch | identify first |
| Resistive touch | Xilinx | XPT2046 | SPI, raw 0–4095 | https://www.xilinx.com/support/documentation/data_sheets/wp393.pdf |
| Capacitive touch | FocalTech | FT6236 | I2C 0x38, 5-point | https://www.ftech.com.cn (PDF) |
| MicroSD module | generic | SPI, 3.3 V | 512 MB–32 GB | module-specific |
| 2 S Li-ion | Varies | 7.4 V / 5 000 mAh | 3.0–8.4 V cell window | pack-specific |
| White LED | CREE / Nichia | 3 W, high CRI | ~20–30 mA per LED (depends on bin) | vendor datasheet |

## TCS34725 — electrical limits to respect

- VDD 2.7–3.6 V (use 3 V3). Do NOT over-voltage.
- I2C 400 kHz fast-mode; SDA/SCL need 4.7 k pull-ups to 3 V3.
- 16-bit counters per channel; saturates at 65535. Adjust integration time +
  gain so the Clear channel stays ~1 000–30 000 under your illumination.
- Fixed address 0x29 — two sensors need a mux or two buses.

## DS3231 — electrical limits

- VDD 2.3–5.5 V (3 V3 is fine).
- Battery-backed via a 3 V coin cell on the VBAT pin.
- Lost-power flag in status register bit 7 (0x80). RTClib exposes it as
  `rtc.lostPower()`.

## MicroSD — SPI limits

- Module must accept 3.3 V logic. Many cheap modules have a level shifter;
  some do not — check the silkscreen. If your module is 5 V-only, it **will
  not work** on a 3.3 V S3 bus without a proper translator.

## White LED — do NOT drive from GPIO

ESP32-S3 GPIO absolute max source current is 40 mA; sustained is ~20 mA.
A 3 W / 3500 K white LED typically wants 350 mA. Use a low-side N-MOSFET with
a gate resistor and proper gate drive. PWM on the gate for brightness.

## Display — UNVERIFIED

Do not assume ILI9341 + XPT2046. To identify:
1. Read the silkscreen on the panel (often "3.5″ TFT ILI9341 XPT2046" etc.)
2. Power it and run test 12 (I2C) + test 13 (SPI) — see which bus responds
3. Run test 08's `colors` command; if the panel lights up with the right
   resolution, the driver guess was correct
