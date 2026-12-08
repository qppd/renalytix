# Renalytix — Hardware Inventory

| # | Component | Qty | Function | Status |
|---|-----------|-----|----------|--------|
| 1 | ESP32-S3 (DevKitC-1, N8R2 or N16R8) | 1 | Main MCU, Wi-Fi, BLE, 2 cores @240 MHz | **verified in this build** — esp32 core 3.0.5 |
| 2 | TCS34725 RGB colour sensor (Adafruit 4468) | 2 | Albumin + creatinine pad detection | I2C fixed addr 0x29 — needs TCA9548A or 2 buses |
| 3 | TCA9548A 8-ch I2C multiplexer | 1 | Mux two TCS34725 + other I2C on one bus | **required for the dual-sensor design** |
| 4 | DS3231 RTC | 1 | Date/time stamp | I2C 0x68, battery-backed |
| 5 | White LED (3 W / high-CRI recommended) | 4 | Optical illumination of reagent pads | MOSFET-driver required — **do NOT drive from GPIO** |
| 6 | MicroSD card module (SPI) | 1 | Local data storage | — |
| 7 | 16 GB MicroSD card | 1 | Storage medium | — |
| 8 | TFT touchscreen (2.4″–3.5″) | 1 | User interface | **UNVERIFIED — identify controller before writing 08** |
| 9 | Tactile button | 3 | Physical controls (short/long press) | — |
| 10 | 7.4 V 5 000 mAh 2S Li-ion pack | 1 | Portable power | requires 100 k / 22 k divider to GPIO4 |
| 11 | 8.4 V Li-ion charger (2S) | 1 | Battery charging | — |
| 12 | 12 V DC power supply | 1 | Bench / mains input | — |
| 13 | DC-DC step-down (12 V → 5 V / 3.3 V) | 1 | Regulated rails | — |
| 14 | Perfboard + JST-XH + cap/resistor pack | 1 set | Circuit assembly | — |

> **UNVERIFIED hardware** — the exact ESP32-S3 module variant and the TFT
> controller / touch controller model are not yet confirmed. Do not order
> parts or wire the panel until you have a photo of the actual board with
> the silkscreen labels. See `docs/TROUBLESHOOTING.md` for how to ID the
> display.
