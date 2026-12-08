/* ==========================================================================
   Renalytix TEST 10 — Battery Voltage Monitor (2S Li-ion, 7.4V nominal)
   --------------------------------------------------------------------------
   Purpose : Read battery voltage through a resistor divider, convert the ADC
             reading to a real voltage, estimate charge level, and warn on low
             battery.

   !! ELECTRICAL SAFETY !!
   The 7.4V (8.4V full) battery pack must NEVER connect directly to a GPIO.
   A divider is required. Values used here:
       VBAT+ --[ 100k ]--+--[ 22k ]-- GND
                        |
                       GPIO 4 (ADC1_CH3, 12-bit)
   Ratio    : 22 / (100 + 22) = 0.1803
   Vbat max : 8.4 V -> 1.51 V at the pin (safe)
   A 100 nF capacitor from GPIO4 to GND is recommended to filter ADC noise.

   Board   : "ESP32S3 Dev Module"
   Library : none (analogRead is built-in)

   Serial output (115200):
       BATTERY MONITOR INITIALIZED
       ADC raw: 1854  Voltage: 7.82 V  Level: ~80%
   ========================================================================== */

#include <Arduino.h>

/* ----------------------- configuration ----------------------- */
static const uint32_t SERIAL_BAUD  = 115200;
static const uint8_t  VBAT_PIN     = 4;          // GPIO4 = ADC1_CH3
static const float   R1            = 100000.0;   // ohms — VERIFY with a multimeter
static const float   R2            = 22000.0;    // ohms — VERIFY with a multimeter
static const float   CAL_OFFSET    = 0.0;        // volts, measured correction
static const uint32_t SAMPLE_PERIOD = 2000;      // ms

/* 2S Li-ion thresholds (open-circuit approximations) */
static const float VBAT_FULL   = 8.4;
static const float VBAT_75     = 8.0;
static const float VBAT_50     = 7.6;
static const float VBAT_25     = 7.3;
static const float VBAT_LOW    = 7.0;    // ~3.5V/cell — warn user
static const float VBAT_CRIT   = 6.6;    // ~3.3V/cell — stop / shut down

/* ----------------------- helpers ----------------------- */
static float dividerRatio() {
  return R2 / (R1 + R2);
}

static float readBatteryVoltage() {
  /* Average several samples to reduce ADC noise */
  const int N = 16;
  uint32_t sum = 0;
  for (int i = 0; i < N; i++) {
    sum += analogRead(VBAT_PIN);
    delay(2);
  }
  float avg = sum / (float)N;

  /* ESP32-S3 ADC: 12-bit (0..4095) with 11 dB attenuation -> ~0..3.1V usable */
  const float ADC_VREF = 3.1;
  float pinVoltage = (avg / 4095.0) * ADC_VREF;
  return pinVoltage / dividerRatio() + CAL_OFFSET;
}

static int estimateLevel(float v) {
  if (v >= VBAT_FULL) return 100;
  if (v >= VBAT_75)   return 75;
  if (v >= VBAT_50)   return 50;
  if (v >= VBAT_25)   return 25;
  if (v >= VBAT_LOW)  return 15;
  return 0;
}

void setup() {
  Serial.begin(SERIAL_BAUD);
  while (!Serial) delay(10);

  Serial.println();
  Serial.println("==============================================");
  Serial.println(" Renalytix — TEST 10: BATTERY VOLTAGE MONITOR");
  Serial.println("==============================================");
  Serial.printf("Divider: R1=%.0f  R2=%.0f  ratio=%.4f\n",
                R1, R2, dividerRatio());
  Serial.println("Verify divider values with a multimeter before trusting readings.");
  Serial.println("BATTERY MONITOR INITIALIZED");

  analogReadResolution(12);
  analogSetPinAttenuation(VBAT_PIN, ADC_11db);
}

void loop() {
  static uint32_t lastSample = 0;
  uint32_t now = millis();
  if (now - lastSample < SAMPLE_PERIOD) return;
  lastSample = now;

  float v = readBatteryVoltage();
  int   level = estimateLevel(v);

  Serial.printf("Voltage: %.2f V  Level: ~%d%%\n", v, level);

  if (v <= VBAT_CRIT) {
    Serial.println("!!! CRITICAL: battery below 6.6 V. Power device down now.");
  } else if (v <= VBAT_LOW) {
    Serial.println("WARNING: Low battery. Connect charger soon.");
  }

  if (v > VBAT_FULL + 0.2) {
    Serial.println("WARNING: reading above expected max — check divider wiring.");
  }
}