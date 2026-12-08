/* ==========================================================================
   Renalytix TEST 09 — Three Tactile Buttons
   --------------------------------------------------------------------------
   Purpose : Read three tactile buttons, implement debounce, detect short vs
             long press, and report simultaneous press events.

   Board   : "ESP32S3 Dev Module"
   Wiring  : Each button: GPIO -> button -> GND  (internal pull-up enabled)
             Button 1 -> GPIO1, Button 2 -> GPIO2, Button 3 -> GPIO3

   Serial output (115200):
       BUTTON TEST INITIALIZED
       BTN1: SHORT PRESS
       BTN2: LONG PRESS
       BTN1+BTN2: SIMULTANEOUS
   ========================================================================== */

#include <Arduino.h>

/* ----------------------- configuration ----------------------- */
static const uint32_t SERIAL_BAUD   = 115200;
static const uint8_t  BUTTON_PINS[3] = {1, 2, 3};
static const uint8_t  NUM_BUTTONS    = 3;
static const uint16_t DEBOUNCE_MS    = 50;     // debounce window
static const uint16_t LONG_PRESS_MS  = 1000;   // long-press threshold

/* ----------------------- state ----------------------- */
static bool     lastStable[NUM_BUTTONS]   = {true, true, true};  // HIGH = not pressed
static bool     lastRaw[NUM_BUTTONS]      = {true, true, true};
static uint32_t lastChange[NUM_BUTTONS]   = {0, 0, 0};
static uint32_t pressStart[NUM_BUTTONS]   = {0, 0, 0};
static bool     pressReported[NUM_BUTTONS] = {false, false, false};

void setup() {
  Serial.begin(SERIAL_BAUD);
  while (!Serial) delay(10);

  Serial.println();
  Serial.println("==============================================");
  Serial.println(" Renalytix — TEST 09: TACTILE BUTTONS");
  Serial.println("==============================================");

  for (uint8_t i = 0; i < NUM_BUTTONS; i++) {
    pinMode(BUTTON_PINS[i], INPUT_PULLUP);
  }

  Serial.println("BUTTON TEST INITIALIZED");
  Serial.println("Press buttons to see events. Hold >1s for long press.");
}

void loop() {
  uint32_t now = millis();
  bool currentlyPressed[NUM_BUTTONS];

  /* Debounce each button */
  for (uint8_t i = 0; i < NUM_BUTTONS; i++) {
    bool raw = digitalRead(BUTTON_PINS[i]);  // LOW = pressed
    if (raw != lastRaw[i]) {
      lastRaw[i]   = raw;
      lastChange[i] = now;
    }
    if (now - lastChange[i] >= DEBOUNCE_MS) {
      lastStable[i] = raw;
    }
    currentlyPressed[i] = (lastStable[i] == LOW);
  }

  /* Detect press / release / long-press */
  for (uint8_t i = 0; i < NUM_BUTTONS; i++) {
    if (currentlyPressed[i] && pressStart[i] == 0) {
      pressStart[i] = now;
      pressReported[i] = false;
    }

    if (currentlyPressed[i] && !pressReported[i] &&
        (now - pressStart[i] >= LONG_PRESS_MS)) {
      Serial.printf("BTN%d: LONG PRESS\n", i + 1);
      pressReported[i] = true;
    }

    if (!currentlyPressed[i] && pressStart[i] != 0) {
      if (!pressReported[i]) {
        Serial.printf("BTN%d: SHORT PRESS\n", i + 1);
      }
      pressStart[i] = 0;
      pressReported[i] = false;
    }
  }

  /* Simultaneous press detection */
  int pressedCount = 0;
  for (uint8_t i = 0; i < NUM_BUTTONS; i++) {
    if (currentlyPressed[i]) pressedCount++;
  }
  if (pressedCount >= 2) {
    Serial.print("SIMULTANEOUS: ");
    for (uint8_t i = 0; i < NUM_BUTTONS; i++) {
      if (currentlyPressed[i]) {
        Serial.printf("BTN%d ", i + 1);
      }
    }
    Serial.println();
    delay(500); // prevent flooding
  }

  delay(5);
}