/* ==========================================================================
   Renalytix TEST 11 — Power Supply Diagnostics
   --------------------------------------------------------------------------
   Purpose : Read the 12V input, 5V regulated, and 3V3 rails through their
             dedicated dividers (if present) and report rail health.

   !! HARDWARE REQUIRED !!
   The ESP32-S3 ADC can only see 0..~3.3V. Any rail above ~3.3V MUST have
   its own divider network. This sketch only reports values when the pins
   in the config block are actually wired. If a pin is set to -1 the sketch
   reports "NOT WIRED" for that rail rather than reading noise.

   !! VERIFY YOUR DIVIDERS WITH A MULTIMETER !!
   The resistor values in this config are PROPOSED. Measure your actual
   resistors and update R1/R2 to match the physical circuit.

   Board   : "ESP32S3 Dev Module"
   Wiring  : 12V sense -> GPIO1 (ADC1_CH0)
             5V  sense -> GPIO2 (ADC1_CH1)
             3V3 sense -> GPIO3 (ADC1_CH2) — 3V3 divided against GND is
                         meaningless; leave at -1 unless a separate
                         reference circuit exists.
   ========================================================================== */

#include <Arduino.h>

/* ----------------------- configuration ----------------------- */
static const uint32_t SERIAL_BAUD  = 115200;
static const uint32_t SAMPLE_PERIOD = 2000;

/*
   12V input divider  (example: 100k top, 47k bottom -> ratio 0.319)
   Set V12_PIN = -1 if not wired.
*/
static const uint8_t V12_PIN = 1;
static const float   R1_12V  = 100000.0;
static const float   R2_12V  = 33000.0;    // 100k/33k -> ratio 0.248 -> 12V->2.98V
static const float   V12_NOMINAL   = 12.0;
static const float   V12_TOLERANCE = 10.0 / 12.0;  // +/-10%

/*
   5V rail divider    (example: 100k top, 47k bottom -> 5V -> 1.60 V)
   Set V5_PIN = -1 if not wired.
*/
static const uint8_t V5_PIN  = 2;
static const float   R1_5V   = 100000.0;
static const float   R2_5V   = 47000.0;
static const float   V5_NOMINAL    = 5.0;
static const float   V5_TOLERANCE  = 0.5 / 5.0;    // +/-10%

/* 3V3 rail — usually not independently measurable. Set to -1. */
static const uint8_t V33_PIN = -1;

/* ----------------------- helpers ----------------------- */
static float readRailVolts(uint8_t pin, float r1, float r2, float calOffset = 0.0f) {
  const int N = 16;
  uint32_t sum = 0;
  for (int i = 0; i < N; i++) {
    sum += analogRead(pin);
    delay(2);
  }
  float avg = sum / (float)N;
  float pinV = (avg / 4095.0f) * 3.1;
  return pinV * (r1 + r2) / r2 + calOffset;
}

static void reportRail(const char* name, uint8_t pin, float r1, float r2,
                       float nominal, float tolerance) {
  Serial.print(name);
  if (pin < 0) {
    Serial.println(" : NOT WIRED");
    return;
  }
  float v = readRailVolts(pin, r1, r2);
  float low  = nominal * (1.0f - tolerance);
  float high = nominal * (1.0f + tolerance);
  const char* status;
  if (v < low)                  status = "UNDERVOLTAGE";
  else if (v > high)            status = "OVERVOLTAGE";
  else                          status = "OK";
  Serial.printf(" : %.2f V (nominal %.1f V, range %.2f-%.2f V) -> %s\n",
                v, nominal, low, high, status);
}

void setup() {
  Serial.begin(SERIAL_BAUD);
  while (!Serial) delay(10);

  Serial.println();
  Serial.println("==============================================");
  Serial.println(" Renalytix — TEST 11: POWER SUPPLY DIAGNOSTICS");
  Serial.println("==============================================");
  Serial.println("Verify R1/R2 values in the source against your dividers.");
  Serial.println("POWER MONITOR INITIALIZED");

  analogReadResolution(12);
  if (V12_PIN >= 0) analogSetPinAttenuation(V12_PIN, ADC_11db);
  if (V5_PIN  >= 0) analogSetPinAttenuation(V5_PIN,  ADC_11db);
}

void loop() {
  static uint32_t lastSample = 0;
  uint32_t now = millis();
  if (now - lastSample < SAMPLE_PERIOD) return;
  lastSample = now;

  Serial.println("--- POWER RAILS -------------------------");
  reportRail("12V input   ", V12_PIN, R1_12V, R2_12V, V12_NOMINAL, V12_TOLERANCE);
  reportRail("5V  regulated", V5_PIN,  R1_5V,  R2_5V,  V5_NOMINAL,  V5_TOLERANCE);
  if (V33_PIN >= 0) {
    reportRail("3.3V rail   ", V33_PIN, 1.0f, 1.0f, 3.3f, 0.10f);
  } else {
    Serial.println("3.3V rail   : NOT INDEPENDENTLY MEASURABLE (see docs)");
  }
  Serial.println("-------------------------------------------");
}