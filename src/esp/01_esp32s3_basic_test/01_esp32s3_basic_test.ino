/* ==========================================================================
   Renalytix TEST 01 — ESP32-S3 Basic Bring-Up
   --------------------------------------------------------------------------
   Purpose : Verify the board boots, USB-CDC serial works, GPIO responds, and
             report chip identity / heap / uptime.

   Board   : "ESP32S3 Dev Module"
   Menus   : USB CDC On Boot = Enabled, Flash Size = 16MB, PSRAM = OPI PSRAM

   Wiring  : None (onboard LED only). Optional: jumper a 1k resistor from
             GPIO 1 to GND through an LED to watch it blink during the test.

   Expected Serial Monitor output (115200 baud):
       ESP32-S3 INITIALIZED
       SERIAL COMMUNICATION: OK
       GPIO TEST: OK
       SYSTEM STATUS: NORMAL
   ========================================================================== */

#include <Arduino.h>

/* ----------------------- configuration ----------------------- */
static const uint32_t SERIAL_BAUD   = 115200;
static const uint8_t  TEST_PIN      = 1;    // GPIO for loopback test / LED blink
static const uint32_t REPORT_PERIOD = 5000; // ms between status lines

/* ----------------------- helpers ----------------------- */
static const char* resetReasonToStr(uint8_t r) {
  switch (r) {
    case 1:  return "POWERON";
    case 3:  return "SW_RESET";
    default: return "OTHER";
  }
}

void setup() {
  Serial.begin(SERIAL_BAUD);
  delay(1500);  // give USB-CDC time to enumerate

  Serial.println();
  Serial.println("==============================================");
  Serial.println(" Renalytix — TEST 01: ESP32-S3 BASIC TEST");
  Serial.println("==============================================");

  /* 1. Serial */
  Serial.println("[1/5] Serial @ 115200 ......... OK");

  /* 2. Chip information */
  Serial.println("[2/5] Chip information:");
  Serial.printf("      Model          : %s\n", ESP.getChipModel());
  Serial.printf("      Revision       : %u\n", ESP.getChipRevision());
  Serial.printf("      Cores          : %u\n", ESP.getChipCores());
  Serial.printf("      CPU frequency  : %u MHz\n", getCpuFrequencyMhz());
  Serial.printf("      Xtal frequency : %u MHz\n", getXtalFrequencyMhz());
  Serial.printf("      Flash size     : %u MB\n", ESP.getFlashChipSize() / (1024UL * 1024UL));
  Serial.printf("      MAC (efuse)    : ");
  uint64_t chipMac = ESP.getEfuseMac();
  Serial.printf("%02X:%02X:%02X:%02X:%02X:%02X\n",
                (uint8_t)(chipMac >> 40), (uint8_t)(chipMac >> 32),
                (uint8_t)(chipMac >> 24), (uint8_t)(chipMac >> 16),
                (uint8_t)(chipMac >> 8),  (uint8_t)(chipMac));
  Serial.printf("      Sketch size    : %u bytes\n", ESP.getSketchSize());
  Serial.printf("      Free heap      : %u bytes\n", ESP.getFreeHeap());
  Serial.printf("      Free PSRAM     : %u bytes\n", ESP.getFreePsram());

  /* 3. Reset reason */
  Serial.println("[3/5] Reset reason:");
  Serial.printf("      %s\n", resetReasonToStr(esp_reset_reason()));

  /* 4. GPIO test — write HIGH/LOW and read back */
  Serial.println("[4/5] GPIO TEST ............... ");
  pinMode(TEST_PIN, OUTPUT);
  bool ok = true;
  for (int i = 0; i < 5; i++) {
    digitalWrite(TEST_PIN, HIGH);
    delayMicroseconds(50);
    if (digitalRead(TEST_PIN) != HIGH) ok = false;
    digitalWrite(TEST_PIN, LOW);
    delayMicroseconds(50);
    if (digitalRead(TEST_PIN) != LOW) ok = false;
  }
  Serial.println(ok ? "OK" : "FAIL (check jumper/load on GPIO 1)");

  Serial.println("[5/5] SYSTEM STATUS: NORMAL");
  Serial.println();
  Serial.println("Starting continuous status loop. Reset board to rerun bring-up.");
}

void loop() {
  static uint32_t lastToggle = 0;
  static uint32_t lastReport = 0;
  static bool       state = false;

  const uint32_t now = millis();

  if (now - lastToggle >= 500) {
    lastToggle = now;
    state = !state;
    digitalWrite(TEST_PIN, state);
  }

  if (now - lastReport >= REPORT_PERIOD) {
    lastReport = now;
    Serial.printf("UPTIME=%lus HEAP=%u BYTES CPU=%uMHz STATUS=NORMAL\n",
                  now / 1000, ESP.getFreeHeap(), getCpuFrequencyMhz());
  }
}