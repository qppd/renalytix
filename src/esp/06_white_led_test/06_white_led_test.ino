/* ==========================================================================
   Renalytix TEST 06 — Four White LEDs (PWM illumination control)
   --------------------------------------------------------------------------
   Purpose : Independently control each of 4 white LEDs via PWM, support
             serial commands for brightness, sequential/simultaneous activation.

   Board   : "ESP32S3 Dev Module"
   Wiring  : Each LED -> MOSFET gate (through 10k) -> GPIO
             LED anode -> 5V -> LED -> drain of MOSFET -> GND
             Source of MOSFET -> GND
   Pins    : LED1=GPIO47, LED2=GPIO48, LED3=GPIO45, LED4=GPIO6

   Serial commands (115200):
       all ON <0-255>   - turn all LEDs on at given brightness
       all OFF           - turn all LEDs off
       led <1-4> ON <0-255> - set individual LED
       seq               - sequential light-up test
       sim               - all on simultaneously test
       status            - report current LED states
   ========================================================================== */

#include <Arduino.h>

/* ----------------------- pin definitions ----------------------- */
static const uint8_t LED_PINS[4] = {47, 48, 45, 6};
static const uint8_t NUM_LEDS    = 4;
static const uint32_t LEDC_FREQ = 1000;  // 1 kHz PWM
static const uint8_t  LEDC_RES  = 8;     // 8-bit resolution (0-255)

/* LEDC channel assignment */
static const uint8_t LEDC_CHAN[4] = {LEDC_CHANNEL_0, LEDC_CHANNEL_1, LEDC_CHANNEL_2, LEDC_CHANNEL_3};

void setup() {
  Serial.begin(115200);
  while (!Serial) delay(10);

  Serial.println();
  Serial.println("==============================================");
  Serial.println(" Renalytix — TEST 06: WHITE LED ILLUMINATION");
  Serial.println("==============================================");

  for (uint8_t i = 0; i < NUM_LEDS; i++) {
    ledcAttach(LED_PINS[i], LEDC_FREQ, LEDC_RES);
  }
  /* All LEDs off initially */
  for (uint8_t i = 0; i < NUM_LEDS; i++) {
    ledcWrite(LED_PINS[i], 0);
  }

  Serial.println("LED TEST INITIALIZED. Use serial commands to control LEDs.");
}

static uint8_t brightness[NUM_LEDS] = {0, 0, 0, 0};

void setLED(uint8_t idx, uint8_t b) {
  if (idx >= NUM_LEDS) return;
  brightness[idx] = b;
  ledcWrite(LED_PINS[idx], b);
}

void loop() {
  if (!Serial.available()) {
    delay(50);
    return;
  }

  String line = Serial.readStringUntil('\n');
  line.trim();

  if (line.startsWith("all ON")) {
    int b = line.substring(6).toInt();
    if (b < 0) b = 0; if (b > 255) b = 255;
    for (uint8_t i = 0; i < NUM_LEDS; i++) setLED(i, b);
    Serial.printf("All LEDs ON at brightness %d\n", b);
  } else if (line.equalsIgnoreCase("all OFF")) {
    for (uint8_t i = 0; i < NUM_LEDS; i++) setLED(i, 0);
    Serial.println("All LEDs OFF");
  } else if (line.startsWith("led ")) {
    int idx, b;
    if (sscanf(line.c_str() + 4, "%d %d", &idx, &b) == 2) {
      setLED((uint8_t)(idx - 1), b < 0 ? 0 : (b > 255 ? 255 : b));
      Serial.printf("LED%d -> brightness %d\n", idx, b);
    } else {
      Serial.println("Usage: led <1-4> <0-255>");
    }
  } else if (line.equalsIgnoreCase("seq")) {
    Serial.println("Sequential test: lighting LEDs one at a time");
    for (uint8_t i = 0; i < NUM_LEDS; i++) {
      for (uint8_t j = 0; j < NUM_LEDS; j++) setLED(j, 0);
      setLED(i, 200);
      delay(500);
    }
    for (uint8_t i = 0; i < NUM_LEDS; i++) setLED(i, 0);
    Serial.println("Sequential test complete.");
  } else if (line.equalsIgnoreCase("sim")) {
    Serial.println("Simultaneous test: all LEDs ON at 255");
    for (uint8_t i = 0; i < NUM_LEDS; i++) setLED(i, 255);
    delay(3000);
    for (uint8_t i = 0; i < NUM_LEDS; i++) setLED(i, 0);
    Serial.println("Simultaneous test complete.");
  } else if (line.equalsIgnoreCase("status")) {
    for (uint8_t i = 0; i < NUM_LEDS; i++) {
      Serial.printf("LED%d (GPIO%02d): brightness=%d  ", i + 1, LED_PINS[i], brightness[i]);
    }
    Serial.println();
  } else if (line.length()) {
    Serial.println("Commands: all ON <0-255> | all OFF | led <1-4> <0-255> | seq | sim | status");
  }
}