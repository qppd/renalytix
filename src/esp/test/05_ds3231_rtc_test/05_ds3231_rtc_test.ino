/* ==========================================================================
   Renalytix TEST 05 — DS3231 RTC
   --------------------------------------------------------------------------
   Purpose : Initialize DS3231 via I2C, read/write the current time, detect
             lost-power condition, and verify battery-backed timekeeping.

   Board   : "ESP32S3 Dev Module" (USB CDC On Boot = Enabled)
   Wiring  : DS3231 SDA -> GPIO 8, SCL -> GPIO 9, VDD -> 3V3, GND -> GND
             (Address 0x68 is fixed)
   Library : RTClib (by Adafruit)

   Serial commands (115200):
       time        - print current RTC time
       set HH MM DD MON YYYY - set time
       status      - print RTC status + lost-power flag
   ========================================================================== */

#include <Wire.h>
#include <RTClib.h>

/* ----------------------- configuration ----------------------- */
static const uint32_t SERIAL_BAUD = 115200;
static const uint8_t  I2C_SDA     = 8;
static const uint8_t  I2C_SCL     = 9;
static const uint32_t I2C_CLOCK   = 100000;  // DS3231 max 400 kHz; use 100 k for safety
static const uint32_t REPORT_PERIOD = 60000;  // 60 s

RTC_DS3231 rtc;

void setup() {
  Serial.begin(SERIAL_BAUD);
  while (!Serial) delay(10);

  Serial.println();
  Serial.println("==============================================");
  Serial.println(" Renalytix — TEST 05: DS3231 RTC");
  Serial.println("==============================================");

  Wire.begin(I2C_SDA, I2C_SCL, I2C_CLOCK);
  delay(100);

  if (!rtc.begin()) {
    Serial.println("ERROR: DS3231 not found at 0x68. Check wiring / power.");
    while (1) delay(1000);
  }
  Serial.println("DS3231 found at 0x68");

  if (rtc.lostPower()) {
    Serial.println("WARNING: DS3231 lost power. Time may be incorrect.");
    rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
    Serial.println("Time set from compile time. Correct it with 'set HH MM DD MON YYYY'");
  } else {
    Serial.println("DS3231 has NOT lost power. Time is running.");
  }

  printTime();
  Serial.println("RTC TEST INITIALIZED");
}

void printTime() {
  DateTime now = rtc.now();
  Serial.printf("Date: %02d-%02d-%d  Time: %02d:%02d:%02d  Day: %d\n",
                now.month(), now.day(), now.year(),
                now.hour(), now.minute(), now.second(), now.dayOfTheWeek());
}

void loop() {
  static uint32_t lastReport = 0;
  const uint32_t now = millis();

  if (now - lastReport >= REPORT_PERIOD) {
    lastReport = now;
    printTime();
  }

  if (Serial.available()) {
    String line = Serial.readStringUntil('\n');
    line.trim();

    if (line.equalsIgnoreCase("time")) {
      printTime();
    } else if (line.startsWith("set ")) {
      int h, m, d, mon, y;
      if (sscanf(line.c_str() + 4, "%d %d %d %d %d", &h, &m, &d, &mon, &y) == 5) {
        rtc.adjust(DateTime(y, mon, d, h, m, 0));
        Serial.printf("RTC set to %d:%d:%d %d/%d/%d\n", h, m, d, mon, y, mon);
        printTime();
      } else {
        Serial.println("Usage: set HH MM DD MON YYYY  (e.g. set 12 30 8 12 2026)");
      }
    } else if (line.equalsIgnoreCase("status")) {
      Serial.printf("DS3231 connected: %s  Lost power: %s\n",
                    rtc.begin() ? "YES" : "NO",
                    rtc.lostPower() ? "YES" : "NO");
    } else if (line.length()) {
      Serial.println("Commands: time | set HH MM DD MON YYYY | status");
    }
  }
}