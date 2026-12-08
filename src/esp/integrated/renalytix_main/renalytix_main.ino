/* ==========================================================================
   Renalytix — INTEGRATED FIRMWARE (scaffold)
   --------------------------------------------------------------------------
   This sketch integrates the validated subsystems into the full Renalytix
   flow. It is a STRUCTURAL deliverable: it compiles and wires together the
   components, but it must NOT be run on hardware until every component test
   (01–13) has been physically validated in docs/VALIDATION_REPORT.md.

   Board     : "ESP32S3 Dev Module"
   Libraries : TCA9548, Adafruit TCS34725, RTClib, SD, Adafruit_ILI9341,
               XPT2046_Touchscreen, ArduinoJson, WebServer
   ========================================================================== */

#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <TCA9548.h>
#include <Adafruit_TCS34725.h>
#include <RTClib.h>
#include <SD.h>

/* -------- pin map (see docs/PIN_ASSIGNMENTS.md) -------- */
static const uint8_t I2C_SDA = 8, I2C_SCL = 9;
static const uint8_t MUX_ADDR = 0x70;
static const uint8_t CH_ALB = 0, CH_CR = 1, CH_RTC = 3;
static const uint8_t TCS_ADDR = 0x29, RTC_ADDR = 0x68;
static const uint8_t SD_CS = 10;
static const uint8_t LED_PINS[4] = {47, 48, 45, 6};
static const uint8_t VBAT_PIN = 4;
static const uint8_t BTN_PINS[3] = {1, 2, 3};

static TCA9548 mux(MUX_ADDR, &Wire);
static Adafruit_TCS34725 alb = Adafruit_TCS34725(TCS34725_INTEGRATIONTIME_2_4MS, TCS34725_GAIN_1X);
static Adafruit_TCS34725 crt = Adafruit_TCS34725(TCS34725_INTEGRATIONTIME_2_4MS, TCS34725_GAIN_1X);
static RTC_DS3231 rtc;

/* uACR math */
struct Range { double lo, hi; };
static Range uacrRange(Range alb_mgL, Range cr_mgdL) {
  Range out;
  if (cr_mgdL.hi > 0.0 && cr_mgdL.lo > 0.0) {
    out.lo = alb_mgL.lo / cr_mgdL.hi;
    out.hi = alb_mgL.hi / cr_mgdL.lo;
  } else {
    out.lo = 0; out.hi = 0;          // diluted specimen
  }
  return out;
}
static const char* acrClass(double uacrMid) {
  if (uacrMid < 30.0) return "A1";
  if (uacrMid <= 300.0) return "A2";
  return "A3";
}

void setup() {
  Serial.begin(115200);
  while (!Serial) delay(10);
  Serial.println("Renalytix INTEGRATED FIRMWARE (scaffold)");

  Wire.begin(I2C_SDA, I2C_SCL, 400000);
  if (!mux.begin()) Serial.println("MUX not found — dual-sensor path disabled.");
  else {
    mux.selectChannel(CH_ALB); if (!alb.begin(TCS_ADDR, &Wire)) Serial.println("ALB sensor not found");
    mux.selectChannel(CH_CR);  if (!crt.begin(TCS_ADDR, &Wire)) Serial.println("CRT sensor not found");
    mux.selectChannel(CH_RTC); if (!rtc.begin()) Serial.println("RTC not found");
  }

  if (!SD.begin(SD_CS)) Serial.println("SD not mounted — results not persisted.");

  Serial.println("Scaffold ready. Validate component tests 01–13 first.");
}

void loop() {
  static uint32_t last = 0;
  if (millis() - last < 5000) { delay(50); return; }
  last = millis();

  /* Capture one pair of readings (placeholder: uses current raw values). */
  Range albMgL, crMgdL;
  if (mux.isConnected()) {
    mux.selectChannel(CH_ALB); uint16_t r, g, b, c;
    alb.getRawData(&r, &g, &b, &c);
    albMgL.lo = 30; albMgL.hi = 300;      // placeholder — replace with real table
    crMgdL.lo = 10; crMgdL.hi = 50;       // placeholder
  } else {
    Serial.println("No sensor path — skipping optical read.");
    return;
  }

  Range u = uacrRange(albMgL, crMgdL);
  double mid = u.lo > 0 ? (u.lo + u.hi) / 2.0 : 0.0;

  if (rtc.begin()) {
    DateTime now = rtc.now();
    Serial.printf("%02d-%02d-%04d %02d:%02d:%02d  uACR=%.1f-%.1f mg/g  class=%s\n",
                  now.day(), now.month(), now.year(),
                  now.hour(), now.minute(), now.second(),
                  u.lo, u.hi, u.lo > 0 ? acrClass(mid) : "INDETERMINATE");
  }
}
