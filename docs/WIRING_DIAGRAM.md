# Renalytix — Wiring Diagram

Textual wiring reference. **Verify every connection with a multimeter before
applying power.** GPIO numbers are from `docs/PIN_ASSIGNMENTS.md`.

## Power tree (top → bottom)

```
[12 V DC in] ──┬──[DC-DC step-down]── 5 V rail ──> ESP32-S3 5V/VIN
                │
                └──[5 V / 3.3 V LDO]── 3 V3 rail ─> logic, sensors, TFT, SD
[2S Li-ion 7.4 V] ──[8.4 V charger]── (charge path, separate)
                └──[100k + 22k divider]── GPIO4 (VBAT sense)
```

- The 2S pack is the main runtime source; the 12 V supply and charger feed it.
- The ESP32-S3 is powered from 3 V3. Do **not** back-feed 5 V into 3 V3 GPIOs.

## I2C (Bus 1)

```
3V3 ──4.7k──┬── GPIO8 (SDA) ── TCA9548A SDA
            └── 4.7k to GND (add)
GND ───────────────────────── TCA9548A GND
3V3 ───────────────────────── TCA9548A VCC
GPIO9 (SCL) ───────────────── TCA9548A SCL
TCA9548A A0 A1 A2 ─────────── GND (addr 0x70)

TCA9548A ch0 (P0 SDA/SCL) ── TCS34725 #1 (albumin) SDA/SCL
TCA9548A ch1 (P1 SDA/SCL) ── TCS34725 #2 (creatinine) SDA/SCL
TCS34725 VDD → 3V3, GND → GND
```

Each TCS34725 has **no address pin** (fixed 0x29) — the mux is what keeps
them apart.

## SPI

```
GPIO12 (SCK)  ── shared SCK ── SD SCK, TFT SCK, TOUCH SCK
GPIO11 (MOSI) ── shared MOSI
GPIO13 (MISO) ── shared MISO
GPIO10 (SD_CS)── SD CS
GPIO15 (TFT_CS)─ TFT CS      (UNVERIFIED)
GPIO22 (TCH_CS)─ XPT2046 CS  (UNVERIFIED)
```

All SPI slaves share SCK/MOSI/MISO; only their CS lines differ. Keep CS lines
pulled HIGH when not selected.

## LEDs (via MOSFET)

```
5V ──[LED anode → cathode]──[N-MOSFET D]── GND
                        [N-MOSFET S]── GND
                        [N-MOSFET G]── 10k ── GPIO47/48/45/6
```

- Gate resistor 10 k; add a 100 nF G→S and a pull-down 100 k on the gate.
- Confirm LED forward current and choose the MOSFET so Rds(on)·I stays within
  the LED's rated current. The ESP32 GPIO only provides the gate drive.

## Buttons

```
GPIO1 ── BTN1 ── GND
GPIO2 ── BTN2 ── GND
GPIO3 ── BTN3 ── GND
```
(Firmware uses `INPUT_PULLUP`; button connects GPIO to GND when pressed.)

## Sense dividers

```
VBAT+ ──100k── GPIO4 ──22k── GND   (2S pack)
12V   ──100k── GPIO1 ──33k── GND   (12 V input)
5V    ──100k── GPIO2 ──22k── GND   (5 V rail)
+ 100nF on each sense node to GND
```

## TCA9548A presence

If you choose **two independent I2C buses** instead of the mux, wire:
- Bus 1: SDA=8, SCL=9 → TCS34725 #1 (albumin) + DS3231
- Bus 2 (Wire1): SDA=17, SCL=18 → TCS34725 #2 (creatinine)

Then test 04's `ENABLE_BUS2`-style variant applies. Pick one approach,
document it here, and keep the rest of the code consistent.
