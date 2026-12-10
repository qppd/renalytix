/* ==========================================================================
   Renalytix — Touchscreen UI Shell  (Phase 10)
   --------------------------------------------------------------------------
   Implements the layout and feature plan in docs/UI_DESIGN.md on the
   ESP32-3248S035C panel (ST7796 320x480 + GT911 capacitive touch).

   THIS SKETCH IS THE HMI ONLY. It owns no sensors, no RTC and no SD card.
   It renders a TestResult that the rest of the firmware injects through
   ui_show_result() / ui_show_error(), or that you inject over Serial for
   validation (see the command list below).

   ---------------------------------------------------------------------------
   HARDWARE  (Sunton ESP32-3248S035C — "CYD" 3.5")
     MCU        ESP32-WROOM-32, 240 MHz, 520 KB SRAM, NO PSRAM, 4 MB flash
     LCD        ST7796, 320x480, SPI   SCK 14  MOSI 13  MISO 12  DC 2  CS 15
     Backlight  GPIO 27 (PWM)
     Touch      GT911, I2C             SDA 33  SCL 32  INT 36   addr 0x5D/0x14
     Buttons    BTN1 21  BTN2 22  BTN3 35  (35 is input-only: needs an
                external 10k pull-up, or set PIN_BTN3 to -1)

   ---------------------------------------------------------------------------
   ARDUINO IDE SETTINGS
     Board            : "ESP32 Dev Module"
     CPU Frequency    : 240 MHz
     Flash Size       : 4 MB
     PSRAM            : Disabled
     Partition Scheme : Default 4MB with spiffs
     Upload Speed     : 921600

   LIBRARIES
     LovyanGFX  (>= 1.1.x)      "LovyanGFX" by lovyan03
     LVGL       (8.3.x ONLY)    "lvgl" by kisvegabor
       -> This sketch uses the LVGL v8 API (lv_disp_drv_t / lv_disp_draw_buf_t).
          LVGL v9 renamed these to lv_display_t and will NOT compile.

   lv_conf.h REQUIRED OPTIONS
     #define LV_COLOR_DEPTH          16
     #define LV_MEM_SIZE             (48U * 1024U)
     #define LV_FONT_MONTSERRAT_14   1     (required)
     #define LV_FONT_MONTSERRAT_16   1     (required)
     #define LV_FONT_MONTSERRAT_20   1     (recommended - headline text)
     #define LV_FONT_MONTSERRAT_28   1     (recommended - uACR value)
     #define LV_USE_LOG              0

     The sketch degrades gracefully: with 20/28 disabled it draws 16 px
     headlines (see the FONT_XL / FONT_LG aliases below), so it always
     builds. Enable 20 and 28 for the intended visual hierarchy.

   ---------------------------------------------------------------------------
   SERIAL COMMANDS (115200 baud) — used to validate every result state
     a1 a2 a3 ind dil fault nocal   show that result state
     home hist trend set about       jump to a screen
     test                           start the guided test wizard
     demo                           reseed the demo history
     cal                            run touch calibration, save result to NVS
     calinfo                        print the stored touch calibration
     calreset                       erase the stored touch calibration
     touch                          toggle touch coordinate debug output
     help                           list commands

   PERSISTENCE
     The GT911 calibration lives in NVS (namespace "renalytix", key
     "touchcal") and is applied on every boot, so re-flashing the sketch does
     not require re-calibrating and calibrating does not require recompiling.
     Touch calibration is also reachable from Settings in the UI.

   ========================================================================== */

#define LGFX_USE_V1
#include <Arduino.h>
#include <Wire.h>
#include <Preferences.h>
#include <math.h>
#include <string.h>
#include <LovyanGFX.hpp>
#include <lvgl.h>

/* ==========================================================================
   1. BUILD CONFIG
   ========================================================================== */

#define SCREEN_W          480
#define SCREEN_H          320
#define DRAW_BUF_LINES    24          /* 2 x 480 x 24 x 2 B = 46 KB        */
#define UI_MAX_RECORDS    48
#define UI_MAX_PROFILES   4
#define UI_MAX_STATUSBARS 10

/* Panel pins — see docs/UI_DESIGN.md section 1 */
#define PIN_TFT_SCK       14
#define PIN_TFT_MOSI      13
#define PIN_TFT_MISO      12
#define PIN_TFT_DC         2
#define PIN_TFT_CS        15
#define PIN_TFT_BL        27
#define PIN_TOUCH_SDA     33
#define PIN_TOUCH_SCL     32
#define PIN_TOUCH_INT     36

/* Hardware-button fallback. Set to -1 to disable a button. */
#define PIN_BTN1          21
#define PIN_BTN2          22
#define PIN_BTN3          35

/* Demo capture duration. Production uses a 60 s read (see UACR_ALGORITHM). */
#define TEST_DURATION_MS  8000
#define BOOT_HOLD_MS      2500

/* ==========================================================================
   2. THEME
   ========================================================================== */

#define C_BG        0x0F1115
#define C_CARD      0x1A1D23
#define C_CARD2     0x14171C
#define C_TEXT      0xE8EAED
#define C_MUTED     0x9AA0A6
#define C_LINE      0x3A3F47
#define C_ACCENT    0x2D7FF9
#define C_ACCENT_D  0x1B4F9E
#define C_WHITE     0xFFFFFF

#define C_A1        0x1B7F4B
#define C_A2        0x8A5200
#define C_A3        0xB3261E
#define C_INDET     0x4A4F57
#define C_FAULT     0x7A1B1B
#define C_NOCAL     0x6B4E00

#define C_BAND_A1   0x10241A
#define C_BAND_A2   0x2A2210
#define C_BAND_A3   0x2A1414

/* --- font aliases -------------------------------------------------------
   The design calls for 20 px and 28 px headlines. Those glyph sets only
   exist when LV_FONT_MONTSERRAT_20 / _28 are enabled in lv_conf.h, so fall
   back to 16 px and still build. Enable them for the intended look. */
#if LV_FONT_MONTSERRAT_28
  #define FONT_XL &lv_font_montserrat_28
#else
  #define FONT_XL &lv_font_montserrat_16
#endif

#if LV_FONT_MONTSERRAT_20
  #define FONT_LG &lv_font_montserrat_20
#else
  #define FONT_LG &lv_font_montserrat_16
#endif

#define FONT_MD &lv_font_montserrat_16
#define FONT_SM &lv_font_montserrat_14

/* ==========================================================================
   3. DATA MODEL
   ========================================================================== */

enum AcrClass : uint8_t {
  ACR_A1 = 0,
  ACR_A2,
  ACR_A3,
  ACR_INDET,
  ACR_DILUTED,
  ACR_FAULT,
  ACR_NOCAL
};

struct TestResult {
  uint32_t epoch;        /* seconds since 1970 (software clock)            */
  AcrClass cls;
  float    uacrLo, uacrHi;
  float    albLo, albHi;
  float    crLo, crHi;
  char     albCat[12];
  char     crCat[12];
  char     calVer[8];
  bool     valid;
};

struct Profile {
  char name[16];
  char initials[4];
};

struct DeviceStatus {
  int  batteryPct;       /* -1 = USB / unknown                             */
  bool sdOk;
  bool calOk;
  char calVer[8];
};

struct ClassStyle {
  uint32_t    bg;
  const char* letter;
  const char* glyph;
  const char* word;
  const char* headline;
  const char* sub;
};

/* ==========================================================================
   4. GLOBALS
   ========================================================================== */

static TestResult   gRecords[UI_MAX_RECORDS];
static uint8_t      gRecordCount = 0;
static Profile      gProfiles[UI_MAX_PROFILES];
static uint8_t      gProfileCount = 0;
static uint8_t      gActiveProfile = 0;
static DeviceStatus gStatus;

static uint32_t gEpoch = 0;
static uint32_t gMsAcc = 0;
static uint32_t gLastMillis = 0;

static bool     gTouchDebug = false;
static uint8_t  gGt911Addr = 0x5D;

/* Touch calibration is the 8 raw corner points LovyanGFX needs to build its
   touch affine. It lives in NVS so it survives a re-flash. */
static uint16_t gTouchParams[8];
static bool     gTouchCalStored = false;
static bool     gCalRequested   = false;

/* Screens */
static lv_obj_t* scrBoot    = NULL;
static lv_obj_t* scrHome    = NULL;
static lv_obj_t* scrTest    = NULL;
static lv_obj_t* scrResult  = NULL;
static lv_obj_t* scrHistory = NULL;
static lv_obj_t* scrTrend   = NULL;
static lv_obj_t* scrSettings= NULL;
static lv_obj_t* scrAbout   = NULL;
static lv_obj_t* gTouchCalLbl = NULL;

/* Dynamic containers rebuilt on demand */
static lv_obj_t* gResultBody  = NULL;
static lv_obj_t* gHistoryList = NULL;
static lv_obj_t* gTrendPlot   = NULL;
static lv_obj_t* gTrendAxis   = NULL;
static lv_obj_t* gTrendLegend = NULL;
static lv_obj_t* gHomeBody    = NULL;

/* Test wizard widgets */
static lv_obj_t* gTestStepLbl = NULL;
static lv_obj_t* gTestDots    = NULL;
static lv_obj_t* gTestBody    = NULL;
static lv_obj_t* gTestArc     = NULL;
static lv_obj_t* gTestArcLbl  = NULL;
static lv_obj_t* gTestPhase   = NULL;
static lv_obj_t* gTestNextBtn = NULL;
static lv_obj_t* gTestNextLbl = NULL;

/* Status-bar time labels (updated once per second) */
static lv_obj_t* gTimeLbl[UI_MAX_STATUSBARS];
static uint8_t   gTimeLblN = 0;

/* Wizard state */
static uint8_t  gTestStep = 0;          /* 0 = idle, 1..4 = step          */
static uint32_t gTestStart = 0;
static TestResult gPending;             /* result produced by the wizard  */

/* History / trend range filter */
static uint16_t gRangeDays = 30;

/* ==========================================================================
   5. FORWARD DECLARATIONS
   ========================================================================== */

static void show_screen(lv_obj_t* s);
static void build_home(void);
static void build_history(void);
static void build_trend(void);
static void build_result(void);
static void build_test(void);
static void build_settings(void);
static void build_about(void);
static void build_boot(void);
static void refresh_home(void);
static void refresh_history(void);
static void refresh_trend(void);
static void refresh_result(void);
static void test_goto_step(uint8_t step);
static void cb_cal_start(lv_event_t*);
static void test_finish(void);
static void ui_tick(void);
static void seed_demo(void);
static void fill_result(TestResult* r, AcrClass c, uint32_t epoch);

/* ==========================================================================
   6. DISPLAY DRIVER (LovyanGFX)
   ========================================================================== */

class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ST7796 _panel;
  lgfx::Bus_SPI      _bus;
  lgfx::Light_PWM    _light;
  lgfx::Touch_GT911  _touch;

public:
  LGFX(void) {
    {
      auto cfg = _bus.config();
      cfg.spi_host    = HSPI_HOST;
      cfg.spi_mode    = 0;
      cfg.freq_write  = 80000000;
      cfg.freq_read   = 40000000;
      cfg.spi_3wire   = true;
      cfg.use_lock    = true;
      cfg.dma_channel = SPI_DMA_CH_AUTO;
      cfg.pin_sclk    = PIN_TFT_SCK;
      cfg.pin_mosi    = PIN_TFT_MOSI;
      cfg.pin_miso    = PIN_TFT_MISO;
      cfg.pin_dc      = PIN_TFT_DC;
      _bus.config(cfg);
      _panel.setBus(&_bus);
    }
    {
      auto cfg = _panel.config();
      cfg.pin_cs           = PIN_TFT_CS;
      cfg.pin_rst          = -1;
      cfg.pin_busy         = -1;
      cfg.panel_width      = 320;
      cfg.panel_height     = 480;
      cfg.offset_x         = 0;
      cfg.offset_y         = 0;
      cfg.offset_rotation  = 0;
      cfg.dummy_read_pixel = 8;
      cfg.dummy_read_bits  = 1;
      cfg.readable         = true;
      cfg.invert           = false;
      cfg.rgb_order        = false;
      cfg.dlen_16bit       = false;
      cfg.bus_shared       = true;
      _panel.config(cfg);
    }
    {
      auto cfg = _light.config();
      cfg.pin_bl      = PIN_TFT_BL;
      cfg.invert      = false;
      cfg.freq        = 1200;
      cfg.pwm_channel = 7;
      _light.config(cfg);
      _panel.setLight(&_light);
    }
    {
      auto cfg = _touch.config();
      cfg.pin_int        = (gpio_num_t)PIN_TOUCH_INT;
      cfg.pin_sda        = (gpio_num_t)PIN_TOUCH_SDA;
      cfg.pin_scl        = (gpio_num_t)PIN_TOUCH_SCL;
      cfg.i2c_addr       = 0x5D;
      cfg.i2c_port       = 0;
      cfg.freq           = 800000;
      cfg.x_min          = 14;
      cfg.x_max          = 310;
      cfg.y_min          = 5;
      cfg.y_max          = 448;
      cfg.offset_rotation= 0;
      cfg.bus_shared     = false;
      _touch.config(cfg);
      _panel.setTouch(&_touch);
    }
    setPanel(&_panel);
  }

  /* Re-apply the GT911 address before init(). */
  void setTouchAddress(uint8_t addr) {
    auto cfg = _touch.config();
    cfg.i2c_addr = addr;
    _touch.config(cfg);
  }
};

static LGFX tft;

static lv_disp_draw_buf_t gDrawBuf;
static lv_disp_drv_t      gDispDrv;
static lv_indev_drv_t     gIndevDrv;

/* The draw buffers are heap-allocated, not static: 46 KB of .bss would push
   the ESP32-WROOM-32's dram0 segment over its ~360 KB static limit
   (linker: "dram0_0_seg overflowed"). The heap still fits in the 520 KB of
   SRAM, so the cost is only the allocation-time check. */
static lv_color_t* gBuf1 = NULL;
static lv_color_t* gBuf2 = NULL;
static const size_t gBufBytes = SCREEN_W * DRAW_BUF_LINES * sizeof(lv_color_t);

static void disp_flush(lv_disp_drv_t* drv, const lv_area_t* area, lv_color_t* px) {
  const uint32_t w = (uint32_t)(area->x2 - area->x1 + 1);
  const uint32_t h = (uint32_t)(area->y2 - area->y1 + 1);
  tft.startWrite();
  tft.pushImage(area->x1, area->y1, w, h, (lgfx::rgb565_t*)px);
  tft.endWrite();
  lv_disp_flush_ready(drv);
}

static void touch_read(lv_indev_drv_t* drv, lv_indev_data_t* data) {
  uint16_t x = 0, y = 0;
  if (tft.getTouch(&x, &y)) {
    if (x >= SCREEN_W) x = SCREEN_W - 1;
    if (y >= SCREEN_H) y = SCREEN_H - 1;
    data->state   = LV_INDEV_STATE_PR;
    data->point.x = x;
    data->point.y = y;
    if (gTouchDebug) Serial.printf("touch %u,%u\n", x, y);
  } else {
    data->state = LV_INDEV_STATE_REL;
  }
}

/* ==========================================================================
   7. SMALL HELPERS
   ========================================================================== */

static int32_t days_from_civil(int y, unsigned m, unsigned d) {
  y -= (m <= 2) ? 1 : 0;
  const int32_t era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned)(y - era * 400);
  const unsigned doy = (153u * (m + (m > 2 ? -3u : 9u)) + 2u) / 5u + d - 1u;
  const unsigned doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;
  return era * 146097 + (int32_t)doe - 719468;
}

static void civil_from_days(int32_t z, int* y, int* m, int* d) {
  z += 719468;
  const int32_t era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = (unsigned)(z - era * 146097);
  const unsigned yoe = (doe - doe / 1460u + doe / 36524u - doe / 146096u) / 365u;
  const int32_t yy   = (int32_t)yoe + era * 400;
  const unsigned doy = doe - (365u * yoe + yoe / 4u - yoe / 100u);
  const unsigned mp  = (5u * doy + 2u) / 153u;
  const unsigned dd  = doy - (153u * mp + 2u) / 5u + 1u;
  const unsigned mm  = mp + (mp < 10u ? 3u : (unsigned)-9);
  *y = (int)(yy + (mm <= 2u));
  *m = (int)mm;
  *d = (int)dd;
}

static void fmt_date(uint32_t epoch, char* out, size_t n) {
  static const char* MON[] = {"Jan","Feb","Mar","Apr","May","Jun",
                              "Jul","Aug","Sep","Oct","Nov","Dec"};
  int y, m, d;
  civil_from_days((int32_t)(epoch / 86400u), &y, &m, &d);
  snprintf(out, n, "%d %s %d", d, MON[(m - 1) % 12], y);
}

static void fmt_time(uint32_t epoch, char* out, size_t n) {
  const uint32_t s = epoch % 86400u;
  snprintf(out, n, "%02u:%02u", (unsigned)(s / 3600u), (unsigned)((s % 3600u) / 60u));
}

static void fmt_datetime(uint32_t epoch, char* out, size_t n) {
  char d[20], t[8];
  fmt_date(epoch, d, sizeof(d));
  fmt_time(epoch, t, sizeof(t));
  snprintf(out, n, "%s %s", d, t);
}

static ClassStyle class_style(AcrClass c) {
  switch (c) {
    case ACR_A1:     return {C_A1,    "A1",    LV_SYMBOL_OK,      "Normal",  "< 30 mg/g",           "Normal to mildly increased"};
    case ACR_A2:     return {C_A2,    "A2",    LV_SYMBOL_UP,      "Moderate","30 - 300 mg/g",       "Moderately increased"};
    case ACR_A3:     return {C_A3,    "A3",    LV_SYMBOL_WARNING, "Severe",  "> 300 mg/g",          "Severely increased"};
    case ACR_INDET:  return {C_INDET, "A1/A2", LV_SYMBOL_MINUS,   "Uncertain","30 mg/g boundary",   "Indeterminate - repeat the test"};
    case ACR_DILUTED:return {C_INDET, "-",     LV_SYMBOL_MINUS,   "Diluted", "uACR indeterminate",  "Creatinine too low - use a first-morning sample"};
    case ACR_FAULT:  return {C_FAULT, "!",     LV_SYMBOL_CLOSE,   "Fault",   "Test failed",         "Sensor not responding - check the strip tray"};
    default:         return {C_NOCAL, "!",     LV_SYMBOL_WARNING, "No cal",  "Cannot test",         "Device not calibrated - see Settings"};
  }
}

static uint32_t class_color(AcrClass c) {
  switch (c) {
    case ACR_A1:      return C_A1;
    case ACR_A2:      return C_A2;
    case ACR_A3:      return C_A3;
    case ACR_FAULT:   return C_FAULT;
    case ACR_NOCAL:   return C_NOCAL;
    default:          return C_INDET;
  }
}

/* --- widget factories ---------------------------------------------------- */

static lv_obj_t* mk_obj(lv_obj_t* parent, int x, int y, int w, int h,
                        uint32_t bg, int radius) {
  lv_obj_t* o = lv_obj_create(parent);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, w, h);
  lv_obj_set_style_bg_color(o, lv_color_hex(bg), 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(o, radius, 0);
  lv_obj_set_style_border_width(o, 0, 0);
  lv_obj_set_style_pad_all(o, 0, 0);
  lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
  return o;
}

static lv_obj_t* mk_label(lv_obj_t* parent, const char* txt, const lv_font_t* font,
                          uint32_t color, int x, int y, int w, int h) {
  lv_obj_t* l = lv_label_create(parent);
  lv_label_set_text(l, txt);
  lv_obj_set_style_text_font(l, font, 0);
  lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
  lv_obj_set_pos(l, x, y);
  if (w > 0) lv_obj_set_width(l, w);
  if (h > 0) lv_obj_set_height(l, h);
  return l;
}

static lv_obj_t* mk_wrap(lv_obj_t* parent, const char* txt, const lv_font_t* font,
                         uint32_t color, int x, int y, int w, int h) {
  lv_obj_t* l = mk_label(parent, txt, font, color, x, y, w, h);
  lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
  return l;
}

static lv_obj_t* mk_button(lv_obj_t* parent, const char* txt, int x, int y,
                           int w, int h, uint32_t bg, uint32_t fg,
                           lv_event_cb_t cb, void* ud, const lv_font_t* font) {
  lv_obj_t* b = lv_btn_create(parent);
  lv_obj_set_pos(b, x, y);
  lv_obj_set_size(b, w, h);
  lv_obj_set_style_bg_color(b, lv_color_hex(bg), 0);
  lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(b, 12, 0);
  lv_obj_set_style_shadow_width(b, 0, 0);
  lv_obj_set_style_border_width(b, 0, 0);
  lv_obj_set_style_pad_all(b, 0, 0);
  if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, ud);
  lv_obj_t* l = lv_label_create(b);
  lv_label_set_text(l, txt);
  lv_obj_set_style_text_font(l, font, 0);
  lv_obj_set_style_text_color(l, lv_color_hex(fg), 0);
  lv_obj_center(l);
  return b;
}

static lv_obj_t* mk_badge(lv_obj_t* parent, AcrClass c, int x, int y, int size) {
  ClassStyle s = class_style(c);
  lv_obj_t* b = mk_obj(parent, x, y, size, size, s.bg, 16);

  lv_obj_t* l = mk_label(b, s.letter, (size >= 96) ? FONT_XL
                                                   : FONT_LG,
                         C_WHITE, 0, 6, size, 34);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);

  lv_obj_t* g = mk_label(b, s.glyph, FONT_LG, C_WHITE, 0, 40, size, 24);
  lv_obj_set_style_text_align(g, LV_TEXT_ALIGN_CENTER, 0);

  lv_obj_t* w = mk_wrap(b, s.word, FONT_SM, C_WHITE, 0, 66, size, 30);
  lv_obj_set_style_text_align(w, LV_TEXT_ALIGN_CENTER, 0);
  return b;
}

/* --- shared chrome ------------------------------------------------------- */

static void add_statusbar(lv_obj_t* parent) {
  lv_obj_t* bar = mk_obj(parent, 0, 0, SCREEN_W, 28, C_CARD2, 0);

  char name[20];
  snprintf(name, sizeof(name), "%s", gProfiles[gActiveProfile].name);
  mk_label(bar, name, FONT_SM, C_TEXT, 10, 6, 120, 18);

  char t[8];
  fmt_time(gEpoch, t, sizeof(t));
  lv_obj_t* tl = mk_label(bar, t, FONT_SM, C_MUTED, 96, 6, 60, 18);
  if (gTimeLblN < UI_MAX_STATUSBARS) gTimeLbl[gTimeLblN++] = tl;

  /* Right side: SD, battery, calibration — shape + text, never colour alone */
  char right[48];
  snprintf(right, sizeof(right), "SD %s   %s   CAL %s",
           gStatus.sdOk ? "OK" : "--",
           gStatus.batteryPct < 0 ? "USB" : "BAT",
           gStatus.calOk ? "OK" : "!!");
  lv_obj_t* r = mk_label(bar, right, FONT_SM,
                         gStatus.calOk ? C_MUTED : C_A3, 250, 6, 220, 18);
  lv_obj_set_style_text_align(r, LV_TEXT_ALIGN_RIGHT, 0);
}

static void add_tabbar(lv_obj_t* parent, uint8_t active) {
  lv_obj_t* bar = mk_obj(parent, 0, 256, SCREEN_W, 64, C_CARD2, 0);
  const char* names[3] = {"Home", "History", "Settings"};
  const char* icons[3] = {LV_SYMBOL_HOME, LV_SYMBOL_LIST, LV_SYMBOL_SETTINGS};

  for (int i = 0; i < 3; i++) {
    lv_obj_t* b = lv_btn_create(bar);
    lv_obj_set_pos(b, i * 160, 0);
    lv_obj_set_size(b, 160, 64);
    lv_obj_set_style_radius(b, 0, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_border_width(b, 0, 0);
    lv_obj_set_style_pad_all(b, 0, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(i == active ? C_ACCENT_D : C_CARD2), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);

    lv_obj_t* l = lv_label_create(b);
    lv_label_set_text_fmt(l, "%s\n%s", icons[i], names[i]);
    lv_obj_set_style_text_font(l, FONT_SM, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(i == active ? C_WHITE : C_MUTED), 0);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(l);

    if (i == 0)      lv_obj_add_event_cb(b, [](lv_event_t*) { show_screen(scrHome); },     LV_EVENT_CLICKED, NULL);
    else if (i == 1) lv_obj_add_event_cb(b, [](lv_event_t*) { show_screen(scrHistory); },  LV_EVENT_CLICKED, NULL);
    else             lv_obj_add_event_cb(b, [](lv_event_t*) { show_screen(scrSettings); }, LV_EVENT_CLICKED, NULL);
  }
}

static void add_header(lv_obj_t* parent, const char* title, lv_event_cb_t back_cb) {
  lv_obj_t* h = mk_obj(parent, 0, 28, SCREEN_W, 48, C_BG, 0);
  if (back_cb) {
    mk_button(h, LV_SYMBOL_LEFT, 0, 0, 64, 48, C_CARD, C_TEXT, back_cb, NULL,
              FONT_LG);
  }
  lv_obj_t* t = mk_label(h, title, FONT_LG, C_TEXT, 72, 12, 340, 24);
  (void)t;
}

/* ==========================================================================
   8. SCREEN: BOOT / SELF-TEST
   ========================================================================== */

static void cb_boot_continue(lv_event_t*) { show_screen(scrHome); }

static void build_boot(void) {
  scrBoot = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scrBoot, lv_color_hex(C_BG), 0);
  lv_obj_set_style_bg_opa(scrBoot, LV_OPA_COVER, 0);
  lv_obj_clear_flag(scrBoot, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t* title = mk_label(scrBoot, "RENALYTIX", FONT_XL, C_TEXT,
                             0, 26, SCREEN_W, 34);
  lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);

  lv_obj_t* sub = mk_label(scrBoot, "Home urine ACR screening", FONT_SM,
                           C_MUTED, 0, 62, SCREEN_W, 18);
  lv_obj_set_style_text_align(sub, LV_TEXT_ALIGN_CENTER, 0);

  struct { const char* name; bool ok; } rows[] = {
    {"ESP32-S3 link",   true},
    {"Optical sensors", true},
    {"RTC",             true},
    {"microSD",         gStatus.sdOk},
    {"Calibration",     gStatus.calOk},
    {"Battery",         true},
  };
  const int n = (int)(sizeof(rows) / sizeof(rows[0]));
  for (int i = 0; i < n; i++) {
    char line[48];
    snprintf(line, sizeof(line), "%s%s ................ %s",
             rows[i].ok ? "" : "! ", rows[i].name, rows[i].ok ? "OK" : "FAIL");
    mk_label(scrBoot, line, FONT_SM,
             rows[i].ok ? C_TEXT : C_A3, 90, 96 + i * 22, 320, 20);
  }

  mk_button(scrBoot, "Continue", 140, 244, 200, 64, C_ACCENT, C_WHITE,
            cb_boot_continue, NULL, FONT_LG);
}

/* ==========================================================================
   9. SCREEN: HOME
   ========================================================================== */

static void cb_start_test(lv_event_t*) {
  test_goto_step(1);
  show_screen(scrTest);
}
static void cb_home_trend(lv_event_t*) { show_screen(scrTrend); }

static void build_home(void) {
  scrHome = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scrHome, lv_color_hex(C_BG), 0);
  lv_obj_set_style_bg_opa(scrHome, LV_OPA_COVER, 0);
  lv_obj_clear_flag(scrHome, LV_OBJ_FLAG_SCROLLABLE);

  add_statusbar(scrHome);
  gHomeBody = mk_obj(scrHome, 0, 28, SCREEN_W, 228, C_BG, 0);
  add_tabbar(scrHome, 0);
  refresh_home();
}

static void refresh_home(void) {
  lv_obj_clean(gHomeBody);

  /* --- left card: last result ------------------------------------------- */
  lv_obj_t* left = mk_obj(gHomeBody, 12, 8, 228, 140, C_CARD, 14);
  mk_label(left, "LAST RESULT", FONT_SM, C_MUTED, 12, 8, 200, 18);

  if (gRecordCount == 0) {
    mk_wrap(left, "No tests yet.\nTap Start test to begin.",
            FONT_MD, C_MUTED, 12, 40, 200, 80);
  } else {
    const TestResult& r = gRecords[0];
    mk_badge(left, r.cls, 12, 30, 96);

    char u[32];
    if (r.cls == ACR_A1)      snprintf(u, sizeof(u), "< 30 mg/g");
    else if (r.cls == ACR_A3) snprintf(u, sizeof(u), "> 300 mg/g");
    else if (r.uacrHi > 0)    snprintf(u, sizeof(u), "%.0f-%.0f mg/g", r.uacrLo, r.uacrHi);
    else                      snprintf(u, sizeof(u), "-");

    mk_label(left, u, FONT_LG, C_TEXT, 118, 34, 104, 24);
    mk_wrap(left, class_style(r.cls).sub, FONT_SM, C_MUTED, 118, 60, 104, 34);

    char d[24];
    fmt_datetime(r.epoch, d, sizeof(d));
    mk_label(left, d, FONT_SM, C_MUTED, 118, 100, 104, 18);
  }

  /* --- right card: next step -------------------------------------------- */
  lv_obj_t* right = mk_obj(gHomeBody, 248, 8, 220, 140, C_CARD, 14);
  mk_label(right, "NEXT STEP", FONT_SM, C_MUTED, 12, 8, 200, 18);
  mk_wrap(right, "Use a first-morning, midstream sample.",
          FONT_SM, C_TEXT, 12, 28, 196, 34);
  mk_button(right, "Start test", 10, 68, 200, 64, C_ACCENT, C_WHITE,
            cb_start_test, NULL, FONT_LG);

  /* --- bottom stats ------------------------------------------------------ */
  lv_obj_t* stats = mk_obj(gHomeBody, 12, 156, 456, 64, C_CARD, 14);
  const char* keys[4] = {"Albumin", "Creatinine", "Tests", "Trend"};
  char vals[4][16];

  if (gRecordCount > 0) {
    const TestResult& r = gRecords[0];
    snprintf(vals[0], sizeof(vals[0]), "%s", r.albCat);
    snprintf(vals[1], sizeof(vals[1]), "%s", r.crCat);
  } else {
    snprintf(vals[0], sizeof(vals[0]), "-");
    snprintf(vals[1], sizeof(vals[1]), "-");
  }
  snprintf(vals[2], sizeof(vals[2]), "%u", (unsigned)gRecordCount);
  snprintf(vals[3], sizeof(vals[3]), "%s", gRecordCount >= 2 ? "See chart" : "-");

  for (int i = 0; i < 4; i++) {
    mk_label(stats, keys[i], FONT_SM, C_MUTED, 12 + i * 114, 8, 106, 18);
    mk_label(stats, vals[i], FONT_MD, C_TEXT, 12 + i * 114, 30, 106, 22);
  }

  /* Tap the last-result card to open it */
  if (gRecordCount > 0) {
    lv_obj_add_flag(left, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(left, [](lv_event_t*) {
      refresh_result();
      show_screen(scrResult);
    }, LV_EVENT_CLICKED, NULL);
  }
  lv_obj_add_flag(stats, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(stats, cb_home_trend, LV_EVENT_CLICKED, NULL);
}

/* ==========================================================================
   10. SCREEN: TEST WIZARD
   ========================================================================== */

static void cb_test_back(lv_event_t*) {
  if (gTestStep > 1 && gTestStep < 4) { test_goto_step(gTestStep - 1); return; }
  gTestStep = 0;
  show_screen(scrHome);
}

static void cb_test_next(lv_event_t*) {
  if (gTestStep >= 4) { show_screen(scrHome); return; }
  test_goto_step(gTestStep + 1);
}

static void build_test(void) {
  scrTest = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scrTest, lv_color_hex(C_BG), 0);
  lv_obj_set_style_bg_opa(scrTest, LV_OPA_COVER, 0);
  lv_obj_clear_flag(scrTest, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t* h = mk_obj(scrTest, 0, 0, SCREEN_W, 56, C_CARD2, 0);
  mk_button(h, LV_SYMBOL_LEFT, 0, 0, 64, 56, C_CARD2, C_TEXT, cb_test_back, NULL,
            FONT_LG);
  gTestStepLbl = mk_label(h, "Step 1 of 4", FONT_MD, C_TEXT, 72, 18, 160, 20);
  gTestDots    = mk_label(h, "", FONT_MD, C_MUTED, 300, 18, 170, 20);
  lv_obj_set_style_text_align(gTestDots, LV_TEXT_ALIGN_RIGHT, 0);

  gTestBody = mk_obj(scrTest, 0, 56, SCREEN_W, 264, C_BG, 0);

  gTestNextBtn = mk_button(scrTest, "Next", 268, 240, 200, 64, C_ACCENT, C_WHITE,
                           cb_test_next, NULL, FONT_LG);
  gTestNextLbl = lv_obj_get_child(gTestNextBtn, 0);
}

static void test_goto_step(uint8_t step) {
  gTestStep = step;
  gTestStart = millis();
  lv_obj_clean(gTestBody);

  char dots[16] = "";
  for (int i = 1; i <= 4; i++) strcat(dots, i <= step ? "* " : "- ");
  lv_label_set_text(gTestDots, dots);

  char stepTxt[24];
  snprintf(stepTxt, sizeof(stepTxt), "Step %u of 4", (unsigned)step);
  lv_label_set_text(gTestStepLbl, stepTxt);

  gTestArc = NULL;
  gTestArcLbl = NULL;
  gTestPhase = NULL;

  switch (step) {
    case 1: {
      mk_wrap(gTestBody, "Confirm the sample", FONT_LG, C_TEXT,
              24, 12, 432, 28);
      mk_wrap(gTestBody,
              "Use a first-morning, midstream urine sample. "
              "Do not use a sample older than 2 hours.",
              FONT_MD, C_MUTED, 24, 52, 432, 60);
      mk_label(gTestBody, "Profile", FONT_SM, C_MUTED, 24, 130, 120, 18);
      mk_label(gTestBody, gProfiles[gActiveProfile].name, FONT_LG,
               C_TEXT, 24, 152, 300, 24);
      lv_label_set_text(gTestNextLbl, "Next");
      break;
    }
    case 2: {
      mk_wrap(gTestBody, "Insert the strip", FONT_LG, C_TEXT,
              24, 12, 432, 28);
      mk_wrap(gTestBody,
              "Place the strip in the tray with the pads facing the sensors, "
              "then close the lid fully.",
              FONT_MD, C_MUTED, 24, 52, 432, 60);
      mk_label(gTestBody, "Strip lot", FONT_SM, C_MUTED, 24, 130, 120, 18);
      mk_label(gTestBody, "A1234", FONT_MD, C_TEXT, 24, 152, 120, 20);
      mk_label(gTestBody, "Expires", FONT_SM, C_MUTED, 200, 130, 120, 18);
      mk_label(gTestBody, "2027-03", FONT_MD, C_TEXT, 200, 152, 120, 20);
      lv_label_set_text(gTestNextLbl, "Start read");
      break;
    }
    case 3: {
      gTestArc = lv_arc_create(gTestBody);
      lv_obj_set_size(gTestArc, 130, 130);
      lv_obj_set_pos(gTestArc, 24, 24);
      lv_arc_set_rotation(gTestArc, 270);
      lv_arc_set_bg_angles(gTestArc, 0, 360);
      lv_arc_set_range(gTestArc, 0, 100);
      lv_arc_set_value(gTestArc, 0);
      lv_obj_remove_style(gTestArc, NULL, LV_PART_KNOB);
      lv_obj_clear_flag(gTestArc, LV_OBJ_FLAG_CLICKABLE);
      lv_obj_set_style_arc_width(gTestArc, 14, LV_PART_MAIN);
      lv_obj_set_style_arc_width(gTestArc, 14, LV_PART_INDICATOR);
      lv_obj_set_style_arc_color(gTestArc, lv_color_hex(C_LINE), LV_PART_MAIN);
      lv_obj_set_style_arc_color(gTestArc, lv_color_hex(C_ACCENT), LV_PART_INDICATOR);

      gTestArcLbl = mk_label(gTestBody, "0%", FONT_LG, C_TEXT,
                             24, 78, 130, 24);
      lv_obj_set_style_text_align(gTestArcLbl, LV_TEXT_ALIGN_CENTER, 0);

      gTestPhase = mk_wrap(gTestBody, "Warming LEDs...", FONT_LG,
                           C_TEXT, 176, 40, 280, 30);
      mk_wrap(gTestBody, "Keep the lid closed and do not move the device.",
              FONT_SM, C_MUTED, 176, 78, 280, 40);

      lv_label_set_text(gTestNextLbl, "Cancel");
      break;
    }
    default: {
      mk_wrap(gTestBody, "Result ready", FONT_LG, C_TEXT, 24, 12, 432, 28);
      mk_wrap(gTestBody, "The reading has been saved. Review it before closing.",
              FONT_MD, C_MUTED, 24, 52, 432, 40);
      mk_badge(gTestBody, gPending.cls, 24, 84, 96);
      char u[32];
      if (gPending.cls == ACR_A1)      snprintf(u, sizeof(u), "< 30 mg/g");
      else if (gPending.cls == ACR_A3) snprintf(u, sizeof(u), "> 300 mg/g");
      else if (gPending.uacrHi > 0)    snprintf(u, sizeof(u), "%.0f-%.0f mg/g",
                                                gPending.uacrLo, gPending.uacrHi);
      else                             snprintf(u, sizeof(u), "-");
      mk_label(gTestBody, u, FONT_XL, C_TEXT, 136, 88, 300, 34);
      mk_wrap(gTestBody, class_style(gPending.cls).sub, FONT_MD,
              C_MUTED, 136, 128, 300, 40);
      lv_label_set_text(gTestNextLbl, "View result");
      break;
    }
  }
}

static void test_finish(void) {
  /* In the integrated firmware this is where the optical capture result
     arrives. Here we consume whatever was queued by the serial command. */
  if (gPending.cls == ACR_A1 || gPending.cls == ACR_A2 || gPending.cls == ACR_A3) {
    /* keep the injected class */
  } else {
    fill_result(&gPending, ACR_A2, gEpoch);
  }
  gPending.epoch = gEpoch;
  gPending.valid = true;
  snprintf(gPending.calVer, sizeof(gPending.calVer), "%s", gStatus.calVer);

  /* Prepend to history */
  if (gRecordCount < UI_MAX_RECORDS) gRecordCount++;
  for (int i = gRecordCount - 1; i > 0; i--) gRecords[i] = gRecords[i - 1];
  gRecords[0] = gPending;

  refresh_home();
  refresh_history();
  refresh_trend();
  test_goto_step(4);
}

/* ==========================================================================
   11. SCREEN: RESULT
   ========================================================================== */

static void cb_result_back(lv_event_t*) { show_screen(scrHome); }
static void cb_result_trend(lv_event_t*) { show_screen(scrTrend); }

static void build_result(void) {
  scrResult = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scrResult, lv_color_hex(C_BG), 0);
  lv_obj_set_style_bg_opa(scrResult, LV_OPA_COVER, 0);
  lv_obj_clear_flag(scrResult, LV_OBJ_FLAG_SCROLLABLE);

  add_header(scrResult, "Result", cb_result_back);
  gResultBody = mk_obj(scrResult, 0, 76, SCREEN_W, 244, C_BG, 0);
}

static void refresh_result(void) {
  lv_obj_clean(gResultBody);
  if (gRecordCount == 0) return;

  const TestResult& r = gRecords[0];
  ClassStyle s = class_style(r.cls);

  mk_badge(gResultBody, r.cls, 16, 8, 88);

  char u[32];
  if (r.cls == ACR_A1)      snprintf(u, sizeof(u), "< 30 mg/g");
  else if (r.cls == ACR_A3) snprintf(u, sizeof(u), "> 300 mg/g");
  else if (r.uacrHi > 0)    snprintf(u, sizeof(u), "%.0f-%.0f mg/g", r.uacrLo, r.uacrHi);
  else                      snprintf(u, sizeof(u), "-");

  mk_label(gResultBody, "uACR", FONT_SM, C_MUTED, 116, 4, 200, 18);
  mk_label(gResultBody, u, FONT_XL, C_TEXT, 116, 20, 340, 34);
  mk_wrap(gResultBody, s.sub, FONT_MD, C_MUTED, 116, 56, 340, 24);

  char meta[48];
  snprintf(meta, sizeof(meta), "Cal %s", r.calVer[0] ? r.calVer : "?");
  mk_label(gResultBody, meta, FONT_SM, C_MUTED, 116, 80, 200, 18);

  /* Albumin / creatinine boxes */
  lv_obj_t* a = mk_obj(gResultBody, 16, 96, 216, 48, C_CARD, 10);
  mk_label(a, "Albumin", FONT_SM, C_MUTED, 10, 6, 100, 18);
  char ab[32];
  snprintf(ab, sizeof(ab), "%s", r.albCat);
  mk_label(a, ab, FONT_MD, C_TEXT, 10, 24, 190, 20);

  lv_obj_t* c = mk_obj(gResultBody, 248, 96, 216, 48, C_CARD, 10);
  mk_label(c, "Creatinine", FONT_SM, C_MUTED, 10, 6, 100, 18);
  char cb[32];
  snprintf(cb, sizeof(cb), "%s", r.crCat);
  mk_label(c, cb, FONT_MD, C_TEXT, 10, 24, 190, 20);

  /* Mandatory safety line (KDIGO / FDA home-use) */
  mk_wrap(gResultBody,
          "Screening only - not a diagnosis. Confirm any raised result with a lab test.",
          FONT_SM, C_MUTED, 16, 148, 448, 34);

  mk_button(gResultBody, "View trend", 16, 180, 216, 64, C_CARD, C_TEXT,
            cb_result_trend, NULL, FONT_MD);
  mk_button(gResultBody, "Done", 248, 180, 216, 64, C_ACCENT, C_WHITE,
            cb_result_back, NULL, FONT_MD);
}

/* ==========================================================================
   12. SCREEN: HISTORY
   ========================================================================== */

static void cb_hist_range(lv_event_t*) {
  gRangeDays = (gRangeDays == 7) ? 30 : (gRangeDays == 30 ? 90 : 7);
  refresh_history();
}

static void build_history(void) {
  scrHistory = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scrHistory, lv_color_hex(C_BG), 0);
  lv_obj_set_style_bg_opa(scrHistory, LV_OPA_COVER, 0);
  lv_obj_clear_flag(scrHistory, LV_OBJ_FLAG_SCROLLABLE);

  add_statusbar(scrHistory);

  lv_obj_t* h = mk_obj(scrHistory, 0, 28, SCREEN_W, 48, C_BG, 0);
  mk_label(h, "History", FONT_LG, C_TEXT, 16, 12, 200, 24);
  mk_button(h, "30 days", 340, 4, 128, 40, C_CARD, C_TEXT, cb_hist_range, NULL,
            FONT_SM);

  gHistoryList = lv_obj_create(scrHistory);
  lv_obj_set_pos(gHistoryList, 0, 76);
  lv_obj_set_size(gHistoryList, SCREEN_W, 180);
  lv_obj_set_style_bg_opa(gHistoryList, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(gHistoryList, 0, 0);
  lv_obj_set_style_pad_all(gHistoryList, 0, 0);
  lv_obj_set_scrollbar_mode(gHistoryList, LV_SCROLLBAR_MODE_AUTO);

  add_tabbar(scrHistory, 1);
  refresh_history();
}

static void refresh_history(void) {
  lv_obj_clean(gHistoryList);

  uint32_t cutoff = (gEpoch > (uint32_t)gRangeDays * 86400u)
                        ? gEpoch - (uint32_t)gRangeDays * 86400u : 0;

  int shown = 0;
  for (int i = 0; i < gRecordCount; i++) {
    const TestResult& r = gRecords[i];
    if (r.epoch < cutoff) continue;

    int y = shown * 64;
    lv_obj_t* row = mk_obj(gHistoryList, 8, y, 464, 60, C_CARD, 12);

    char d[24];
    fmt_datetime(r.epoch, d, sizeof(d));
    mk_label(row, d, FONT_SM, C_MUTED, 12, 8, 180, 18);

    char u[32];
    if (r.cls == ACR_A1)      snprintf(u, sizeof(u), "< 30 mg/g");
    else if (r.cls == ACR_A3) snprintf(u, sizeof(u), "> 300 mg/g");
    else if (r.uacrHi > 0)    snprintf(u, sizeof(u), "%.0f-%.0f mg/g", r.uacrLo, r.uacrHi);
    else                      snprintf(u, sizeof(u), "-");
    mk_label(row, u, FONT_MD, C_TEXT, 12, 30, 200, 22);

    /* class chip: letter + glyph, never colour alone */
    ClassStyle s = class_style(r.cls);
    lv_obj_t* chip = mk_obj(row, 300, 8, 96, 44, s.bg, 10);
    lv_obj_t* cl = mk_label(chip, s.letter, FONT_MD, C_WHITE, 0, 4, 96, 20);
    lv_obj_set_style_text_align(cl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_t* cg = mk_label(chip, s.glyph, FONT_SM, C_WHITE, 0, 24, 96, 18);
    lv_obj_set_style_text_align(cg, LV_TEXT_ALIGN_CENTER, 0);

    mk_label(row, LV_SYMBOL_RIGHT, FONT_MD, C_MUTED, 420, 20, 24, 20);

    lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(row, [](lv_event_t* e) {
      int idx = (int)(intptr_t)lv_event_get_user_data(e);
      TestResult tmp = gRecords[0];
      gRecords[0] = gRecords[idx];
      refresh_result();
      show_screen(scrResult);
      gRecords[0] = tmp;
    }, LV_EVENT_CLICKED, (void*)(intptr_t)i);

    shown++;
  }

  if (shown == 0) {
    mk_wrap(gHistoryList, "No results in this period.",
            FONT_MD, C_MUTED, 24, 40, 432, 40);
  }
}

/* ==========================================================================
   13. SCREEN: TREND
   ========================================================================== */

#define PLOT_X 44
#define PLOT_Y 84
#define PLOT_W 420
#define PLOT_H 150

static float trend_y(float mg_g) {
  float v = mg_g;
  if (v < 10.0f)   v = 10.0f;
  if (v > 1000.0f) v = 1000.0f;
  const float l = log10f(v);                 /* 1 .. 3 */
  return PLOT_H * (3.0f - l) / 2.0f;
}

static void cb_trend_back(lv_event_t*) { show_screen(scrHome); }
static void cb_trend_range(lv_event_t*) {
  gRangeDays = (gRangeDays == 7) ? 30 : (gRangeDays == 30 ? 90 : 7);
  refresh_trend();
}

static void build_trend(void) {
  scrTrend = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scrTrend, lv_color_hex(C_BG), 0);
  lv_obj_set_style_bg_opa(scrTrend, LV_OPA_COVER, 0);
  lv_obj_clear_flag(scrTrend, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t* h = mk_obj(scrTrend, 0, 0, SCREEN_W, 76, C_BG, 0);
  mk_button(h, LV_SYMBOL_LEFT, 0, 4, 64, 48, C_CARD, C_TEXT, cb_trend_back, NULL,
            FONT_LG);
  mk_label(h, "Trend", FONT_LG, C_TEXT, 72, 16, 160, 24);
  mk_button(h, "30 days", 340, 12, 128, 40, C_CARD, C_TEXT, cb_trend_range, NULL,
            FONT_SM);

  /* axis labels live in their own container so refresh_trend can clear them */
  gTrendAxis   = mk_obj(scrTrend, 0, PLOT_Y - 10, SCREEN_W, PLOT_H + 20, C_BG, 0);
  gTrendPlot   = mk_obj(scrTrend, PLOT_X, PLOT_Y, PLOT_W, PLOT_H, C_CARD2, 8);
  gTrendLegend = mk_obj(scrTrend, 0, 238, SCREEN_W, 20, C_BG, 0);

  refresh_trend();
}

static void refresh_trend(void) {
  lv_obj_clean(gTrendPlot);
  lv_obj_clean(gTrendAxis);
  lv_obj_clean(gTrendLegend);

  /* --- bands (drawn first, so bars sit on top) -------------------------- */
  const int y300 = (int)trend_y(300.0f);
  const int y30  = (int)trend_y(30.0f);

  mk_obj(gTrendPlot, 0, 0, PLOT_W, y300, C_BAND_A3, 0);
  mk_obj(gTrendPlot, 0, y300, PLOT_W, y30 - y300, C_BAND_A2, 0);
  mk_obj(gTrendPlot, 0, y30, PLOT_W, PLOT_H - y30, C_BAND_A1, 0);

  /* gridlines */
  lv_obj_t* g1 = mk_obj(gTrendPlot, 0, y300, PLOT_W, 1, C_LINE, 0);
  lv_obj_t* g2 = mk_obj(gTrendPlot, 0, y30, PLOT_W, 1, C_LINE, 0);
  (void)g1; (void)g2;

  /* band labels */
  mk_label(gTrendPlot, "A3 >300", FONT_SM, C_MUTED, PLOT_W - 74, 4, 70, 16);
  mk_label(gTrendPlot, "A2 30-300", FONT_SM, C_MUTED, PLOT_W - 90, y300 + 4, 86, 16);
  mk_label(gTrendPlot, "A1 <30", FONT_SM, C_MUTED, PLOT_W - 64, y30 + 4, 60, 16);

  /* --- axis labels ------------------------------------------------------ */
  struct { float v; const char* t; } ticks[] = {
    {1000, "1000"}, {300, "300"}, {30, "30"}, {10, "10"}
  };
  for (int i = 0; i < 4; i++) {
    char buf[8];
    snprintf(buf, sizeof(buf), "%s", ticks[i].t);
    /* y is relative to gTrendAxis, which starts at PLOT_Y - 10 */
    mk_label(gTrendAxis, buf, FONT_SM, C_MUTED, 2,
             10 + (int)trend_y(ticks[i].v) - 8, 40, 16);
  }

  /* --- interval bars ---------------------------------------------------- */
  uint32_t cutoff = (gEpoch > (uint32_t)gRangeDays * 86400u)
                        ? gEpoch - (uint32_t)gRangeDays * 86400u : 0;

  int idx[UI_MAX_RECORDS];
  int n = 0;
  for (int i = gRecordCount - 1; i >= 0; i--) {      /* oldest -> newest */
    if (gRecords[i].epoch < cutoff) continue;
    idx[n++] = i;
    if (n >= UI_MAX_RECORDS) break;
  }

  if (n == 0) {
    mk_wrap(gTrendPlot, "No results in this period.",
            FONT_SM, C_MUTED, 120, 60, 200, 30);
  } else {
    const int step = (n > 1) ? (PLOT_W - 16) / (n - 1) : 0;
    for (int k = 0; k < n; k++) {
      const TestResult& r = gRecords[idx[k]];
      if (r.cls == ACR_DILUTED || r.cls == ACR_FAULT || r.cls == ACR_NOCAL) continue;

      float lo = r.uacrLo, hi = r.uacrHi;
      if (r.cls == ACR_A1) { lo = 10.0f; hi = 30.0f; }
      if (r.cls == ACR_A3) { lo = 300.0f; hi = 1000.0f; }
      if (hi <= lo) hi = lo + 1.0f;

      int yTop = (int)trend_y(hi);
      int yBot = (int)trend_y(lo);
      int hgt  = yBot - yTop;
      if (hgt < 4) hgt = 4;

      int x = 8 + k * step;
      if (x > PLOT_W - 10) x = PLOT_W - 10;

      mk_obj(gTrendPlot, x, yTop, 8, hgt, class_color(r.cls), 3);
    }
  }

  /* --- legend ----------------------------------------------------------- */
  const char* items[4] = {"A1", "A2", "A3", "Uncertain"};
  const char* glyphs[4] = {LV_SYMBOL_OK, LV_SYMBOL_UP, LV_SYMBOL_WARNING, LV_SYMBOL_MINUS};
  for (int i = 0; i < 4; i++) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%s %s", glyphs[i], items[i]);
    mk_label(gTrendLegend, buf, FONT_SM, C_MUTED, 16 + i * 116, 2, 112, 18);
  }
}

/* ==========================================================================
   14. SCREEN: SETTINGS
   ========================================================================== */

static void cb_settings_back(lv_event_t*) { show_screen(scrHome); }
static void cb_about(lv_event_t*) { show_screen(scrAbout); }

static lv_obj_t* settings_row(lv_obj_t* parent, int y, const char* title,
                              const char* value, lv_event_cb_t cb) {
  lv_obj_t* row = mk_obj(parent, 8, y, 464, 56, C_CARD, 12);
  mk_label(row, title, FONT_MD, C_TEXT, 14, 18, 240, 22);
  lv_obj_t* val = mk_label(row, value, FONT_SM, C_MUTED, 250, 20, 180, 18);
  lv_obj_set_style_text_align(val, LV_TEXT_ALIGN_RIGHT, 0);
  if (cb) {
    lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(row, cb, LV_EVENT_CLICKED, NULL);
  }
  return val;
}

static void build_settings(void) {
  scrSettings = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scrSettings, lv_color_hex(C_BG), 0);
  lv_obj_set_style_bg_opa(scrSettings, LV_OPA_COVER, 0);
  lv_obj_clear_flag(scrSettings, LV_OBJ_FLAG_SCROLLABLE);

  add_statusbar(scrSettings);

  lv_obj_t* h = mk_obj(scrSettings, 0, 28, SCREEN_W, 48, C_BG, 0);
  mk_label(h, "Settings", FONT_LG, C_TEXT, 16, 12, 200, 24);

  lv_obj_t* list = lv_obj_create(scrSettings);
  lv_obj_set_pos(list, 0, 76);
  lv_obj_set_size(list, SCREEN_W, 180);
  lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(list, 0, 0);
  lv_obj_set_style_pad_all(list, 0, 0);
  lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_AUTO);

  char cal[32];
  snprintf(cal, sizeof(cal), "v%s", gStatus.calVer);
  settings_row(list, 0,   "Calibration",      cal, NULL);
  gTouchCalLbl = settings_row(list, 64, "Touch calibration",
                              gTouchCalStored ? "Calibrated" : "Default",
                              cb_cal_start);
  settings_row(list, 128, "Profiles",         "3 users", NULL);
  settings_row(list, 192, "Date & time",      "software clock", NULL);
  settings_row(list, 256, "Screen brightness","100%", NULL);
  settings_row(list, 320, "Wi-Fi dashboard",  "Off", NULL);
  settings_row(list, 384, "Units",            "mg/g", NULL);
  settings_row(list, 448, "Language",         "English", NULL);
  settings_row(list, 512, "About & safety",   "v1.0.0", cb_about);

  add_tabbar(scrSettings, 2);
}

/* ==========================================================================
   15. SCREEN: ABOUT
   ========================================================================== */

static void cb_about_back(lv_event_t*) { show_screen(scrSettings); }

static void build_about(void) {
  scrAbout = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scrAbout, lv_color_hex(C_BG), 0);
  lv_obj_set_style_bg_opa(scrAbout, LV_OPA_COVER, 0);
  lv_obj_clear_flag(scrAbout, LV_OBJ_FLAG_SCROLLABLE);

  add_header(scrAbout, "About & safety", cb_about_back);

  mk_label(scrAbout, "Renalytix v1.0.0", FONT_LG, C_TEXT, 16, 88, 448, 24);
  mk_label(scrAbout, "UI shell - phase 10", FONT_SM, C_MUTED, 16, 116, 448, 18);

  mk_wrap(scrAbout,
          "This device is a semi-quantitative screening and trend tool. "
          "It is not a diagnostic laboratory instrument. uACR intervals and "
          "A1/A2/A3 classes are advisory.",
          FONT_SM, C_TEXT, 16, 144, 448, 60);

  mk_wrap(scrAbout,
          "Confirm any raised result with a laboratory ACR test, and repeat "
          "the measurement on a first-morning sample.",
          FONT_SM, C_MUTED, 16, 210, 448, 50);

  mk_label(scrAbout, "ESP32-3248S035C  ST7796 + GT911  LVGL 8",
           FONT_SM, C_MUTED, 16, 276, 448, 18);
}

/* ==========================================================================
   15b. TOUCH CALIBRATION (persisted in NVS)
   --------------------------------------------------------------------------
   The GT911 range is NOT baked into the firmware. LovyanGFX's own 4-point
   routine measures it, the 8 raw corner points go into NVS, and the touch
   affine is rebuilt from them on every boot. Re-flashing therefore does not
   lose the calibration, and no recompile is needed after calibrating.

   NVS namespace "renalytix", key "touchcal" = 8 x uint16, in the order
   setCalibrate() expects (panel space, before rotation):

     [0,1] raw at (0,   0  )   [2,3] raw at (0,   h-1)
     [4,5] raw at (w-1, 0  )   [6,7] raw at (w-1, h-1)

   Trigger from Settings > Touch calibration, or the `cal` serial command.
   ========================================================================== */

#define NVS_NS      "renalytix"
#define NVS_KEY_CAL "touchcal"

static void touch_cal_load(void) {
  gTouchCalStored = false;
  Preferences prefs;
  if (!prefs.begin(NVS_NS, true)) return;
  if (prefs.getBytesLength(NVS_KEY_CAL) == sizeof(gTouchParams)) {
    gTouchCalStored = (prefs.getBytes(NVS_KEY_CAL, gTouchParams,
                                      sizeof(gTouchParams)) == sizeof(gTouchParams));
  }
  prefs.end();
}

static void touch_cal_store(void) {
  Preferences prefs;
  if (!prefs.begin(NVS_NS, false)) {
    Serial.println(F("NVS: could not open namespace for writing"));
    gTouchCalStored = false;
    return;
  }
  const size_t written = prefs.putBytes(NVS_KEY_CAL, gTouchParams,
                                        sizeof(gTouchParams));
  prefs.end();
  gTouchCalStored = (written == sizeof(gTouchParams));
}

static void touch_cal_erase(void) {
  Preferences prefs;
  if (prefs.begin(NVS_NS, false)) {
    prefs.remove(NVS_KEY_CAL);
    prefs.end();
  }
  gTouchCalStored = false;
}

static void touch_cal_apply(void) {
  if (gTouchCalStored) tft.setTouchCalibrate(gTouchParams);
}

static void touch_cal_print(void) {
  if (!gTouchCalStored) {
    Serial.println(F("Touch cal: none stored - using the built-in default range"));
    return;
  }
  Serial.printf("Touch cal: TL %u,%u  BL %u,%u  TR %u,%u  BR %u,%u\n",
                gTouchParams[0], gTouchParams[1], gTouchParams[2], gTouchParams[3],
                gTouchParams[4], gTouchParams[5], gTouchParams[6], gTouchParams[7]);
}

/* Blocking: LovyanGFX draws four crosshairs and averages 16 raw samples per
   point, so this takes a few seconds and the UI is frozen meanwhile. Call it
   from loop(), never from an LVGL callback. */
static void touch_cal_run(void) {
  Serial.println(F("Touch calibration: tap each crosshair as it appears."));
  tft.calibrateTouch(gTouchParams, TFT_WHITE, TFT_BLACK, 16);

  touch_cal_store();
  touch_cal_apply();
  touch_cal_print();
  Serial.println(gTouchCalStored ? F("Touch calibration saved to NVS.")
                                 : F("Touch calibration could NOT be saved."));

  if (gTouchCalLbl) {
    lv_label_set_text(gTouchCalLbl, gTouchCalStored ? "Calibrated" : "Default");
  }
  /* calibrateTouch() drew over the LVGL frame - force a full repaint. */
  lv_obj_invalidate(lv_scr_act());
  lv_refr_now(NULL);
}

static void cb_cal_start(lv_event_t*) {
  gCalRequested = true;   /* loop() runs it, outside the LVGL callback */
}

/* ==========================================================================
   16. NAVIGATION
   ========================================================================== */

static void show_screen(lv_obj_t* s) {
  if (!s) return;
  lv_scr_load_anim(s, LV_SCR_LOAD_ANIM_NONE, 0, 0, false);
}

/* ==========================================================================
   17. DEMO DATA
   ========================================================================== */

static void fill_result(TestResult* r, AcrClass c, uint32_t epoch) {
  memset(r, 0, sizeof(*r));
  r->epoch = epoch;
  r->cls   = c;
  r->valid = true;
  snprintf(r->calVer, sizeof(r->calVer), "%s", gStatus.calVer);

  switch (c) {
    case ACR_A1:
      r->uacrLo = 6;   r->uacrHi = 28;
      r->albLo = 5;    r->albHi = 28;
      r->crLo = 80;    r->crHi = 200;
      snprintf(r->albCat, sizeof(r->albCat), "Negative");
      snprintf(r->crCat,  sizeof(r->crCat),  "Normal");
      break;
    case ACR_A2:
      r->uacrLo = 45;  r->uacrHi = 120;
      r->albLo = 30;   r->albHi = 300;
      r->crLo = 50;    r->crHi = 200;
      snprintf(r->albCat, sizeof(r->albCat), "1+");
      snprintf(r->crCat,  sizeof(r->crCat),  "Normal");
      break;
    case ACR_A3:
      r->uacrLo = 340; r->uacrHi = 900;
      r->albLo = 300;  r->albHi = 1000;
      r->crLo = 20;    r->crHi = 60;
      snprintf(r->albCat, sizeof(r->albCat), "3+");
      snprintf(r->crCat,  sizeof(r->crCat),  "Low");
      break;
    case ACR_INDET:
      r->uacrLo = 25;  r->uacrHi = 42;
      r->albLo = 25;   r->albHi = 42;
      r->crLo = 60;    r->crHi = 120;
      snprintf(r->albCat, sizeof(r->albCat), "Trace");
      snprintf(r->crCat,  sizeof(r->crCat),  "Normal");
      break;
    case ACR_DILUTED:
      snprintf(r->albCat, sizeof(r->albCat), "Trace");
      snprintf(r->crCat,  sizeof(r->crCat),  "Diluted");
      break;
    case ACR_FAULT:
      snprintf(r->albCat, sizeof(r->albCat), "-");
      snprintf(r->crCat,  sizeof(r->crCat),  "-");
      break;
    default:
      snprintf(r->albCat, sizeof(r->albCat), "-");
      snprintf(r->crCat,  sizeof(r->crCat),  "-");
      break;
  }
}

static void seed_demo(void) {
  gRecordCount = 0;

  /* Newest first. Trend improves from A2 to A1 over ~12 weeks. */
  const AcrClass seq[12] = {
    ACR_A1, ACR_A1, ACR_A1, ACR_A1, ACR_A1, ACR_A1,
    ACR_A2, ACR_A2, ACR_A2, ACR_A2, ACR_A2, ACR_A2
  };

  for (int i = 0; i < 12; i++) {
    TestResult r;
    fill_result(&r, seq[i], gEpoch - (uint32_t)(i * 7 * 86400));
    /* small jitter so the chart is not a flat line */
    if (r.cls == ACR_A1) { r.uacrLo = 5 + (i % 4) * 2; r.uacrHi = 22 + (i % 3) * 3; }
    if (r.cls == ACR_A2) { r.uacrLo = 38 + (i % 5) * 6; r.uacrHi = 110 + (i % 4) * 20; }
    gRecords[gRecordCount++] = r;
  }
}

/* ==========================================================================
   18. SERIAL COMMANDS
   ========================================================================== */

static void print_help(void) {
  Serial.println(F("Commands: a1 a2 a3 ind dil fault nocal | home hist trend set about"));
  Serial.println(F("          test | demo | touch | help"));
}

static void inject_and_show(AcrClass c) {
  fill_result(&gPending, c, gEpoch);
  gPending.epoch = gEpoch;

  if (gRecordCount < UI_MAX_RECORDS) gRecordCount++;
  for (int i = gRecordCount - 1; i > 0; i--) gRecords[i] = gRecords[i - 1];
  gRecords[0] = gPending;

  refresh_home();
  refresh_history();
  refresh_trend();
  refresh_result();
  show_screen(scrResult);
}

static void handle_serial(void) {
  static char line[32];
  static uint8_t len = 0;

  while (Serial.available()) {
    char ch = (char)Serial.read();
    if (ch == '\r') continue;
    if (ch == '\n') {
      line[len] = 0;
      len = 0;
      if (!line[0]) continue;

      if      (!strcmp(line, "a1"))    inject_and_show(ACR_A1);
      else if (!strcmp(line, "a2"))    inject_and_show(ACR_A2);
      else if (!strcmp(line, "a3"))    inject_and_show(ACR_A3);
      else if (!strcmp(line, "ind"))   inject_and_show(ACR_INDET);
      else if (!strcmp(line, "dil"))   inject_and_show(ACR_DILUTED);
      else if (!strcmp(line, "fault")) inject_and_show(ACR_FAULT);
      else if (!strcmp(line, "nocal")) inject_and_show(ACR_NOCAL);
      else if (!strcmp(line, "home"))  show_screen(scrHome);
      else if (!strcmp(line, "hist"))  show_screen(scrHistory);
      else if (!strcmp(line, "trend")) show_screen(scrTrend);
      else if (!strcmp(line, "set"))   show_screen(scrSettings);
      else if (!strcmp(line, "about")) show_screen(scrAbout);
      else if (!strcmp(line, "test"))  { test_goto_step(1); show_screen(scrTest); }
      else if (!strcmp(line, "demo"))  { seed_demo(); refresh_home(); refresh_history(); refresh_trend(); }
      else if (!strcmp(line, "touch")) { gTouchDebug = !gTouchDebug; Serial.printf("touch debug %s\n", gTouchDebug ? "on" : "off"); }
      else if (!strcmp(line, "cal"))      { gCalRequested = true; }
      else if (!strcmp(line, "calinfo"))  { touch_cal_print(); }
      else if (!strcmp(line, "calreset")) { touch_cal_erase(); Serial.println(F("Touch cal erased from NVS.")); }
      else if (!strcmp(line, "help"))  print_help();
      else Serial.printf("unknown: %s\n", line);
    } else if (len < sizeof(line) - 1) {
      line[len++] = ch;
    }
  }
}

/* ==========================================================================
   19. HARDWARE BUTTONS
   ========================================================================== */

struct ButtonState {
  int      pin;
  bool     last;
  uint32_t tChange;
};

static ButtonState gBtns[3] = {
  {PIN_BTN1, true, 0},
  {PIN_BTN2, true, 0},
  {PIN_BTN3, true, 0},
};

static void buttons_begin(void) {
  for (int i = 0; i < 3; i++) {
    if (gBtns[i].pin < 0) continue;
    pinMode(gBtns[i].pin, INPUT_PULLUP);
    gBtns[i].last = digitalRead(gBtns[i].pin);
  }
}

/* Returns 1..3 for a short press, 0 otherwise. */
static uint8_t buttons_poll(void) {
  uint8_t pressed = 0;
  const uint32_t now = millis();
  for (int i = 0; i < 3; i++) {
    if (gBtns[i].pin < 0) continue;
    const bool v = digitalRead(gBtns[i].pin);
    if (v != gBtns[i].last && (now - gBtns[i].tChange) > 25) {
      gBtns[i].tChange = now;
      gBtns[i].last = v;
      if (!v) pressed = (uint8_t)(i + 1);   /* falling edge = press */
    }
  }
  return pressed;
}

static void buttons_handle(uint8_t b) {
  if (b == 0) return;
  lv_obj_t* act = lv_scr_act();

  if (act == scrTest) {
    if (b == 1) cb_test_next(NULL);
    else if (b == 2) cb_test_back(NULL);
    return;
  }
  if (act == scrResult) {
    if (b == 1) show_screen(scrHome);
    else if (b == 2) show_screen(scrHome);
    else if (b == 3) show_screen(scrTrend);
    return;
  }
  if (act == scrAbout) { show_screen(scrSettings); return; }

  if (b == 1) {
    if (act == scrHome) { test_goto_step(1); show_screen(scrTest); }
    else if (act == scrHistory) show_screen(scrHome);
    else if (act == scrSettings) show_screen(scrHome);
    else if (act == scrTrend) show_screen(scrHome);
  } else if (b == 2) {
    show_screen(scrHome);
  } else if (b == 3) {
    if (act == scrHome) show_screen(scrHistory);
    else if (act == scrHistory) show_screen(scrSettings);
    else show_screen(scrHome);
  }
}

/* ==========================================================================
   20. PERIODIC UI TICK
   ========================================================================== */

static void ui_tick(void) {
  /* clock labels */
  static uint32_t lastMin = 0xFFFFFFFFu;
  const uint32_t minute = gEpoch / 60u;
  if (minute != lastMin) {
    lastMin = minute;
    char t[8];
    fmt_time(gEpoch, t, sizeof(t));
    for (uint8_t i = 0; i < gTimeLblN; i++) {
      if (gTimeLbl[i]) lv_label_set_text(gTimeLbl[i], t);
    }
  }

  /* boot auto-advance */
  if (lv_scr_act() == scrBoot && millis() > BOOT_HOLD_MS) {
    show_screen(scrHome);
  }

  /* test wizard step 3 progress */
  if (gTestStep == 3 && gTestArc) {
    const uint32_t elapsed = millis() - gTestStart;
    uint32_t pct = (elapsed * 100u) / TEST_DURATION_MS;
    if (pct > 100) pct = 100;
    lv_arc_set_value(gTestArc, (int16_t)pct);

    char buf[8];
    snprintf(buf, sizeof(buf), "%u%%", (unsigned)pct);
    lv_label_set_text(gTestArcLbl, buf);

    const char* phase = "Warming LEDs...";
    if (elapsed > TEST_DURATION_MS * 3 / 8) phase = "Reading albumin pad...";
    if (elapsed > TEST_DURATION_MS * 5 / 8) phase = "Reading creatinine pad...";
    if (elapsed > TEST_DURATION_MS * 7 / 8) phase = "Computing uACR...";
    lv_label_set_text(gTestPhase, phase);

    if (elapsed >= TEST_DURATION_MS) {
      test_finish();
    }
  }
}

/* ==========================================================================
   21. SETUP / LOOP
   ========================================================================== */

static uint8_t probe_gt911(void) {
  Wire.begin(PIN_TOUCH_SDA, PIN_TOUCH_SCL, 400000);
  Wire.beginTransmission(0x5D);
  const bool ok5d = (Wire.endTransmission() == 0);
  Wire.beginTransmission(0x14);
  const bool ok14 = (Wire.endTransmission() == 0);
  Wire.end();

  uint8_t addr = 0x5D;
  if (!ok5d && ok14) addr = 0x14;
  Serial.printf("GT911 probe: 0x5D=%d 0x14=%d -> 0x%02X\n", ok5d, ok14, addr);
  return addr;
}

void setup(void) {
  Serial.begin(115200);
  delay(200);
  Serial.println();
  Serial.println(F("=== Renalytix Screen (UI shell, phase 10) ==="));

  /* --- demo state ------------------------------------------------------- */
  gEpoch = (uint32_t)days_from_civil(2026, 12, 12) * 86400u + 7u * 3600u + 15u * 60u;

  snprintf(gProfiles[0].name, sizeof(gProfiles[0].name), "Maria");
  snprintf(gProfiles[0].initials, sizeof(gProfiles[0].initials), "M");
  snprintf(gProfiles[1].name, sizeof(gProfiles[1].name), "Jose");
  snprintf(gProfiles[1].initials, sizeof(gProfiles[1].initials), "J");
  snprintf(gProfiles[2].name, sizeof(gProfiles[2].name), "Ana");
  snprintf(gProfiles[2].initials, sizeof(gProfiles[2].initials), "A");
  gProfileCount = 3;

  gStatus.batteryPct = -1;      /* USB powered */
  gStatus.sdOk       = true;
  gStatus.calOk      = true;
  snprintf(gStatus.calVer, sizeof(gStatus.calVer), "1.3");

  seed_demo();
  fill_result(&gPending, ACR_A2, gEpoch);

  /* --- display ---------------------------------------------------------- */
  touch_cal_load();

  gGt911Addr = probe_gt911();
  tft.setTouchAddress(gGt911Addr);
  tft.init();
  tft.setRotation(1);            /* landscape 480x320 */
  tft.setBrightness(255);
  touch_cal_apply();             /* override the affine if NVS has a calibration */
  tft.fillScreen(TFT_BLACK);

  /* --- LVGL ------------------------------------------------------------- */
  gBuf1 = (lv_color_t*)heap_caps_malloc(gBufBytes, MALLOC_CAP_DMA | MALLOC_CAP_8BIT);
  gBuf2 = (lv_color_t*)heap_caps_malloc(gBufBytes, MALLOC_CAP_DMA | MALLOC_CAP_8BIT);
  if (!gBuf1 || !gBuf2) {
    Serial.println(F("FATAL: LVGL draw buffer allocation failed"));
    for (;;);
  }
  lv_init();
  lv_disp_draw_buf_init(&gDrawBuf, gBuf1, gBuf2, SCREEN_W * DRAW_BUF_LINES);

  lv_disp_drv_init(&gDispDrv);
  gDispDrv.hor_res  = SCREEN_W;
  gDispDrv.ver_res  = SCREEN_H;
  gDispDrv.flush_cb = disp_flush;
  gDispDrv.draw_buf = &gDrawBuf;
  lv_disp_drv_register(&gDispDrv);

  lv_indev_drv_init(&gIndevDrv);
  gIndevDrv.type    = LV_INDEV_TYPE_POINTER;
  gIndevDrv.read_cb = touch_read;
  lv_indev_drv_register(&gIndevDrv);

  /* --- screens ---------------------------------------------------------- */
  build_boot();
  build_home();
  build_test();
  build_result();
  build_history();
  build_trend();
  build_settings();
  build_about();

  buttons_begin();

  show_screen(scrBoot);
  gLastMillis = millis();

  touch_cal_print();
  print_help();
  Serial.println(F("Ready."));
}

void loop(void) {
  const uint32_t now = millis();
  const uint32_t delta = now - gLastMillis;
  gLastMillis = now;

  /* LV_TICK_CUSTOM=1 in lv_conf.h makes LVGL read millis() itself and
     removes lv_tick_inc() from the API, so only drive it manually when
     the custom tick source is off. */
#if !LV_TICK_CUSTOM
  lv_tick_inc(delta);
#endif

  gMsAcc += delta;
  while (gMsAcc >= 1000u) {
    gMsAcc -= 1000u;
    gEpoch++;
  }

  handle_serial();
  buttons_handle(buttons_poll());
  ui_tick();

  /* Blocking, so it runs here rather than inside an LVGL callback. */
  if (gCalRequested) {
    gCalRequested = false;
    touch_cal_run();
  }

  lv_timer_handler();

  delay(5);
}
