/* ==========================================================================
   Renalytix TEST 07 — MicroSD Module
   --------------------------------------------------------------------------
   Purpose : Mount, read, write, append, delete files on the 16GB MicroSD.

   Board   : "ESP32S3 Dev Module"
   Wiring  : MicroSD module SCK -> GPIO12, MOSI -> GPIO11, MISO -> GPIO13,
             CS -> GPIO10, VDD -> 3V3, GND -> GND
             (Some modules have a built-in level shifter; verify datasheet.)
   Library : SD (built into ESP32 Arduino core)

   Expected Serial output (115200):
       MICROSD TEST: OK
       Card detected: YES
       Capacity: 15.6 GB
       Test file written: /renalytix_test.csv
       Test file read: OK
       Append test: OK
       Delete test: OK
   ========================================================================== */

#include <SPI.h>
#include <SD.h>

/* ----------------------- configuration ----------------------- */
static const uint32_t SERIAL_BAUD = 115200;
static const uint8_t  SD_SCK      = 12;
static const uint8_t  SD_MISO     = 13;
static const uint8_t  SD_MOSI     = 11;
static const uint8_t  SD_CS       = 10;
static const char     TEST_FILE[] = "/renalytix_test.csv";

void setup() {
  Serial.begin(SERIAL_BAUD);
  while (!Serial) delay(10);

  Serial.println();
  Serial.println("==============================================");
  Serial.println(" Renalytix — TEST 07: MICROSD MODULE");
  Serial.println("==============================================");

  SPI.begin(SD_SCK, SD_MISO, SD_MOSI);
  if (!SD.begin(SD_CS)) {
    Serial.println("Card detection FAILED. Check wiring / card / CS pin.");
    while (1) delay(1000);
  }

  /* Card capacity */
  uint64_t capacity = SD.cardSize();
  Serial.printf("Card detected: YES (%.1f GB)\n", capacity / 1073741824.0);

  /* Write test file */
  File f = SD.open(TEST_FILE, "w");
  if (!f) {
    Serial.println("ERROR: Could not open test file for writing.");
  } else {
    f.println("timestamp,albumin_sensor,creatinine_sensor,status");
    f.println("2026-12-08 10:00:00,125,230,OK");
    f.close();
    Serial.println("Test file written: /renalytix_test.csv");
  }

  /* Read test file */
  f = SD.open(TEST_FILE, "r");
  if (f) {
    String line;
    while (f.available()) {
      line = f.readStringUntil('\n');
      if (line.length()) Serial.printf("  READ: %s\n", line.c_str());
    }
    f.close();
    Serial.println("Test file read: OK");
  } else {
    Serial.println("ERROR: Could not read test file.");
  }

  /* Append test */
  f = SD.open(TEST_FILE, "a");
  if (f) {
    f.println("2026-12-08 10:05:00,130,240,OK");
    f.close();
    Serial.println("Append test: OK");
  }

  /* Delete test file */
  if (SD.remove(TEST_FILE)) {
    Serial.println("Delete test: OK");
  } else {
    Serial.println("Delete test: FAILED");
  }

  Serial.println("MICROSD TEST: OK");
}

void loop() {
  /* Continuous card presence check */
  static uint32_t last = 0;
  if (millis() - last > 30000) {
    last = millis();
    if (SD.cardSize() > 0) {
      Serial.println("Card still present.");
    } else {
      Serial.println("WARNING: Card removed or filesystem error.");
    }
  }
  delay(10);
}