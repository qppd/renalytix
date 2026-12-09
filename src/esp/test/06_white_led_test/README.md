# Test 06 — Four White LEDs (PWM)

Independently drives 4 white LEDs over LEDC PWM. **The LEDs must be MOSFET/transistor-driven, not connected straight to GPIO.**

## Wiring
Each LED anode→5V→cathode→N-MOSFET drain; source→GND; gate→10k→GPIO47/48/45/6. Add a 100nF gate-source cap.

## Serial commands
`all ON <0-255>`, `all OFF`, `led <1-4> <0-255>`, `seq`, `sim`, `status`.

## Pass
Each LED lights and follows brightness/sequence/simultaneous commands.
