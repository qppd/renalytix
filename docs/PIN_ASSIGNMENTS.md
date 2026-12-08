# Renalytix — Pin Assignments

Authoritative pin map. Every `.ino` test keeps its own copy of these values in
the config block at the top of the file; this file is the **single source of
truth**. When the perfboard is wired, update the `.ino` files to match.

## I2C (Bus 1, shared)

| Signal | GPIO | Notes |
|--------|------|-------|
| I2C_SDA | 8  | Pull-ups 4.7 k → 3V3 on both lines |
| I2C_SCL | 9  | 400 kHz fast mode |

Devices on Bus 1 (via TCA9548A mux @0x70):

| Mux channel | Device | Address |
|-------------|--------|---------|
| 0 | TCS34725 (albumin) | 0x29 |
| 1 | TCS34725 (creatinine) | 0x29 |
| 2 | (reserved) | — |
| 3 | DS3231 | 0x68 |
| 4-7 | spare | — |

> Alternative: run two independent I2C buses
> (Wire: SDA=8/SCL=9, Wire1: SDA=17/SCL=18) and drop the TCA9548A. Test 12
> already probes both; Test 04 uses the mux variant.

## SPI

| Signal | GPIO | Notes |
|--------|------|-------|
| SCK   | 12 | shared SCK for SD + TFT + touch |
| MISO  | 13 | single MISO shared by all SPI slaves |
| MOSI  | 11 | shared MOSI |
| SD_CS | 10 | pull-high when unused |
| TFT_CS| 15 | **UNVERIFIED** — update to match your panel |
| TCH_CS| 22 | resistive XPT2046 CS; **UNVERIFIED** |

> If your panel exposes a capacitive touch controller (FT6236/GT911) on I2C,
> it will appear on the I2C bus at 0x38 / 0x1D etc., not on an SPI CS.

## White LEDs (driven via N-MOSFET / transistor)

| LED | GPIO | LEDC channel |
|-----|------|-------------|
| LED1 | 47 | CH0 |
| LED2 | 48 | CH1 |
| LED3 | 45 | CH2 |
| LED4 | 6  | CH3 |

PWM: 1 kHz, 8-bit duty. **Each LED MUST go through a MOSFET or BJT driver
with the proper series resistor** — the ESP32-S3 GPIO cannot source the
current a 1–3 W LED needs.

## Tactile buttons (GPIO → button → GND, `INPUT_PULLUP`)

| Button | GPIO | Function |
|--------|------|----------|
| BTN1 | 1 | Short = action, long = menu |
| BTN2 | 2 | Previous / back |
| BTN3 | 3 | Next / advance |

## Voltage dividers (ADC1, 12-bit, 11 dB attenuation)

The ESP32-S3 ADC input range is 0 .. ~3.3 V. Every sense node must sit inside
that range at maximum rail voltage. Recommended divider networks:

| Rail | Sense pin | Divider (top / bottom) | Ratio | Max rail → pin V | OK |
|------|-----------|------------------------|-------|------------------|----|
| 2S VBAT | GPIO4 | 100 k / 22 k | 0.1803 | 8.4 V → 1.51 V | ✔ |
| 12 V input | GPIO1 | 100 k / 33 k | 0.248 | 12 V → 2.98 V | ✔ |
| 5 V rail | GPIO2 | 100 k / 22 k | 0.1803 | 5 V → 0.90 V | ✔ |
| 3.3 V rail | — | not independently measurable (Vref is 3.3 V) | — | — | n/a |

- Add a **100 nF cap** on the sense node to GND for ADC filtering.
- **Verify R1/R2 with a multimeter** and update the `R1_*` / `R2_*` values in
  test 11 (and the battery value in test 10) to match the physical resistors.
- Do NOT connect any rail directly to a GPIO — the divider is mandatory.

## Status / misc

| Signal | GPIO | Notes |
|--------|------|-------|
| RGB status LED (onboard) | 48 | WS2812 on most S3 dev boards; use `rgbLedWrite()` or leave unused |
| UART0 TX / RX | 43 / 44 | hardware serial |
| USB D-/D+ | 19 / 20 | **reserved by USB — do not use** |
| JTAG / strapping | 3, 45, 46, 0 | avoid for general-purpose use |

## Strapping / reserved pin warnings (ESP32-S3)

- **0** (GPIO0): boot mode strap. Keep high for normal boot; safe to use as a
  button if you accept the boot-mode implication.
- **19 / 20**: USB D-/D+. Reserved for USB.
- **26–32**: flash / PSRAM. Reserved on N8R2 / N16R8 modules.
- **43 / 44**: UART0.
- **45 / 46 / 3 / 0**: strapping pins. Do not connect active loads at boot.
