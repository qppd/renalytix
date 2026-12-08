# Renalytix — Firmware Test Procedures

One section per test sketch. Each section lists: purpose, wiring, how to
upload, expected output, pass/fail criteria, and common failure modes.

## 01 — ESP32-S3 Basic
**Wiring:** none (onboard LED optional)
**Upload:** *File → Open* `01_esp32s3_basic_test.ino` → *Sketch → Upload*
**Serial 115200:**
```
ESP32-S3 INITIALIZED
[2/5] Model: ESP32-S3 ... Flash size: 16 MB
[4/5] GPIO TEST: OK
[5/5] SYSTEM STATUS: NORMAL
UPTIME=5s HEAP=309000 BYTES CPU=240MHz STATUS=NORMAL
```
**Pass:** all 5 sections print `OK` / `NORMAL`, no watchdog reset, GPIO read
back matches. **Fail:** no serial output (check CDC boot flag, wrong port),
`ESP_RST_BROWNOUT` reset reason (power supply sag).

## 02 — TCS34725 Albumin
**Wiring:** SDA→8, SCL→9, VDD→3V3, GND→GND (address fixed 0x29). If both
sensors share the bus, wire through the TCA9548A ch0.
**Serial 115200:** `ALBUMIN SENSOR INITIALIZED` then 1 Hz samples:
```
R: 1234 G: 2345 B: 3456 C: 4567
Normalized RGB: 0.270, 0.513, 0.757
Sensor Status: OK
```
**Pass:** non-zero Clear channel under light, stable readings. **Fail:**
`ERROR: TCS34725 not found at 0x29` → wiring / pull-ups / mux not addressed.

## 03 — TCS34725 Creatinine
Identical to 02 but on the second sensor / mux channel 1. Output prefixed
`CREATININE SENSOR`.

## 04 — Dual TCS34725 (TCA9548A)
**Wiring:** TCA9548A SDA/SCL → 8/9, A0/A1/A2 → GND (addr 0x70);
ch0 → sensor1 SDA/SCL, ch1 → sensor2 SDA/SCL.
**Serial:** `TCA9548A found at 0x70`, both sensors found on ch0/ch1,
`sample` prints both. **Pass:** `status` reports MUX + both OK. **Fail:** mux
not found (A-pins), one sensor missing (channel wiring).

## 05 — DS3231 RTC
**Wiring:** SDA→8, SCL→9, VDD→3V3, GND→GND (0x68).
**Serial:** `DS3231 found at 0x68`. If lost power, set with
`set 12 30 8 12 2026` then `time`. **Pass:** `lostPower` false, time advances
between reads. **Fail:** not found → pull-ups / address / power.

## 06 — White LED
**Wiring:** each LED via MOSFET, gate on GPIO 47/48/45/6.
**Serial:** `all ON 128`, `led 3 200`, `seq`, `sim`. **Pass:** LEDs follow
commands. **Fail:** no light (MOSFET gate / LED polarity), all on at once
(CS not wired per-LED — that's fine, this test has no CS, it's gate-driven).

## 07 — MicroSD
**Wiring:** SCK→12, MISO→13, MOSI→11, CS→10, VDD→3V3, GND.
**Serial:** `Card detected: YES (15.x GB)`, write/read/append/delete OK.
**Pass:** `MICROSD TEST: OK`. **Fail:** `Card detection FAILED` → card / CS /
level shifter; corrupt → reformat card FAT32/exFAT.

## 08 — TFT Touchscreen (UNVERIFIED)
**Wiring:** per your panel. Default in sketch: TFT_CS=15, DC=16, RST=17,
TOUCH_CS=22.
**Serial:** `Display driver: ILI9341 (assumed) 320 x 240`. `touch` prints
raw + mapped coords. **Pass:** colour bars correct orientation, touch coords
track the finger. **Fail:** garbled screen → wrong controller / pins; no touch
→ wrong touch driver / CS. **Stop and ID the panel before trusting results.**

## 09 — Buttons
**Wiring:** GPIO1/2/3 → button → GND, `INPUT_PULLUP`.
**Serial:** `BTN1: SHORT PRESS`, `BTN2: LONG PRESS`, `SIMULTANEOUS: BTN1 BTN2`.
**Pass:** short/long/simultaneous all reported. **Fail:** debounce too short
(flapping) → raise `DEBOUNCE_MS`; button reads wrong → pull-up / wiring.

## 10 — Battery Monitor
**Wiring:** 2S pack → 100 k / 22 k divider → GPIO4 (+100 nF to GND).
**Serial:** `Voltage: 7.82 V Level: ~80%` every 2 s. Low battery warnings at
7.0 V / 6.6 V. **Pass:** reading matches a multimeter within ~0.1 V after
`CAL_OFFSET` tuning. **Fail:** reading near 0 or >3.3 V*2 scale → divider not
wired / wrong pin / R values wrong.

## 11 — Power Supply
**Wiring:** 12 V → 100 k/33 k → GPIO1; 5 V → 100 k/22 k → GPIO2.
**Serial:** rails reported `OK` / `UNDERVOLTAGE` / `OVERVOLTAGE`.
**Pass:** 12 V & 5 V within ±10 %. **Fail:** NOT WIRED (expected if dividers
absent) or wildly wrong → check dividers.

## 12 — I2C Scanner
**Wiring:** SDA→8, SCL→9. **Serial:** lists each found address with a hint.
**Pass:** you see 0x70 (mux), 0x29 (behind mux — may not show on the raw
scan), 0x68 (RTC). **Note:** a found address ≠ a healthy device; confirm by
reading an ID register in the dedicated test.

## 13 — SPI Diagnostic
**Wiring:** SCK→12, MISO→13, MOSI→11, SD_CS→10, TFT_CS→15.
**Serial:** SPI init, MISO idle level, `CMD0 response byte: 0x01` when a card
is present. **Pass:** card responds. **Fail:** `MISO stuck LOW` / `No valid
SD response` → card / CS / wiring.

---

**Record each result in `docs/VALIDATION_REPORT.md`.** A successful compile
does **not** count as a hardware pass.
