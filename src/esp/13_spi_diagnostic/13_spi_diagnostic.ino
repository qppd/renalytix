/* ==========================================================================
   Renalytix TEST 13 — SPI Diagnostic
   --------------------------------------------------------------------------
   Purpose : Verify the SPI bus is initialized, drive the clock / data lines,
             and check that the MicroSD module (and any other SPI peripherals)
             respond on their configured chip-select pins.

   Board   : "ESP32S3 Dev Module"
   Wiring  : SCK -> GPIO12, MISO -> GPIO13, MOSI -> GPIO11,
             SD_CS -> GPIO10, TFT_CS -> GPIO15
   Library : SPI (built-in)

   Expected behaviour:
     - SPI bus initialises
     - SD card responds to an IDENT (CMD0) command when CS is pulsed low
     - If no card is present, the MISO line stays HIGH (bus idle)
     - Report any invalid chip-select / floating-line conditions
   ========================================================================== */

#include <SPI.h>

/* ----------------------- configuration ----------------------- */
static const uint32_t SERIAL_BAUD = 115200;
static const uint8_t  SPI_SCK     = 12;
static const uint8_t  SPI_MISO    = 13;
static const uint8_t  SPI_MOSI    = 11;
static const uint8_t  SD_CS       = 10;
static const uint8_t  TFT_CS      = 15;

static const uint32_t SPI_CLOCK_HZ = 100000;  // slow clock for diagnostics

/* ----------------------- helpers ----------------------- */
static void pulseCS(uint8_t cs) {
  digitalWrite(cs, HIGH);
  delayMicroseconds(10);
  digitalWrite(cs, LOW);
  delay(5);
  digitalWrite(cs, HIGH);
}

void setup() {
  Serial.begin(SERIAL_BAUD);
  while (!Serial) delay(10);

  Serial.println();
  Serial.println("==============================================");
  Serial.println(" Renalytix — TEST 13: SPI DIAGNOSTIC");
  Serial.println("==============================================");

  pinMode(SD_CS, OUTPUT);
  pinMode(TFT_CS, OUTPUT);
  digitalWrite(SD_CS, HIGH);
  digitalWrite(TFT_CS, HIGH);

  SPI.begin(SPI_SCK, SPI_MISO, SPI_MOSI);
  SPI.beginTransaction(SPISettings(SPI_CLOCK_HZ, MSBFIRST, SPI_MODE0));

  Serial.println("SPI bus initialized.");
  Serial.printf("MISO idle level: %d  (HIGH = no active SPI device, LOW = device driving)\n",
                 digitalRead(SPI_MISO));

  /* 1. SD card check — pulse CS and look at MISO during a clock burst */
  Serial.println("--- SD card check ---");
  digitalWrite(SD_CS, HIGH);
  delayMicroseconds(2000);  // >64 SCK idle for SD

  /* Send CMD0 (go idle) via raw SPI to see if the card responds */
  const uint8_t CMD0 = 0x01;  // CMD1 GO_IDLE_STATE
  for (uint8_t i = 0; i < 8; i++) SPI.transfer(0xFF);  // idle clocks
  digitalWrite(SD_CS, LOW);
  SPI.transfer(0xFF);                 // start byte
  SPI.transfer(CMD0);                 // command
  SPI.transfer(0x00); SPI.transfer(0x00);
  SPI.transfer(0xFF);                 // CRC (ignored)
  uint8_t rsp = 0;
  for (uint8_t i = 0; i < 16; i++) {  // up to 74 clocks to wait for response
    rsp = SPI.transfer(0xFF);
    if (rsp != 0xFF) break;
  }
  digitalWrite(SD_CS, HIGH);
  SPI.endTransaction();

  Serial.printf("CMD0 response byte: 0x%02X\n", rsp);
  if (rsp == 0x01) {
    Serial.println("SD card is in IDLE state -> present and responsive.");
  } else if (rsp == 0x00) {
    Serial.println("MISO stuck LOW -> CS wiring / MISO connection fault.");
  } else {
    Serial.println("No valid SD response -> card missing or bus fault.");
  }

  /* 2. TFT CS check */
  Serial.println("--- TFT check ---");
  pulseCS(TFT_CS);
  Serial.printf("Pulsed TFT_CS. MISO after pulse: %d (expect HIGH if TFT CS is not driving the bus)\n",
                digitalRead(SPI_MISO));
  pulseCS(SD_CS);

  Serial.println("SPI DIAGNOSTIC INITIALIZED. Use 'rescan' to re-run.");
}

void loop() {
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    if (cmd.equalsIgnoreCase("rescan")) {
      setup();  // re-run init (harmless)
    } else if (cmd.equalsIgnoreCase("idle")) {
      /* Sample MISO with all CS high — should read HIGH */
      Serial.printf("MISO idle: %d\n", digitalRead(SPI_MISO));
    } else if (cmd.length()) {
      Serial.println("Commands: rescan | idle");
    }
  }
  delay(50);
}