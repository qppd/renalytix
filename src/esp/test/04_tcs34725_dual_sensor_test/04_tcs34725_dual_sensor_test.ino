/* ==========================================================================
   Renalytix TEST 04 — Dual TCS34725 with TCA9548A I2C Multiplexer
   --------------------------------------------------------------------------
   Purpose : Read both TCS34725 sensors simultaneously via a TCA9548A mux.

   The TCS34725 has a fixed I2C address (0x29), so two sensors cannot share
   one unmodified bus. The TCA9548A provides 8 independent I2C channels; we
   place each sensor on its own channel:
       Channel 0 -> TCS34725 (albumin)
       Channel 1 -> TCS34725 (creatinine)

   Board   : "ESP32S3 Dev Module" (USB CDC On Boot = Enabled)
   Wiring  : TCA9548A SDA/SCL -> GPIO 8/9, A0/A1/A2 -> GND (address 0x70)
             TCA9548A ch0 (P0) -> TCS34725-1 SDA/SCL
             TCA9548A ch1 (P1) -> TCS34725-2 SDA/SCL
   Libraries: TCA9548, Adafruit TCS34725, Adafruit BusIO

   Serial commands (115200):
       sample       - print one reading from each sensor
       albumin      - read albumin sensor only
       creatinine   - read creatinine sensor only
       status       - report mux + both sensor connection
   ========================================================================== */

#include <Wire.h>
#include <TCA9548.h>
#include <Adafruit_TCS34725.h>

/* ----------------------- configuration ----------------------- */
static const uint32_t SERIAL_BAUD    = 115200;
static const uint8_t  I2C_SDA        = 8;
static const uint8_t  I2C_SCL        = 9;
static const uint32_t I2C_CLOCK      = 400000;
static const uint8_t  MUX_ADDR       = 0x70;
static const uint8_t  CH_ALBUMIN     = 0;
static const uint8_t  CH_CREAT       = 1;
static const uint8_t  TCS_ADDR       = 0x29;

static const uint8_t  INTEG_TIME = TCS34725_INTEGRATIONTIME_2_4MS;
static const tcs34725Gain_t GAIN = TCS34725_GAIN_1X;

/* ----------------------- globals ----------------------- */
TCA9548 mux(MUX_ADDR, &Wire);
Adafruit_TCS34725 albumin = Adafruit_TCS34725(INTEG_TIME, GAIN);
Adafruit_TCS34725 creatSensor = Adafruit_TCS34725(INTEG_TIME, GAIN);

bool albumin_ok = false;
bool creat_ok   = false;

static void selectChannel(uint8_t ch) {
  mux.selectChannel(ch);
}

void setup() {
  Serial.begin(SERIAL_BAUD);
  while (!Serial) delay(10);

  Serial.println();
  Serial.println("==============================================");
  Serial.println(" Renalytix — TEST 04: DUAL TCS34725 (TCA9548A)");
  Serial.println("==============================================");

  Wire.begin(I2C_SDA, I2C_SCL, I2C_CLOCK);
  delay(50);

  if (!mux.begin(0x00)) {
    Serial.println("ERROR: TCA9548A not found at 0x70. Check A0/A1/A2 pins.");
  } else {
    Serial.println("TCA9548A found at 0x70");
  }

  /* Initialize albumin on channel 0 */
  selectChannel(CH_ALBUMIN);
  albumin_ok = albumin.begin(TCS_ADDR, &Wire);
  if (albumin_ok) Serial.println("ALBUMIN sensor found on ch0");
  else Serial.println("WARNING: ALBUMIN sensor not responding on ch0");

  /* Initialize creatinine on channel 1 */
  selectChannel(CH_CREAT);
  creat_ok = creatSensor.begin(TCS_ADDR, &Wire);
  if (creat_ok) Serial.println("CREATININE sensor found on ch1");
  else Serial.println("WARNING: CREATININE sensor not responding on ch1");

  Serial.println("DUAL SENSOR TEST INITIALIZED");
}

void printSensor(const char* label, Adafruit_TCS34725* s, uint8_t ch) {
  selectChannel(ch);
  uint16_t r, g, b, c;
  s->getRawData(&r, &g, &b, &c);

  float nr = 0, ng = 0, nb = 0;
  if (c > 0) {
    nr = (float)r / c;
    ng = (float)g / c;
    nb = (float)b / c;
  }

  Serial.printf("%s SENSOR\n", label);
  Serial.printf("R: %u  G: %u  B: %u  C: %u\n", r, g, b, c);
  Serial.printf("Normalized RGB: %.3f, %.3f, %.3f\n", nr, ng, nb);
  Serial.println("Sensor Status: OK");
}

void loop() {
  if (!Serial.available()) {
    delay(50);
    return;
  }

  String cmd = Serial.readStringUntil('\n');
  cmd.trim();

  if (cmd.equalsIgnoreCase("sample")) {
    printSensor("ALBUMIN", &albumin, CH_ALBUMIN);
    printSensor("CREATININE", &creatSensor, CH_CREAT);
    Serial.println("----------------------------------------------");
  } else if (cmd.equalsIgnoreCase("albumin")) {
    printSensor("ALBUMIN", &albumin, CH_ALBUMIN);
  } else if (cmd.equalsIgnoreCase("creatinine")) {
    printSensor("CREATININE", &creatSensor, CH_CREAT);
  } else if (cmd.equalsIgnoreCase("status")) {
    Serial.printf("MUX: %s  ALBUMIN(ch0): %s  CREATININE(ch1): %s\n",
                  mux.isConnected() ? "OK" : "NOT FOUND",
                  albumin_ok ? "OK" : "NOT FOUND",
                  creat_ok ? "OK" : "NOT FOUND");
  } else {
    Serial.println("Commands: sample | albumin | creatinine | status");
  }
}