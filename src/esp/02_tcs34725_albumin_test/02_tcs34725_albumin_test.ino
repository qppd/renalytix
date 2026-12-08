/* ==========================================================================
   Renalytix TEST 02 — TCS34725 Albumin Sensor (single I2C bus)
   --------------------------------------------------------------------------
   Purpose : Read raw RGBC from the first TCS34725 (albumin channel) and
             print normalized RGB + Clear values.

   Board   : "ESP32S3 Dev Module" (USB CDC On Boot = Enabled)
   Wiring  : TCS34725 SDA -> GPIO 8, SCL -> GPIO 9, VDD -> 3V3, GND -> GND
             (Address 0x29 is fixed on this sensor)
   Library : Adafruit TCS34725 (depends on Adafruit BusIO)

   Expected Serial output (115200 baud):
       ALBUMIN SENSOR INITIALIZED
       Sensor found at 0x29
       Integration time: 2.4 ms (1x), Gain: 1x
       R: 1234 G: 2345 B: 3456 C: 4567
       Normalized RGB: 0.21, 0.40, 0.59
       Sensor Status: OK
   ========================================================================== */

#include <Wire.h>
#include <Adafruit_TCS34725.h>

/* ----------------------- configuration ----------------------- */
static const uint32_t SERIAL_BAUD    = 115200;
static const uint8_t  I2C_SDA        = 8;
static const uint8_t  I2C_SCL        = 9;
static const uint32_t I2C_CLOCK      = 400000;
static const uint32_t SAMPLE_PERIOD  = 1000;  // ms between samples
static const uint8_t  I2C_ADDR       = 0x29;

/* sensor setup: 2.4 ms integration, 1x gain (adjust for your light level) */
static const uint8_t INTEG_TIME = TCS34725_INTEGRATIONTIME_2_4MS;
static const tcs34725Gain_t GAIN = TCS34725_GAIN_1X;

/* ----------------------- globals ----------------------- */
Adafruit_TCS34725 tcs = Adafruit_TCS34725(INTEG_TIME, GAIN);
uint32_t lastSample = 0;

void setup() {
  Serial.begin(SERIAL_BAUD);
  while (!Serial) delay(10);

  Serial.println();
  Serial.println("==============================================");
  Serial.println(" Renalytix — TEST 02: ALBUMIN SENSOR (TCS34725)");
  Serial.println("==============================================");

  /* I2C */
  Wire.begin(I2C_SDA, I2C_SCL, I2C_CLOCK);
  delay(50);

  /* Sensor */
  if (!tcs.begin(I2C_ADDR, &Wire)) {
    Serial.println("ERROR: TCS34725 not found at 0x29. Check wiring / power.");
    while (1) delay(1000);
  }
  Serial.println("Sensor found at 0x29");
  Serial.printf("Integration time: %d, Gain: %d\n", INTEG_TIME, GAIN);
  Serial.println("ALBUMIN SENSOR INITIALIZED");
}

void loop() {
  uint32_t now = millis();
  if (now - lastSample < SAMPLE_PERIOD) return;
  lastSample = now;

  uint16_t r, g, b, c;
  tcs.getRawData(&r, &g, &b, &c);

  /* Normalize RGB by Clear channel (avoid div-by-zero) */
  float nr = 0, ng = 0, nb = 0;
  if (c > 0) {
    nr = (float)r / c;
    ng = (float)g / c;
    nb = (float)b / c;
  }

  Serial.printf("R: %u  G: %u  B: %u  C: %u\n", r, g, b, c);
  Serial.printf("Normalized RGB: %.3f, %.3f, %.3f\n", nr, ng, nb);
  Serial.println("Sensor Status: OK");
  Serial.println("----------------------------------------------");
}