# Renalytix — Touchscreen UI Shell (`RenalytixScreen`)

Phase-10 deliverable implementing `docs/UI_DESIGN.md` on the **3.5″ capacitive
panel**. This sketch is the **HMI only** — it owns no sensors, no RTC and no SD
card. It renders a `TestResult` that the rest of the firmware injects, or that
you inject over Serial to validate every state.

> ⚠️ Screening / trend tool. The UI never shows a single precise uACR value and
> always carries the "confirm with a lab" line.

---

## Hardware

**Sunton ESP32-3248S035C** ("CYD" 3.5″)

| Item | Detail |
|------|--------|
| MCU | ESP32-WROOM-32, 240 MHz, 520 KB SRAM, **no PSRAM**, 4 MB flash |
| LCD | ST7796, 320×480, SPI — SCK 14, MOSI 13, MISO 12, DC 2, CS 15 |
| Backlight | GPIO 27 (PWM) |
| Touch | GT911, I²C — SDA 33, SCL 32, INT 36, address `0x5D` or `0x14` |
| Buttons | BTN1 21, BTN2 22, BTN3 35 (input-only — needs an external 10 k pull-up, or set `PIN_BTN3` to `-1`) |

The sketch probes both GT911 addresses at boot and reports which one answered.

---

## Arduino IDE settings

| Menu | Value |
|------|-------|
| Board | **ESP32 Dev Module** |
| CPU Frequency | 240 MHz |
| Flash Size | 4 MB |
| PSRAM | Disabled |
| Partition Scheme | Default 4MB with spiffs |
| Upload Speed | 921600 |

## Libraries

| Library | Version | Notes |
|---------|---------|-------|
| **LovyanGFX** | ≥ 1.1.x | by lovyan03 |
| **LVGL** | **8.3.x only** | by kisvegabor |

LVGL **v9 will not compile** — it renamed `lv_disp_drv_t` / `lv_disp_draw_buf_t`
to `lv_display_t`. This sketch targets the v8 API.

## `lv_conf.h`

| Option | Value | Why |
|--------|-------|-----|
| `LV_COLOR_DEPTH` | `16` | RGB565 panel |
| `LV_MEM_SIZE` | `(48U * 1024U)` | fits the 520 KB SRAM budget |
| `LV_FONT_MONTSERRAT_14` | `1` | required |
| `LV_FONT_MONTSERRAT_16` | `1` | required |
| `LV_FONT_MONTSERRAT_20` | `1` | recommended — headlines |
| `LV_FONT_MONTSERRAT_28` | `1` | recommended — uACR value |

The sketch **builds either way**: `FONT_XL` / `FONT_LG` fall back to 16 px when
20/28 are disabled. Enable them for the intended visual hierarchy.

`LV_TICK_CUSTOM` is handled both ways — the sketch only calls `lv_tick_inc()`
when the custom tick source is off.

---

## Screens

| Screen | Contents |
|--------|----------|
| **Boot / self-test** | 6 subsystem checks, `!` prefix on failure, auto-advances after 2.5 s |
| **Home** | last result card (badge + interval + date), next-step card with Start, 4 stat cells |
| **Test wizard** | 4 steps: confirm sample → insert strip → progress arc with phase text → result preview |
| **Result** | 88 px badge, uACR interval, albumin/creatinine boxes, safety line, View trend / Done |
| **History** | 64 px rows, class chip, 7/30/90-day filter, scrollable |
| **Trend** | log-scale plot (10→1000 mg/g), A1/A2/A3 bands, interval bars, legend |
| **Settings** | calibration, profiles, clock, brightness, Wi-Fi, units, language, about |
| **About** | version + safety text |

Navigation: 3-tab bottom bar (160 × 64 each) on Home/History/Settings. Every
screen is also operable with BTN1 (primary) / BTN2 (back) / BTN3 (next).

---

## Serial commands (115200)

Used to validate every result state without hardware sensors:

```
a1 a2 a3 ind dil fault nocal   show that result state
home hist trend set about       jump to a screen
test                            start the guided test wizard
demo                            reseed the demo history
cal                             touch calibration screen (raw coords on Serial)
touch                           toggle touch-coordinate debug output
help                            list commands
```

Example: open the Serial Monitor, type `a3` + Enter → the Result screen renders
the A3 state and the record is prepended to History and Trend.

---

## Design notes

- **Touch targets** are ≥ 64 × 64 px. The panel is 73.44 × 48.96 mm at
  ~6.54 px/mm, so 64 px ≈ 9.8 mm — inside the 7–10 mm guidance.
- **No colour-only encoding.** Every class carries a letter (`A1`/`A2`/`A3`), a
  word, and an LVGL symbol glyph. A grayscale screenshot stays readable.
- **Geometric glyphs** (● ▲ ■ ◐) are not in LVGL's built-in Montserrat sets, so
  the sketch uses `LV_SYMBOL_OK / _UP / _WARNING / _MINUS / _CLOSE` instead.
- **Draw buffers** are 2 × 480 × 24 px = 46 KB. A full 480 × 320 framebuffer
  would be 307 KB and does not fit without PSRAM.
- **Trend axis is logarithmic** so A1 detail is not crushed; each point is an
  interval bar, not a dot, because the strip is semi-quantitative.
- The demo capture is 8 s (`TEST_DURATION_MS`). Production uses a 60 s read.

---

## Wiring this into the integrated firmware

The sketch exposes the API described in `docs/UI_DESIGN.md`:

```cpp
void ui_show_result(const TestResult& r);   // -> inject_and_show()
void ui_show_error(AcrClass c);             // ACR_FAULT / ACR_NOCAL / ACR_DILUTED
void ui_set_status(const DeviceStatus& s);
```

For the integrated build, replace `test_finish()` with the real optical
capture and call `ui_show_result()` with the computed interval. Nothing else in
the UI needs to change.

---

## Touch calibration

The GT911 range in the `LGFX` class (`x_min 14 / x_max 310 / y_min 5 /
 y_max 448`) is the value that works on the reference panel.

### Automated

```bash
python tools/calibrate_touch.py --list        # find the port
python tools/calibrate_touch.py --port COM5   # tap 4 corners, sketch is patched
```

The script sends `cal`, prompts for **TL, TR, BL, BR**, takes the median of each
burst of readings, fits a line from raw to screen coordinates, and rewrites the
four values in this sketch. Add `--dry-run` to see the result without touching
the file. `--self-test` verifies the maths and the patching with no hardware.

Because the corner targets are inset (their centres sit at 40/440 × 40/280), a
raw reading from a target centre is not the raw value at the panel edge — the
script extrapolates to 0 and 479/319 instead of copying the readings directly.

### Manual

1. Flash the sketch and open Serial Monitor at 115200.
2. Send `cal`.
3. Tap the four corner targets in order: **TL, TR, BL, BR**.
4. Read the `raw` column:

   ```
   raw  310, 448   ->   screen   0,   0
   raw   14, 448   ->   screen 479,   0
   ```

5. `x_min` = raw x at the left corners, `x_max` = right, `y_min` = top,
   `y_max` = bottom. Edit the four values in the `LGFX` constructor and re-flash.

If left/right or top/bottom come out swapped, the panel is rotated relative to
 the default — change `cfg.offset_rotation` in the touch config rather than
 swapping the numbers. The script warns about this instead of writing bad values.

## Status

- Compiles for `esp32:esp32:esp32` (ESP32 Dev Module, 4 MB, no PSRAM).
- **Not yet run on hardware.** No board was attached during development, so
  neither the flash nor the touch calibration has been performed.
