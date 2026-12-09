/* ==========================================================================
   Renalytix — Shared Pin Definitions & Build Configuration
   --------------------------------------------------------------------------
   Target : ESP32-S3 (DevKitC-1 / generic ESP32-S3 dev board, esp32:esp32 core)
   Frame  : Arduino IDE 2.x — use this file as a tab in every sketch, or copy
            the constants into each sketch so each test stays independent.

   IMPORTANT — BOARD MENU SETTINGS (Arduino IDE → Tools):
     Board            : "ESP32S3 Dev Module"
     USB CDC On Boot  : Enabled          <- required for Serial over USB
     Flash Size       : 16MB (or match your module)
     PSRAM            : OPI PSRAM        <- if your board has PSRAM
     Partition Scheme : Default 4MB with spiffs
     Upload Speed     : 921600

   ELECTRICAL WARNING
     Every GPIO below is a *proposed* assignment. Verify against your actual
     perfboard wiring before powering anything up:
       - Never connect the 7.4V battery or 12V rail directly to a GPIO.
       - The battery monitor uses a divider that scales 8.4V max -> <3.3V.
       - White LEDs are driven through a logic-level MOSFET or transistor,
         NOT directly from a GPIO (max ~40 mA absolute, ~20 mA safe).
   ========================================================================== */

#ifndef RENALYTIX_PINS_H
#define RENALYTIX_PINS_H

#include <Arduino.h>

/* ----------------------------------------------------------------------
   PROJECT METADATA
   ---------------------------------------------------------------------- */
#define FIRMWARE_VERSION     "1.0.0"
#define FIRMWARE_BUILD       "2026-12-08"
#define DEVICE_NAME          "Renalytix"

/* ----------------------------------------------------------------------
   I2C BUS — sensors & RTC
   ----------------------------------------------------------------------
   Default Wire bus on the "ESP32S3 Dev Module" variant: SDA=8, SCL=9.
   Both TCS34725 sensors share address 0x29, so they CANNOT sit on the same
   unmodified bus. Two options are supported (see sketch 04):
     A) TCA9548A multiplexer on this bus
     B) Two independent I2C buses (Wire + Wire1)
   The second bus pins below are only used if you wire it that way.
   ---------------------------------------------------------------------- */
#define PIN_I2C_SDA          8
#define PIN_I2C_SCL          9
#define PIN_I2C_SDA2         17    // Second bus for dual-sensor wiring (optional)
#define PIN_I2C_SCL2         18
#define I2C_CLOCK_HZ         400000 // 400 kHz fast mode

#define I2C_ADDR_TCS34725    0x29
#define I2C_ADDR_DS3231     0x68
#define I2C_ADDR_TCA9548A   0x70

/* ----------------------------------------------------------------------
   SPI — MicroSD card module
   ----------------------------------------------------------------------
   Standard VSPI/FSPI pins for the ESP32-S3. The SD library is initialized
   explicitly with these pins, so the board's default SS/MOSI/MISO labels
   do not have to match.
   ---------------------------------------------------------------------- */
#define PIN_SD_CS            10
#define PIN_SD_MOSI          11
#define PIN_SD_MISO          13
#define PIN_SD_SCK           12
#define PIN_SD_EN            14    // Optional: power-enable / card-detect.
                                   // Set to -1 if not wired.

/* ----------------------------------------------------------------------
   TFT DISPLAY + TOUCH — PROPOSED, UNVERIFIED HARDWARE
   ----------------------------------------------------------------------
   !! Your touchscreen controller is NOT yet identified !!
   The spec forbids assuming ILI9341 / ST7789 / etc. before verification.
   These pins follow the common "ESP32-2432S028" (Cheap Yellow Display) and
   generic 2.4"/2.8" SPI touch shields that use:
       ILI9341 (display) + XPT2046 (resistive touch)
   If your board uses a capacitive controller (FT6236 / CST816 / GT911) the
   touch driver changes completely — see docs/TROUBLESHOOTING.md.
   ---------------------------------------------------------------------- */
#define PIN_TFT_CS           15
#define PIN_TFT_DC           16
#define PIN_TFT_BACKLIGHT    -1    // Set to a real pin if the panel has BL control
#define PIN_TFT_RST          -1    // -1 = tied to board reset

#define PIN_TOUCH_CS         22
#define PIN_TOUCH_IRQ        21

/* ----------------------------------------------------------------------
   WHITE LED ILLUMINATION (x4) — driven via MOSFET / transistor
   ----------------------------------------------------------------------
   Each LED must have its own channel so the optical block can be balanced.
   PWM uses the ESP32 LEDC hardware channels (Arduino core 3.x API).
   ---------------------------------------------------------------------- */
#define PIN_LED1             47
#define PIN_LED2             48
#define PIN_LED3             45
#define PIN_LED4             6

/* ----------------------------------------------------------------------
   TACTILE BUTTONS (x3) — wired GPIO -> button -> GND, INPUT_PULLUP
   ---------------------------------------------------------------------- */
#define PIN_BUTTON_1         1     // Short press = action, long press = menu
#define PIN_BUTTON_2         2
#define PIN_BUTTON_3         3

/* ----------------------------------------------------------------------
   BATTERY MONITOR — 7.4V 2S Li-ion pack, 8.4V when full
   ----------------------------------------------------------------------
   Divider:  R1 = 100k (battery+ -> ADC), R2 = 22k (ADC -> GND)
             Vadc = Vbat * 22 / (100 + 22) = Vbat * 0.1803
             8.4V -> 1.51V   (well inside the 3.3V ADC range)
   Change these to your actual resistor values after measuring them.
   ---------------------------------------------------------------------- */
#define PIN_VBAT_SENSE       4
#define VBAT_DIVIDER_R1      100000.0
#define VBAT_DIVIDER_R2      22000.0
#define VBAT_CAL_OFFSET      0.0   // Add measured correction in volts

/* ----------------------------------------------------------------------
   POWER-RAIL MONITORS — 12V / 5V / 3V3 dividers (optional, verify!)
   ----------------------------------------------------------------------
   These require dedicated divider networks. If you have NOT built these
   dividers yet, leave the pins at -1 and the diagnostic will report them as
   "not wired" instead of reading garbage.
   ---------------------------------------------------------------------- */
#define PIN_12V_SENSE        -1
#define PIN_5V_SENSE         -1
#define PIN_3V3_SENSE        -1

/* ----------------------------------------------------------------------
   STATUS LED (onboard WS2812 / SK-6812 on many ESP32-S3 dev boards)
   ---------------------------------------------------------------------- */
#define PIN_STATUS_RGB       -1    // -1 = not present / not used

#endif /* RENALYTIX_PINS_H */
