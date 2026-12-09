# Test 11 — Power Supply Diagnostics

Reports 12 V input and 5 V rail health through their dividers; the 3.3 V rail is not independently measurable and is reported as such.

## Wiring
12 V → 100k/33k → GPIO1; 5 V → 100k/22k → GPIO2; 100nF per node. Set `V12_PIN`/`V5_PIN` to -1 in the sketch if the dividers are not installed — the test then reports NOT WIRED instead of noise.

## Expected output
```
12V input  : 12.0 V -> OK
5V  regulated: 5.0 V -> OK
3.3V rail  : NOT INDEPENDENTLY MEASURABLE
```

## Pass
Rails within ±10 %.
