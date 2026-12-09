# Test 09 — Three Tactile Buttons

Debounced short/long press detection plus simultaneous-press reporting.

## Wiring
GPIO1/2/3 → button → GND, `INPUT_PULLUP` (button shorts GPIO to GND when pressed).

## Expected output
```
BTN1: SHORT PRESS
BTN2: LONG PRESS
SIMULTANEOUS: BTN1 BTN2
```

## Tuning
`DEBOUNCE_MS` (50) and `LONG_PRESS_MS` (1000) at the top.
