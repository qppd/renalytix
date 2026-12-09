/* ==========================================================================
   Renalytix TEST 08 — TFT Touchscreen
   --------------------------------------------------------------------------
   !!! HARDWARE UNVERIFIED — READ THIS FIRST !!!
   The touchscreen controller of your panel is NOT yet identified. This sketch
   targets the most common 2.4"/2.8" ESP32 module combo:
       Display : ILI9341 (SPI)
       Touch   : XPT2046 (resistive, SPI)

   If your panel differs, this sketch will compile but show nothing / read no
   touch. Determine the real controller BEFORE trusting any result:
       - Capacitive panels usually expose FT6236 / CST816 / GT911 (I2C)
       - Some panels are ST7789 / ILI9488 (different init sequence)
   Update the pin block and the driver includes accordingly.

   Board     : "ESP32S3 Dev Module"
   Libraries : Adafruit ILI9341, Adafruit GFX Library, XPT2046_Touchscreen

   Serial commands (115200):
       colors     - draw colour bars
       touch      - one-shot touch read
       nav        - draw two on-screen buttons
       status     - report driver + dimensions
   ========================================================================== */

#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <XPT2046_Touchscreen.h>

/* ----------------------- pin definitions (VERIFY THESE) --------------- */
static const uint8_t TFT_CS   = 15;
static const uint8_t TFT_DC   = 16;
static const uint8_t TFT_RST  = 17;
static const uint8_t TOUCH_CS = 22;

/* ----------------------- globals ----------------------- */
Adafruit_ILI9341 tft(TFT_CS, TFT_DC, TFT_RST);
XPT2046_Touchscreen ts(TOUCH_CS);

static const uint8_t TS_MIN_PRESSURE = 200;   // raise if phantom taps appear
static const uint8_t TS_MAX_PRESSURE = 2000;  // lower if taps are missed

void drawColorBars() {
  const uint16_t W = tft.width();
  tft.fillRect(0,   0, W, 33, ILI9341_RED);
  tft.fillRect(0,  33, W, 33, ILI9341_GREEN);
  tft.fillRect(0,  66, W, 33, ILI9341_BLUE);
  tft.fillRect(0,  99, W, 33, ILI9341_CYAN);
  tft.fillRect(0, 132, W, 33, ILI9341_MAGENTA);
  tft.fillRect(0, 165, W, 33, ILI9341_YELLOW);
  tft.fillRect(0, 198, W, 33, ILI9341_WHITE);
  tft.fillRect(0, 231, W, 33, ILI9341_BLACK);
  tft.setTextColor(ILI9341_WHITE, ILI9341_BLACK);
  tft.setTextSize(2);
  tft.setCursor(6, 270);
  tft.print("Renalytix");
}

void setup() {
  Serial.begin(115200);
  while (!Serial) delay(10);

  Serial.println();
  Serial.println("==============================================");
  Serial.println(" Renalytix — TEST 08: TFT TOUCHSCREEN");
  Serial.println("==============================================");
  Serial.println(" NOTE: display + touch controller UNVERIFIED");

  tft.begin();
  tft.setRotation(1);                 // landscape; use 0/2/3 to correct orientation
  Serial.printf("Display driver       : ILI9341 (assumed)\n");
  Serial.printf("Display dimensions   : %d x %d px\n", tft.width(), tft.height());

  /* Touch controller: rotation should match the display orientation */
  if (!ts.begin()) {
    Serial.println("TOUCH: XPT2046 NOT FOUND on the configured CS pin.");
  } else {
    ts.setRotation(1);
    Serial.println("TOUCH: XPT2046 initialized.");
  }

  tft.fillScreen(ILI9341_BLACK);
  drawColorBars();

  Serial.println("Colour bars drawn. Confirm on the panel.");
  Serial.println("Commands: colors | touch | nav | status");
  Serial.println("TOUCHSCREEN TEST INITIALIZED");
}

/* Map a raw XPT2046 point onto the display coordinate space. */
static void rawToDisplay(const TS_Point& p, int16_t& dx, int16_t& dy) {
  /* Raw range for the XPT2046 is nominally 0..4095 on both axes.
     These mappings assume rotation 1 (landscape). Re-derive them after
     running the 'touch' command and noting the raw values at known corners. */
  long x = map(p.x, 200, 3900, tft.width(), 0);
  long y = map(p.y, 200, 3900, 0, tft.height());
  dx = constrain(x, 0, tft.width()  - 1);
  dy = constrain(y, 0, tft.height() - 1);
}

static void doTouch() {
  Serial.println("Waiting for a touch (5 s timeout)...");
  uint32_t start = millis();
  while (millis() - start < 5000) {
    if (ts.touched()) {
      TS_Point p = ts.getPoint();
      if (p.z >= TS_MIN_PRESSURE && p.z <= TS_MAX_PRESSURE) {
        Serial.printf("RAW   : X=%d Y=%d Z=%d\n", p.x, p.y, p.z);
        int16_t dx, dy;
        rawToDisplay(p, dx, dy);
        Serial.printf("DISPLAY: X=%d Y=%d\n", dx, dy);
        tft.fillRect(dx - 10, dy - 10, 20, 20, ILI9341_YELLOW);
      } else {
        Serial.printf("Touch ignored: pressure Z=%d outside %d..%d\n",
                      p.z, TS_MIN_PRESSURE, TS_MAX_PRESSURE);
      }
      return;
    }
    delay(10);
  }
  Serial.println("No touch detected (timeout).");
}

static void doNav() {
  const int16_t halfW = tft.width() / 2;
  tft.fillScreen(ILI9341_BLACK);
  tft.fillRect(0, 0, halfW - 2, 70, ILI9341_BLUE);
  tft.fillRect(halfW + 2, 0, halfW - 2, 70, ILI9341_GREEN);
  tft.setTextColor(ILI9341_WHITE);
  tft.setTextSize(3);
  tft.setCursor(24, 24);            tft.print("BTN1");
  tft.setCursor(halfW + 26, 24);    tft.print("BTN2");
  Serial.println("Two buttons drawn. Tap them; run 'touch' to read coordinates.");
}

void loop() {
  if (!Serial.available()) { delay(50); return; }

  String cmd = Serial.readStringUntil('\n');
  cmd.trim();

  if (cmd.equalsIgnoreCase("colors")) {
    drawColorBars();
    Serial.println("Colour bars redrawn.");
  } else if (cmd.equalsIgnoreCase("touch")) {
    doTouch();
  } else if (cmd.equalsIgnoreCase("nav")) {
    doNav();
  } else if (cmd.equalsIgnoreCase("status")) {
    Serial.printf("Display: ILI9341 (assumed) %dx%d\n", tft.width(), tft.height());
    Serial.printf("Touch  : XPT2046 CS=GPIO%d  pressure window %d..%d\n",
                  TOUCH_CS, TS_MIN_PRESSURE, TS_MAX_PRESSURE);
    Serial.println("Controller identity remains UNVERIFIED until you confirm the panel.");
  } else if (cmd.length()) {
    Serial.println("Commands: colors | touch | nav | status");
  }
}