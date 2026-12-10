# Renalytix — Touchscreen UI Design Plan (Phase 10)

Layout and feature plan for the **3.5″ capacitive touch HMI** (`ESP32-3248S035C`,
ST7796 + GT911), driven by **LovyanGFX + LVGL 8.x**. This document is the
phase-10 deliverable referenced by `docs/SYSTEM_INTEGRATION.md`.

> ⚠️ The UI is a **screening / trend** interface. It must never present a
> single precise uACR number, never imply a diagnosis, and must always offer
> the "confirm with a lab" path. See `docs/UACR_ALGORITHM.md`.

---

## 1. Hardware reality check (validated)

The working sketch `src/esp/test/14_esp32_hmi/3.5inch_ESP32_GT911_Minimal.ino`
targets a **Sunton ESP32-3248S035C** ("CYD" 3.5″), not the ESP32-S3 the rest of
the repo assumes. Confirmed from the vendor spec sheet, the ardnew BSP, the
`espboards.dev` pinout and the `esp3d` hardware page:

| Item | ESP32-3248S035C (actual panel) | Repo currently assumes |
|------|-------------------------------|------------------------|
| MCU | **ESP32-WROOM-32**, dual-core LX6 @240 MHz | ESP32-S3 |
| SRAM / PSRAM | 520 KB SRAM, **no PSRAM** | 16 MB flash + OPI PSRAM |
| Flash | 4 MB | 16 MB |
| Display | ST7796, 320×480, SPI, 16-bit | ILI9341 (unverified) |
| Touch | **GT911 capacitive, I²C @ 0x5D or 0x14** | XPT2046 resistive (unverified) |
| LCD SPI | SCK 14, MOSI 13, MISO 12, DC 2, CS 15 | SCK 12, MOSI 11, MISO 13, CS 15 |
| Backlight | GPIO 27 (PWM) | not wired |
| Touch I²C | SDA 33, SCL 32, INT 36 | n/a (SPI CS 22) |
| microSD | CS 5, SCK 18, MOSI 23, MISO 19 | CS 10, SCK 12, MOSI 11, MISO 13 |
| Panel size | 73.44 × 48.96 mm active, ~166 DPI | — |

**Consequences — decide before phase 13:**

1. **Pin map must be rewritten.** `docs/PIN_ASSIGNMENTS.md` and
   `src/esp/renalytix_config.h` currently describe a perfboard S3 build. The
   panel's SD slot (5/18/23/19) and touch bus (33/32) collide with the
   project's SD (10/12/11/13) and sensor I²C (8/9).
2. **No PSRAM changes the memory budget.** A 320×480×16-bit framebuffer is
   307 KB — impossible. LVGL must run on **partial draw buffers** (§7).
3. **Two viable architectures:**
   - **(A) Panel = HMI only** — keep the ESP32-S3 for sensors/RTC/SD and link
     the two over UART/SPI. Cleanest for the existing firmware, but adds a
     second MCU and a protocol.
   - **(B) Panel = whole device** — move sensors, RTC and LEDs onto the
     ESP32-WROOM-32. Fewer parts, but loses PSRAM headroom and forces a full
     pin remap; the Wi-Fi dashboard becomes tight.
   - **Recommendation: (A)** for phase 10–12, because the optical/calibration
     code is already written against the S3 pin map and the TCA9548A bus.

### Bugs in the "working" sketch — fix before building on it

| # | Issue | Fix |
|---|-------|-----|
| 1 | `init_touch()` is **commented out** in `setup()` — the demo has **no touch input at all** | uncomment `init_touch();` |
| 2 | `buf[2][320*10]` allocated but `lv_disp_draw_buf_init(..., screenWidth*70)` registers 70 lines → **buffer overrun / heap corruption** | pass `screenWidth * 10`, or resize the arrays to match |
| 3 | `setRotation(0)` = portrait 320×480 | use `setRotation(1)` for the landscape layout below, and swap the GT911 `x_max`/`y_max` to 480/320 |
| 4 | GT911 address hard-coded `0x5D` | probe `0x5D` then `0x14` (address depends on the INT level at reset) |

---

## 2. Design constraints (computed, not guessed)

At 6.54 px/mm on this panel:

| Constraint | Source | Value on this panel |
|------------|--------|---------------------|
| Minimum touch target | BBC / NN/g: 7–10 mm | **46 px min, 64 px recommended** |
| Comfortable target | NN/g: 1 cm | 65 px |
| WCAG 2.5.5 (AAA) | 44 CSS px | 44 px — below our 64 px floor |
| Body text | legibility at 166 DPI | **≥16 px**, 20 px preferred |
| Headline / result number | — | 28–32 px |
| Contrast | WCAG AA | ≥ 4.5:1 for text |

**Rules that follow:**

- Every tappable element is **≥ 64 × 64 px**, with ≥ 8 px dead space between
  neighbours.
- **Never encode state by colour alone** — every A-class badge carries a
  letter (A1/A2/A3), a word, and a distinct shape/icon. This is required by
  accessibility guidance and by FDA human-factors practice for lay users.
- **Landscape 480 × 320** is the primary orientation: it fits a result card
  plus a trend chart, and matches how the device sits on a counter.
- One primary action per screen. Destructive/irreversible actions get a
  confirmation modal.

---

## 3. Navigation map

```
                    ┌──────────────────┐
                    │ S0  Boot / Self-test │
                    └─────────┬────────┘
                              ▼
        ┌─────────────────────────────────────────┐
        │ S1  Home / Dashboard                    │
        │  ┌───────────┬───────────┬───────────┐  │
        │  │ Home      │ History   │ Settings  │  │  ← 3 tabs, 160×64
        │  └───────────┴───────────┴───────────┘  │
        └───┬──────────────┬──────────────┬───────┘
            ▼              ▼              ▼
      S2 New Test     S4 History      S7 Settings
            │              │              ├─ S7a Calibration
            ▼              ▼              ├─ S7b Profiles
      S3 Result       S5 Trend            ├─ S7c Time / RTC
            │              │              ├─ S7d Wi-Fi dashboard
            └──────────────┴──────────────┴─ S7e About / safety
```

Modals (overlay, block input): **Confirm**, **Error**, **Test in progress**,
**Safety notice**.

Hardware-button fallback (works even if GT911 fails): **BTN1** = primary
action, **BTN2** = back, **BTN3** = next. Every screen must be operable with
these three buttons alone.

---

## 4. Screen layouts (480 × 320, landscape)

### Shared chrome

```
 y=0   ┌──────────────────────────────────────────────────────────┐
       │ Maria  ·  08:42      [SD] [BAT 78%] [Wi-Fi]              │  status bar 28 px
 y=28  ├──────────────────────────────────────────────────────────┤
       │                                                          │
       │                    CONTENT  (228 px)                     │
       │                                                          │
 y=256 ├───────────────┬────────────────┬─────────────────────────┤
       │  ⌂ Home       │  ☰ History     │  ⚙ Settings             │  tab bar 64 px
 y=320 └───────────────┴────────────────┴─────────────────────────┘
         160 px           160 px            160 px
```

Status bar icons are **shape + text**, not colour-only: `SD ✓` / `SD ✕`,
battery as a bar plus `78%`.

---

### S0 — Boot / self-test (blocking, no input)

```
┌──────────────────────────────────────────┐
│              RENALYTIX                   │  32 px
│      Home urine ACR screening            │  16 px
│                                          │
│  ESP32-S3 ............ OK                │
│  Optical sensors ..... OK                │
│  RTC ................. OK                │
│  microSD ............. OK                │
│  Calibration ......... v1.3 ✓            │
│  Battery ............. 78%               │
│                                          │
│  [ Continue ]   ← disabled until all OK  │  200×64
└──────────────────────────────────────────┘
```

Any `✕` turns the row red **and** prefixes it with `!`, and the Continue
button becomes **"Continue in limited mode"** with an explanatory line.
`CALIBRATION MISSING` blocks testing entirely (per `OPTICAL_CALIBRATION.md`).

---

### S1 — Home / Dashboard

```
┌──────────────────────────────────────────────────────────┐
│ Maria · 08:42                    SD ✓   BAT 78%          │
├──────────────────────────────────────────────────────────┤
│ ┌──────────────────────┐  ┌───────────────────────────┐  │
│ │  LAST RESULT         │  │  NEXT STEP                │  │
│ │  ┌────┐              │  │  First-morning urine?     │  │
│ │  │ A2 │  45–120 mg/g │  │  Collect midstream.       │  │
│ │  │ ▲  │  Moderately  │  │                           │  │
│ │  └────┘  increased   │  │  [  Start test  ]         │  │
│ │  12 Dec 2026 07:15   │  │      200×64               │  │
│ └──────────────────────┘  └───────────────────────────┘  │
│ ┌────────────┬────────────┬────────────┬───────────────┐ │
│ │ Albumin    │ Creatinine │ Tests      │ Trend         │ │
│ │ 1+         │ 100 mg/dL  │ 12         │ ▼ improving   │ │
│ └────────────┴────────────┴────────────┴───────────────┘ │
├──────────────────────────────────────────────────────────┤
│  ⌂ Home          ☰ History         ⚙ Settings            │
└──────────────────────────────────────────────────────────┘
```

- Empty state (no records): the left card is replaced by a 3-step "How to
  test" illustration with the Start button.
- The class badge is 96 × 96 with letter + arrow shape + word.
- Tapping the last-result card opens **S3**; tapping Trend opens **S5**.

---

### S2 — New Test wizard (4 steps, one action each)

```
┌──────────────────────────────────────────────────────────┐
│  ← Cancel            Step 2 of 4            ● ● ○ ○      │
├──────────────────────────────────────────────────────────┤
│                                                          │
│        [ illustration: strip in tray ]                   │
│                                                          │
│   Place the strip in the tray, pads facing the           │  20 px
│   sensors. Close the lid fully.                          │
│                                                          │
│   Strip lot:  [ A1234 ]   Expires: 2027-03             │
│                                                          │
│                          [  Next  ]   200×64             │
└──────────────────────────────────────────────────────────┘
```

| Step | Content | Gate |
|------|---------|------|
| 1 | Confirm profile + "first morning, midstream" reminder | tap Next |
| 2 | Insert strip, enter lot/expiry (optional, remembered) | lid closed |
| 3 | **Test in progress** — LED warm-up 3 s, then 60 s read, progress ring + countdown, Cancel | timer |
| 4 | Result (→ S3) | — |

Step 3 must show *what the device is doing* ("Warming LEDs…", "Reading
albumin pad…", "Reading creatinine pad…") — lay-user guidance per FDA
human-factors practice, and it makes a stuck sensor obvious.

---

### S3 — Result card

```
┌──────────────────────────────────────────────────────────┐
│  ← Back        Result · 12 Dec 2026 07:15                │
├──────────────────────────────────────────────────────────┤
│  ┌────────┐   uACR                                        │
│  │   A2   │   45 – 120 mg/g                               │  32 px
│  │   ▲    │   Moderately increased                        │  20 px
│  │Moderate│                                              │
│  └────────┘                                              │
│  ┌──────────────────────┬──────────────────────────────┐ │
│  │ Albumin  1+          │ Creatinine  100 mg/dL        │ │
│  │ 30–300 mg/L          │ 50–200 mg/dL                 │ │
│  └──────────────────────┴──────────────────────────────┘ │
│  ⓘ Screening only. Confirm with a lab test.              │  16 px
│  Cal v1.3 · saved to SD                                  │  14 px
├──────────────────────────────────────────────────────────┤
│  [ View trend ]        [ Done ]                          │
└──────────────────────────────────────────────────────────┘
```

**State variants — all must be designed, not just the happy path:**

| State | Badge | Headline | Extra line |
|-------|-------|----------|-----------|
| A1 | `A1` ● | `uACR < 30 mg/g` | "Normal to mildly increased" |
| A2 | `A2` ▲ | `30 – 300 mg/g` | "Moderately increased" |
| A3 | `A3` ■ | `uACR > 300 mg/g` | "Severely increased" |
| Straddles a boundary | `A1/A2` ◐ | `30 mg/g boundary` | "Indeterminate — repeat the test" |
| Diluted | `—` | `uACR indeterminate` | "Creatinine too low — use a first-morning sample" |
| Sensor fault | `!` | `Test failed` | "Sensor not responding — check the strip tray" |
| Calibration missing | `!` | `Cannot test` | "Device not calibrated — see Settings" |

Per KDIGO 2024 practice points, an A2/A3 result must carry the
**"confirm with a lab"** line and, on the trend screen, a note that a single
sample is not diagnostic. This is not optional copy.

---

### S4 — History

```
┌──────────────────────────────────────────────────────────┐
│  ← Back            History              [ 30 days ▾ ]    │
├──────────────────────────────────────────────────────────┤
│  12 Dec 07:15   [A2 ▲]   45–120 mg/g      ›              │  64 px rows
│  10 Dec 07:02   [A2 ▲]   38–110 mg/g      ›              │
│  08 Dec 06:58   [A1 ●]   < 30 mg/g        ›              │
│  05 Dec 07:20   [A1 ●]   < 30 mg/g        ›              │
│  ...                                                     │
├──────────────────────────────────────────────────────────┤
│  ⌂ Home          ☰ History         ⚙ Settings            │
└──────────────────────────────────────────────────────────┘
```

Rows are 64 px (touch target). Long-press a row → delete confirmation.
Swipe is **not** used (unreliable on a 3.5″ panel and inaccessible).

---

### S5 — Trend chart

```
┌──────────────────────────────────────────────────────────┐
│  ← Back      Trend · last 90 days      [ 7 | 30 | 90 ]   │
├──────────────────────────────────────────────────────────┤
│ 1000 ┤                                                   │
│      │ ░░░░░░░░░░░░░░░░░░░░░░░░░░░  A3 (>300)           │
│  300 ┼───────────────────────────────────────────────    │
│      │ ▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒  A2 (30–300)         │
│   30 ┼────────────────────────────────────────────────── │
│      │ ▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓  A1 (<30)           │
│    0 ┴───────────────────────────────────────────────    │
│        Dec 1        Dec 5        Dec 10                  │
│  ● A1   ▲ A2   ■ A3   ◐ indeterminate                    │
└──────────────────────────────────────────────────────────┘
```

- **Log y-axis** (10 → 1000 mg/g) so A1 detail is not crushed.
- Each point is drawn as an **interval bar** (low→high), not a dot — the
  device is semi-quantitative and the chart must not imply precision.
- Band shading uses pattern + label, not colour alone.
- Indeterminate points are hollow ◐ markers with a dashed bar.

---

### S6 — Profiles

Up to 4 profiles, 64 px rows: initials avatar, name, last test date.
Add/edit via an on-screen keyboard (LVGL `lv_keyboard`, 48 px keys) or
import from `profiles.json` on the SD card.

---

### S7 — Settings

```
┌──────────────────────────────────────────────────────────┐
│  ← Back            Settings                              │
├──────────────────────────────────────────────────────────┤
│  Calibration            v1.3 · 08 Dec 2026            ›  │
│  Profiles               3 users                       ›  │
│  Date & time            12 Dec 2026 08:42             ›  │
│  Screen brightness      ▮▮▮▮▮▮▯▯  (PWM on GPIO 27)       │
│  Wi-Fi dashboard        Off                           ›  │
│  Units                  mg/g                          ›  │
│  Language               English / Filipino            ›  │
│  About & safety         v1.0.0                        ›  │
└──────────────────────────────────────────────────────────┘
```

- **Calibration** screen shows version, capture date, and per-sensor
  white/dark reference status; it is **read-only** on the device (recalibration
  happens over serial/SD to avoid accidental changes).
- **Wi-Fi dashboard** is off by default and shows a persistent warning that
  records are visible to anyone on the same network (see
  `src/esp/integrated/README.md`).
- **Language**: English + Filipino is a reasonable default for a home-use
  device in this market; keep all strings in one `strings.h` table.

---

## 5. Feature set by priority

### MVP (phase 10 — must ship)

| # | Feature | Why |
|---|---------|-----|
| 1 | Guided 4-step test wizard with progress + cancel | Prevents the most common lay-user use error |
| 2 | Result card with **interval**, A-class, and all 7 states | Core output; `UACR_ALGORITHM.md` compliance |
| 3 | Persistent "screening only / confirm with lab" line | KDIGO + FDA home-use labeling |
| 4 | History list with delete confirmation | Trend tracking is the stated product goal |
| 5 | Trend chart with interval bars + log axis | The differentiator vs a one-shot strip reader |
| 6 | Settings: brightness, time, units, about | Basic device control |
| 7 | Hardware-button fallback on every screen | Touch controller is the least reliable part |
| 8 | Status bar: SD, battery, calibration, clock | Surfaces faults before a test is wasted |

### Phase 11–12 (after storage + web)

| # | Feature | Why |
|---|---------|-----|
| 9 | Profiles (up to 4) | Shared household device |
| 10 | Strip lot / expiry capture | Traceability; expiry is a real error source |
| 11 | Reminder ("next test due in 3 months") | KDIGO repeat-testing cadence |
| 12 | Export to SD / QR of last result | Hand-off to a clinician |
| 13 | Wi-Fi dashboard toggle | Phase 12, off by default |
| 14 | Language toggle EN/FIL | Home-use accessibility |

### Explicitly out of scope

- Any "diagnosis", risk score, or eGFR estimate.
- Cloud sync / accounts (no TLS, no auth on this MCU).
- Multi-touch gestures, swipes, pinch-zoom.
- Animations beyond a progress ring (no PSRAM, 240 MHz LX6).

---

## 6. Interaction rules

1. **One primary action per screen**, bottom-right, 200 × 64.
2. **Back is always top-left** and always works; Cancel during a test asks
   for confirmation.
3. **No destructive action without a modal** ("Delete this result?" → Delete /
   Keep).
4. **Feedback within 100 ms** of every tap (button state change), even if the
   action takes seconds.
5. **Never block the UI thread** — the capture runs on a timer/state machine;
   LVGL keeps rendering the progress ring.
6. **Timeouts everywhere**: sensor read 2 s, SD write 1 s, touch release 5 s.
   A timeout produces a named error state, never a frozen screen.
7. **Idle → dim** after 60 s, sleep after 3 min; any touch or button wakes.

---

## 7. LVGL implementation notes

- **Version:** LVGL **8.x** (the working sketch uses the v8 `lv_disp_drv_t` /
  `lv_disp_draw_buf_t` API). Do not mix in v9 examples.
- **Draw buffers (no PSRAM):**

  | Mode | Buffer | RAM |
  |------|--------|-----|
  | Safe (recommended) | 2 × 480 × 24 px, 16-bit | 46 KB |
  | Faster | 2 × 480 × 40 px | 77 KB |
  | Never | full 480 × 320 framebuffer | 307 KB — impossible |

  Use `tft.pushImageDMA()` in the flush callback (already in the sketch) and
  `lv_disp_flush_ready()` immediately after queuing.
- **Memory budget on 520 KB SRAM:** LVGL heap 48–64 KB, draw buffers 46 KB,
  Wi-Fi stack ~50 KB (only when the dashboard is on), SD + sensor buffers
  ~16 KB. Keep Wi-Fi **off during a test**.
- **Screens:** one `lv_obj_t*` per screen, created once at boot, switched with
  `lv_scr_load_anim(..., LV_SCR_LOAD_ANIM_NONE, 0, 0, false)` — no animation,
  to avoid redraw cost.
- **Styles:** define 6 shared styles (screen, card, primary-btn, tab-btn,
  badge-A1/A2/A3, muted-text) in `ui_theme.h`; never set colours inline.
- **Strings:** all user-facing text in `ui_strings.h` as `const char*` tables
  keyed by enum, so the EN/FIL toggle is a pointer swap.
- **Fonts:** Montserrat 14/16/20/28 (LVGL built-ins) — enable only these four
  in `lv_conf.h` to save flash.
- **Touch:** GT911 via `lgfx::Touch_GT911`, `i2c_addr` probed at 0x5D then
  0x14, `x_max`/`y_max` swapped for landscape. Debounce in
  `my_touchpad_read()` with a 30 ms minimum press.
- **Suggested file split** (matches `SYSTEM_INTEGRATION.md`):

  ```
  integrated/include/
    ui.h          # screen state machine + public API
    ui_theme.h    # styles, colours, sizes
    ui_strings.h  # EN/FIL string tables
    ui_screens.h  # per-screen builders
  integrated/lib/ui/
    ui_home.cpp, ui_test.cpp, ui_result.cpp,
    ui_history.cpp, ui_trend.cpp, ui_settings.cpp
  ```

- **Public API** the rest of the firmware calls:

  ```cpp
  void ui_begin();                       // after lv_init + drivers
  void ui_tick();                        // call from loop(), non-blocking
  void ui_show_result(const TestResult&);
  void ui_show_error(ErrorCode, const char* detail);
  void ui_set_status(const DeviceStatus&);   // battery, SD, cal, clock
  void ui_set_progress(uint8_t pct, const char* phase);
  ```

---

## 8. Phase-10 acceptance criteria

- [ ] All 8 MVP screens reachable with **touch only** and with **buttons only**.
- [ ] Every tappable element ≥ 64 × 64 px, verified with a tap-grid overlay.
- [ ] All 7 result states render correctly from injected test data.
- [ ] No screen blocks longer than 100 ms; capture runs on a state machine.
- [ ] Peak heap during a full test < 200 KB (log `ESP.getFreeHeap()`).
- [ ] Touch works after a cold boot with the panel's GT911 at either address.
- [ ] "Screening only — confirm with a lab" visible on S3 and S5.
- [ ] No colour-only encoding anywhere (grayscale screenshot still readable).

---

## 9. Sources used to validate this plan

- Sunton **ESP32-3248S035** spec sheet (ST7796, 320×480, 73.44 × 48.96 mm,
  5 V / ~160 mA) — `pueo.magikh0e.pl/lcd files/ESP32-3248S035_Specifications-EN.pdf`
- ardnew **ESP32-3248S035 BSP** (ESP32-WROOM-32, 520 KB SRAM, GT911 I²C,
  LVGL 9 reference) — `github.com/ardnew/ESP32-3248S035`
- **espboards.dev** CYD 3248S035 pinout (TFT 14/13/12/15/2/27, GT911 SDA 33,
  SD 5/18/23/19) — `espboards.dev/esp32/cyd-esp32-3248s035`
- **ESP3D** hardware page (GT911 at 0x5D **or** 0x14, no PSRAM)
- **KDIGO 2024 CKD Guideline**, Table 3 — A1 <30, A2 30–300, A3 >300 mg/g;
  Practice Point 1.3.1.2 (confirm strip-positive albuminuria by quantitative
  lab ACR, repeat first-morning sample)
- **National Kidney Foundation** uACR patient page — traffic-light framing,
  "often needs to be repeated to confirm"
- **FDA** *Applying Human Factors and Usability Engineering to Medical
  Devices* + OTC/home-use guidance — design out use errors, prompts, plain
  language, redundant formats
- **Nielsen Norman Group** / **BBC accessibility** / **WCAG 2.5.5** — 7–10 mm
  (≈46–65 px here) touch targets, 44 px absolute floor
- **Qt / ICS embedded-UX guidance** — specify targets in millimetres, not
  pixels; one primary action per screen on small panels
