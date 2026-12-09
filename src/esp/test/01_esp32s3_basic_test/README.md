# Test 01 — ESP32-S3 Basic Bring-Up

Boots the board, confirms USB-CDC serial at 115200, reports chip identity, MAC, heap, uptime, reset reason, and does a GPIO write/read loopback on GPIO1.

## Wiring
None required (onboard LED). Optional: LED from GPIO1 to GND to see it blink.

## Board menu
ESP32S3 Dev Module · USB CDC On Boot = Enabled · 16 MB · OPI PSRAM

## Expected output
```
[2/5] Model ESP32-S3 ...
[4/5] GPIO TEST: OK
[5/5] SYSTEM STATUS: NORMAL
UPTIME=5s HEAP=... CPU=240MHz STATUS=NORMAL
```

## Pass / fail
Pass = all 5 sections OK + NORMAL. Fail = no serial (check CDC/port), GPIO readback mismatch, or BROWNOUT reset reason.
