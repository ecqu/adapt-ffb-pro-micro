# What is changed here #

Applied PR 67 from original repo.
Improve wheel, add FFB effects to wheel, tested on Linux only.
FFP is configured 4 axis no shift.

# What is Adapt-FFB-Joy #

Adapt-FFB-Joy is an AVR microcontroller based device that looks like a joystick with advanced force feedback features in a Windows machine without need for installing any device drivers to PC.

This project contains the software for the AVR microcontroller as well as basic instructions for [building the hardware](https://github.com/tloimu/adapt-ffb-joy/blob/wiki/HowToBuild.md).

Currently, it allows connecting a Microsoft Sidewinder Force Feedback Pro (FFP) joystick (with a game port connector) to various MS Windows versions as a standard **USB joystick with force feedback** and **no need to install any device drivers**. The adapter also allows to solder a few additional trim pots to work e.g. as elevator trims, aileron trims and rudder pedals in your favorite simulator game.

For more information, see [Adapt-ffb-joy Wiki](https://github.com/tloimu/adapt-ffb-joy/blob/wiki/README.md)

The firmware software project is configured to compile for ATmega32U4 with WinAVR-20100110 or newer version.

## Firmware Version History ##
[v0.5.0beta1](https://github.com/tloimu/adapt-ffb-joy/releases/tag/0.5.0beta1) - Upgrades to FFP Force Feedback capability for wider compatibility with games 11/2023; currently in beta

v0.4.0 (=r74 on original Google Code site) - Allows for future support for the Sidewinder FF Wheel and changes the USB debug protocol. Not released here, but code used for many other forks.

[v0.3.0 (=r54)](https://github.com/tloimu/adapt-ffb-joy/blob/master/downloads/adaptffbjoy-0.3.0(r54).hex) - Released _r54 hex


## Follow-up revision

This revision builds on the previously tested periodic magnitude and device-gain patch. It adds periodic phase (F1 attribute `0x04`, signed 14-bit X-offset) and the SideWinder Wheel's documented F3 device-control commands for enable, disable, stop-all, reset, pause and continue. See `FFB-WHEEL-PERIODIC-GAIN-PATCH.md` for the conversion and status.

Phase is a protocol-derived implementation and still needs physical verification. The patch does not yet implement force direction or the constant/ramp/conditional effects.


## Host-side regression test

The phase conversion, F0 pre-upload storage, F1 live phase update and six wheel F3 device-control byte mappings can be checked without hardware:

```bash
./tests/run-host-tests.sh
```

This host test is not a substitute for building the complete AVR firmware or verifying the phase effect on the physical wheel.

## Follow-up patch: wheel envelopes

`FfbwheelSetEnvelope()` is now implemented for periodic/ramp effects and the wheel's documented constant-force envelope fields. Attack/fade levels are scaled by per-effect gain, finite attack/fade times are normalized into the wheel's documented 0..1000 envelope coordinate, endpoint updates preserve `x1 < x2`, and a later effect-duration change recalculates the coordinates.

The exact physical time unit of the wheel's 0..1000 envelope coordinate is not specified in the reverse-engineered notes, so the millisecond-to-coordinate mapping is provisional and needs physical verification. The constant-force envelope fields are implemented, but the separate constant-force effect magnitude/direction handler remains unfinished.

