# Test 13 — SPI Diagnostic

Initializes the SPI bus, checks MISO idle level, pulses the SD and TFT CS, and sends an SD CMD1 (GO_IDLE) to confirm a card responds.

## Wiring
SCK=12, MISO=13, MOSI=11, SD_CS=10, TFT_CS=15.

## Expected output
```
SPI bus initialized.
MISO idle level: 1
CMD0 response byte: 0x01
SD card is in IDLE state -> present and responsive.
```

## Fail
`MISO stuck LOW` → CS/MISO wiring; `No valid SD response` → card missing or bus fault.

## Serial commands
`rescan`, `idle`.
