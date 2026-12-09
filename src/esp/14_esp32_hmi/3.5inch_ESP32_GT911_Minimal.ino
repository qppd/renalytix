/*
 * ESP32-3248S035 3.5" LCD Capacitive Touch Demo
 * Minimal LVGL + LovyanGFX example
 * Hardware: ESP32-3248S035 (ST7796 LCD + GT911 capacitive touch)
 * 
 * Pin Configuration:
 *   LCD SPI: SCK=14, MOSI=13, MISO=12, DC=2, CS=15
 *   Backlight: 27
 *   Touch I2C: SDA=33, SCL=32, INT=36
 */

#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include <lvgl.h>

static const uint32_t screenWidth  = 320;
static const uint32_t screenHeight = 480;
static lv_disp_draw_buf_t draw_buf;
static lv_color_t buf[2][screenWidth * 10];

// ==================== Display + Touch Configuration ====================
class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ST7796 _panel_instance;
  lgfx::Bus_SPI      _bus_instance;
  lgfx::Light_PWM    _light_instance;
  lgfx::Touch_GT911  _touch_instance;

public:
  LGFX(void) {
    // --- SPI Bus ---
    {
      auto cfg = _bus_instance.config();
      cfg.spi_host    = HSPI_HOST;
      cfg.spi_mode   = 0;
      cfg.freq_write = 80000000;
      cfg.freq_read  = 40000000;
      cfg.spi_3wire  = true;
      cfg.use_lock   = true;
      cfg.dma_channel = SPI_DMA_CH_AUTO;
      cfg.pin_sclk   = 14;
      cfg.pin_mosi   = 13;
      cfg.pin_miso   = 12;
      cfg.pin_dc     = 2;
      _bus_instance.config(cfg);
      _panel_instance.setBus(&_bus_instance);
    }
    // --- Panel ---
    {
      auto cfg = _panel_instance.config();
      cfg.pin_cs   = 15;
      cfg.pin_rst  = -1;
      cfg.pin_busy = -1;
      cfg.panel_width  = 320;
      cfg.panel_height = 480;
      cfg.offset_x = 0;
      cfg.offset_y = 0;
      cfg.offset_rotation = 0;
      cfg.dummy_read_pixel = 8;
      cfg.dummy_read_bits  = 1;
      cfg.readable = true;
      cfg.invert   = false;
      cfg.rgb_order = false;
      cfg.dlen_16bit = false;
      cfg.bus_shared = true;
      _panel_instance.config(cfg);
    }
    // --- Backlight ---
    {
      auto cfg = _light_instance.config();
      cfg.pin_bl     = 27;
      cfg.invert     = false;
      cfg.freq       = 1200;
      cfg.pwm_channel = 7;
      _light_instance.config(cfg);
      _panel_instance.setLight(&_light_instance);
    }
    // --- GT911 Capacitive Touch ---
    {
      auto cfg = _touch_instance.config();
      cfg.pin_int  = GPIO_NUM_36;
      cfg.pin_sda  = GPIO_NUM_33;
      cfg.pin_scl  = GPIO_NUM_32;
      cfg.i2c_addr = 0x5D;
      cfg.i2c_port = 0;
      cfg.freq     = 800000;
      cfg.x_min    = 14;
      cfg.x_max    = 310;
      cfg.y_min    = 5;
      cfg.y_max    = 448;
      cfg.offset_rotation = 0;
      cfg.bus_shared = false;
      _touch_instance.config(cfg);
      _panel_instance.setTouch(&_touch_instance);
    }
    setPanel(&_panel_instance);
  }
};

LGFX tft;

// ==================== LVGL Display Flush ====================
void my_disp_flush(lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *color_p) {
  if (tft.getStartCount() == 0) {
    tft.startWrite();
  }
  tft.pushImageDMA(area->x1, area->y1,
                   area->x2 - area->x1 + 1,
                   area->y2 - area->y1 + 1,
                   (lgfx::swap565_t *)&color_p->full);
  lv_disp_flush_ready(disp);
}

void init_display() {
  static lv_disp_drv_t disp_drv;
  lv_disp_drv_init(&disp_drv);
  disp_drv.flush_cb = my_disp_flush;
  disp_drv.draw_buf = &draw_buf;
  disp_drv.hor_res  = screenWidth;
  disp_drv.ver_res  = screenHeight;
  lv_disp_drv_register(&disp_drv);
  lv_disp_set_bg_color(NULL, lv_color_hex(0x000000));
}

// ==================== LVGL Touch Read ====================
void my_touchpad_read(lv_indev_drv_t *indev_driver, lv_indev_data_t *data) {
  uint16_t touchX, touchY;
  bool touched = tft.getTouch(&touchX, &touchY);
  if (touched) {
    if (touchX < screenWidth && touchY < screenHeight) {
      data->state    = LV_INDEV_STATE_PR;
      data->point.x  = touchX;
      data->point.y  = touchY;
      Serial.printf("Touch: %d,%d\n", touchX, touchY);
    } else {
      data->state = LV_INDEV_STATE_REL;
    }
  } else {
    data->state = LV_INDEV_STATE_REL;
  }
}

void init_touch() {
  static lv_indev_drv_t indev_drv;
  lv_indev_drv_init(&indev_drv);
  indev_drv.type    = LV_INDEV_TYPE_POINTER;
  indev_drv.read_cb = my_touchpad_read;
  lv_indev_drv_register(&indev_drv);
}

// ==================== Simple UI ====================
void create_simple_ui() {
  /* Create a title label */
  lv_obj_t *title = lv_label_create(lv_scr_act());
  lv_label_set_text(title, "ESP32 3.5\" LCD Demo");
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 20);
  lv_obj_set_style_text_font(title, &lv_font_montserrat_16, 0);
  lv_obj_set_style_text_color(title, lv_color_hex(0x00FFFF), 0);

  /* Create a button */
  lv_obj_t *btn = lv_btn_create(lv_scr_act());
  lv_obj_align(btn, LV_ALIGN_CENTER, 0, -20);
  lv_obj_set_size(btn, 160, 50);

  lv_obj_t *btn_label = lv_label_create(btn);
  lv_label_set_text(btn_label, "Tap Me!");
  lv_obj_center(btn_label);

  /* Counter label */
  static int counter = 0;
  lv_obj_t *counter_label = lv_label_create(lv_scr_act());
  lv_label_set_text_fmt(counter_label, "Taps: %d", counter);
  lv_obj_align(counter_label, LV_ALIGN_CENTER, 0, 40);

  /* Button click event */
  lv_obj_add_event_cb(btn, [](lv_event_t *e) {
    counter++;
    lv_obj_t *label = (lv_obj_t *)lv_event_get_user_data(e);
    lv_label_set_text_fmt(label, "Taps: %d", counter);
  }, LV_EVENT_CLICKED, counter_label);

  /* Touch coordinates label */
  lv_obj_t *touch_label = lv_label_create(lv_scr_act());
  lv_label_set_text(touch_label, "Touch the screen!");
  lv_obj_align(touch_label, LV_ALIGN_BOTTOM_MID, 0, -20);
  lv_obj_set_style_text_color(touch_label, lv_color_hex(0xAAAAAA), 0);
}

// ==================== Setup & Loop ====================
void setup() {
  Serial.begin(115200);
  delay(200);
  
  Serial.println("\n=== ESP32 3.5\" LCD Capacitive Touch Demo ===");
  
  // Initialize display
  tft.begin();
  tft.setRotation(0);
  tft.setBrightness(255);
  tft.setSwapBytes(true);
  Serial.println("Display initialized.");

  // Initialize LVGL
  lv_init();
  lv_disp_draw_buf_init(&draw_buf, buf[0], buf[1], screenWidth * 70);
  init_display();
//  init_touch();
  Serial.println("LVGL initialized.");

  // Create simple UI
  create_simple_ui();
  Serial.println("UI created. Ready!");
}

void loop() {
  yield();
  lv_timer_handler();
  delay(5);
}
