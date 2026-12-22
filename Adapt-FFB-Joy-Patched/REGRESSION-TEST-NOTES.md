# v4 regression-isolation test

This is a diagnostic rollback based on v3, not a feature-complete release.

## Why this build exists

The user's reported force ramp / effect-gain overshoot started after v3. Two behaviors were newly added in v3 and have not yet been verified physically:

1. Sending F3 `0x2E` (Enable Actuators) for USB Device Control report 0x01. The wheel-specific protocol notes in adapt-ffb-joy discussion #54 state that F3 `0x1D` Reset already enables actuators. The host sequence may send Reset followed by Enable, so the new Enable command is redundant and is the first behavior to isolate.
2. Mapping USB periodic phase to F1 attribute 0x04. This phase mapping was a hypothesis, not hardware-confirmed. This test retains the wheel's known F0 default X-offset and sends no F1 phase update.

## What is retained

- PR #67 and the user's existing pedal-axis modifications from the v3 project tree.
- F1 packet/checksum implementation.
- Device master gain conversion (confirmed by the user).
- Periodic magnitude/effect-gain scaling and period/Y-offset handling (magnitude confirmed by the user).
- Existing Reset (F3 1D) and Stop All (F3 6A) behavior.

## What is rolled back for diagnosis

- No F3 Enable (2E), Disable (3F), Pause (48), or Continue (59) messages.
- No F1 periodic phase (attribute 0x04) messages; retain F0's `00 40` default.

The reason Reset remains is that the wheel-specific discussion documents Reset as also enabling actuators. The reason the other F3 commands are omitted is to reduce variables during regression isolation.

## Build and test

On CachyOS, from this project directory:

```bash
sudo pacman -S avr-gcc avr-libc
make clean
make
```

Check the output HEX before flashing. This archive does not flash automatically.

For serial logging, during one Play cycle expect the USB log may still show `0C 01` / `Enable Actuators`, but this build should emit **no** corresponding `Midi: F3 2E`. Likewise it should emit no `F1 .. 04 ..` phase update. It should still emit the normal F1 amplitude/period/offset and device-gain messages.

If the force ramp/overshoot disappears, we can reintroduce the two v3 features separately to identify which one caused it. If it remains, the next investigation is the F0 waveform envelope / initial full-scale amplitude and ordering of Set Effect / Set Periodic / Start.

This is a diagnostic build. Use low master gain initially and keep hands clear of pinch points.
