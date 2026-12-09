/* ==========================================================================
   Renalytix TEST 12 — I2C Scanner
   --------------------------------------------------------------------------
   Purpose : Scan both configured I2C buses, list every responding address,
             and annotate known Renalytix device addresses.

   Board   : "ESP32S3 Dev Module"
   Wiring  : Bus 1 : SDA=GPIO8, SCL=GPIO9
             Bus 2 : SDA=GPIO17, SCL=GPIO18  (optional second bus)
   Library : Wire (built-in)

   Serial output (115200):
       I2C SCANNER — BUS 1 (SDA=8, SCL=9)
       Found at 0x29 : TCS34725 colour sensor
       Found at 0x68 : DS3231 RTC
       Found at 0x70 : TCA9548A I2C mux
       ...
   ========================================================================== */

#include <Wire.h>

/* ----------------------- configuration ----------------------- */
static const uint32_t SERIAL_BAUD = 115200;
static const uint8_t  I2C_SDA     = 8;
static const uint8_t  I2C_SCL     = 9;
static const uint8_t  I2C_SDA2    = 17;
static const uint8_t  I2C_SCL2    = 18;
static const bool     ENABLE_BUS2 = false;  // set true when you wire bus 2

/* Known addresses */
static const struct {
  uint8_t addr;
  const char* name;
} KNOWN[] = {
  { 0x29, "TCS34725 colour sensor" },
  { 0x68, "DS3231 RTC"             },
  { 0x70, "TCA9548A I2C mux"       },
  { 0x77, "TCA9548A I2C mux (alt)" },
  { 0x38, "FT6236 capacitive touch" },
  { 0x54, "CST816 capacitive touch" },
};

static const uint8_t NUM_KNOWN = sizeof(KNOWN) / sizeof(KNOWN[0]);

/* ----------------------- scanner ----------------------- */
static void annotate(uint8_t addr) {
  for (uint8_t i = 0; i < NUM_KNOWN; i++) {
    if (KNOWN[i].addr == addr) {
      Serial.printf("       -> known device: %s\n", KNOWN[i].name);
      return;
    }
  }
  Serial.println("       -> unknown device");
}

static int scanBus(TwoWire& wire, const char* busName, uint8_t sda, uint8_t scl) {
  Serial.printf("I2C SCANNER — %s (SDA=%d, SCL=%d)\n", busName, sda, scl);
  int found = 0;
  for (uint8_t addr = 0x03; addr <= 0x77; addr++) {
    wire.beginTransmission(addr);
    uint8_t status = wire.endTransmission();
    if (status == 0) {
      Serial.printf("Found at 0x%02X :\n", addr);
      annotate(addr);
      found++;
    } else if (status != 4 /* not-NAK */ ) {
      /* 1 = data send error, 2 = address NAK, 3 = stop, 5/6 = ...
         We report a NAK once, then move on; a NAK just means no device. */
    }
    delay(5);
  }
  if (found == 0) {
    Serial.println("No responding devices on this bus.");
  }
  Serial.printf("Bus %s scan complete: %d device(s)\n", busName, found);
  Serial.println("------------------------------------------");
  return found;
}

void setup() {
  Serial.begin(SERIAL_BAUD);
  while (!Serial) delay(10);

  Serial.println();
  Serial.println("==============================================");
  Serial.println(" Renalytix — TEST 12: I2C SCANNER");
  Serial.println("==============================================");

  /* Note: a found address is NOT proof of healthy operation — confirm the
     device ID register / device type before trusting it. */

  Wire.begin(I2C_SDA, I2C_SCL, 400000);
  delay(100);
  scanBus(Wire, "BUS 1", I2C_SDA, I2C_SCL);

  if (ENABLE_BUS2) {
    Wire1.begin(I2C_SDA2, I2C_SCL2, 400000);
    delay(100);
    scanBus(Wire1, "BUS 2", I2C_SDA2, I2C_SCL2);
  } else {
    Serial.println("I2C SCANNER — BUS 2 (disabled: set ENABLE_BUS2=true)");
    Serial.println("------------------------------------------");
  }

  Serial.println("I2C SCANNER INITIALIZED. Re-scan with 'rescan'.");
}

void loop() {
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    if (cmd.equalsIgnoreCase("rescan")) {
      Wire.begin(I2C_SDA, I2C_SCL, 400000);
      delay(100);
      scanBus(Wire, "BUS 1", I2C_SDA, I2C_SCL);
      if (ENABLE_BUS2) {
        Wire1.begin(I2C_SDA2, I2C_SCL2, 400000);
        delay(100);
        scanBus(Wire1, "BUS 2", I2C_SDA2, I2C_SCL2);
      }
    } else if (cmd.length()) {
      Serial.println("Commands: rescan");
    }
  }
  delay(50);
}