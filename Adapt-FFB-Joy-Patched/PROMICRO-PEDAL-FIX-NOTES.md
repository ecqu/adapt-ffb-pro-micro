# Pro Micro pin and pedal direction changes

Based on the uploaded v6 source tree.

Changes:
- `3DPro.h`: maps `BUT1` from PB0 to PB6. `PD0` remains the INT0 clock input.
- `3DProasm.S` and `3DPro.c`: update the button/pinout comments. The assembly uses the `BUT1` macro in `QueryFFP`, so the macro remap also changes that test.
- `Joystick.c`: removes the inversion from the wheel brake Z-axis conversion while retaining its existing 6-bit-to-10-bit scaling.

The existing `PBPU` mask already enables PB6's pull-up. `DDB` already configures PB6 as an input. The PB1/PB2/PB3 button inputs and the PB4/PB5 force-feedback axis pins are unchanged.

Important:
- This patch assumes the Pro Micro wiring connects gameport pin 2 to both PD0 and PB6.
- It does not change `ffb-wheel.c`; that file implements the wheel force-feedback MIDI protocol, not pedal-axis conversion.
- The separate `outReportData->Throttle` test assignment remains unchanged and still duplicates the old inverted `sw_report[3]` value. It is not the wheel accelerator output (`Y`).
- Verify pedal direction and endpoints with `jstest-gtk` or `evtest` after flashing. No hardware test is claimed.
