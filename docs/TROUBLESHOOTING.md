# Renalytix — Troubleshooting Guide

## Serial / USB

| Symptom | Cause / fix |
|---------|-------------|
| No serial output at all | **USB CDC On Boot = Enabled** not set; wrong COM port; cable is charge-only. Try a data cable + a different port. |
| Garbled / 115200 not 57600 | Both sides 115200. On the S3 native USB the "baud" of the CDC link is irrelevant — set 115200 in firmware and in the monitor. |
| `ESP_RST_BROWNOUT` in reset reason | Supply sag — weak 5 V/3 V3 rail or too many LEDs. Add bulk capacitance. |
| Boots into loader / stuck at `H` | BOOT button held during plug. Release BOOT. |

## I2C (0x29 TCS34725, 0x68 DS3231, 0x70 TCA9548A)

| Symptom | Cause / fix |
|---------|-------------|
| Device not found | Missing 4.7 k pull-ups on SDA/SCL; wrong SDA/SCL GPIOs; device not powered; mux address (A0/A1/A2). |
| TCA9548A not at 0x70 | A0/A1/A2 not all pulled low → address is 0x70 + (A2A1A0). Check each to GND. |
| Both TCS34725 on ch0+ch1 read wrong / interfere | Mux channel not being switched before each read. Use `mux.selectChannel(n)` before every `getRawData`. |
| TCS34725 all zeros | LEDs off, or sensor in a light-tight box with no light. Point a lamp at it; verify integration time isn't saturating at 65535. |
| DS3231 `lostPower` true | No backup battery / coin cell on VBAT, or battery dead. Time is unreliable until set. |

## SPI (MicroSD, TFT, touch)

| Symptom | Cause / fix |
|---------|-------------|
| SD card detect fails | Card not seated; CS pin wrong; module is 5 V-only and logic is 3.3 V; MISO wired to a pin that conflicts with flash/PSRAM. |
| SD reads 0 bytes / CRC errors | Bad card, or module without a level shifter on MISO. Try a known-good card. |
| TFT shows nothing / garbage | Wrong controller assumed (ILI9341 vs ST7789 vs capacitive). **Identify the panel first** — run I2C scan (test 12) and SPI scan (test 13) to see what's actually on the bus. |
| TFT colour wrong / inverted | Rotation/offset wrong; check `tft.setRotation()`. |
| Touch reports wrong axis | XPT2046 rotation (0/1/2/3) mismatch with display orientation; recalibrate. |
| Capacitive panel (FT6236) on I2C | It will appear at 0x38 on the I2C bus, **not** on the SPI touch CS. Do not force XPT2046 driver onto it. |

## LEDs (test 06)

| Symptom | Cause / fix |
|---------|-------------|
| No light on any LED | MOSFET gate resistor missing / MOSFET gate not driven to 5 V or 3 V3. Check gate→source. |
| LED very dim | PWM duty too low, or gate resistor too high. Raise brightness and/or lower the gate resistor. |
| LED flickers at high duty | Gate capacitance ringing; add a small 100 nF G–S cap. |

## Battery / power (test 10 / 11)

| Symptom | Cause / fix |
|---------|-------------|
| Reading is 0 V | Divider not wired, or sense pin set to -1 in the sketch. |
| Reading is wildly high / wrong | R1/R2 values in the sketch don't match the physical resistors. Measure with a multimeter, update `R1`/`R2`. |
| 12 V rail reads >3.3 V equivalent | Divider ratio too small — the sense node exceeds ADC range. Use a larger top resistor. |
| Noise / jitter | Add a 100 nF cap on the sense node to GND. |

## General

- **A successful compile is not a hardware pass.** Every test in
  `docs/VALIDATION_REPORT.md` must be physically run.
- When a hardware detail is unknown (panel controller, exact ESP32-S3
  module, divider values), **do not guess** — confirm with a photo or a
  measurement, then update the sketch and this doc.
