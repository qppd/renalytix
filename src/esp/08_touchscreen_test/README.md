# Test 08 — TFT Touchscreen (UNVERIFIED CONTROLLER)

!! The panel's controller is not yet identified. This sketch is a best-effort **ILI9341 + XPT2046 (resistive)** starting point. Do not trust results until you confirm the real controller.

## Identify your panel
Read the silkscreen; power it and run Test 12 (I2C) + Test 13 (SPI). Capacitive panels (FT6236/CST816/GT911) appear on the I2C bus, not on an SPI touch CS — a different driver is required.

## Wiring
TFT_CS=15, DC=16, RST=17, TOUCH_CS=22 (update for your board).

## Libraries
Adafruit ILI9341 + Adafruit GFX + XPT2046_Touchscreen.

## Serial commands
`colors`, `touch`, `nav`, `status`.

## Pass
Colour bars correct + orientation; touch coordinates track the finger; `nav` buttons respond. **If the controller differs, rewrite the display/touch includes before signing off.**
