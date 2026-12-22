# SideWinder Wheel periodic-effect and gain patch

This source patch is based on the uploaded `adapt-ffb-joy` tree. It preserves the existing `pr-67` history and the local changes already present in `Descriptors.h`, `Joystick.c`, and `debug.h` (including the separate accelerator/brake axes and debug USB serial configuration).

## What changed

### F1 MIDI parameter packets

`FfbwheelSendModify()` now builds the wheel's six-byte F1 packet explicitly rather than relying on the compiler's struct layout. It splits the 14-bit value into two 7-bit MIDI bytes and calculates the checksum and the wheel's checksum-dependent `0x40` attribute flag.

### Device master gain

`FfbwheelModifyDeviceGain()` now translates the USB PID gain (0..255) to the wheel's master-gain range (0..127) and sends it as F1, effect ID 0, address 0.

### Periodic effects

`FfbwheelSetPeriodic()` now applies:

- **Magnitude:** scales the USB 8-bit magnitude by the Set Effect gain, then maps it to the wheel's 7-bit amplitude.
- **Offset:** maps the USB signed offset (-128..127) to the wheel's Y-offset range (0..125).
- **Period:** maps the USB period to the wheel's documented 0..1000 range. USB period 0 uses the wheel's existing F0 default of 500 ms; values above 1000 are clamped.
- **Live effect-gain changes:** a later Set Effect report recalculates and updates an already-loaded periodic waveform's amplitude.

The F0 SysEx image stores two 7-bit period bytes, whereas F1 updates take a numeric period. The patch keeps a separate period cache to avoid confusing those two representations.

## Not implemented yet

This is the first wheel-FB implementation pass, not a complete PID port.

- Periodic **phase** is implemented in the follow-up revision below using F1 attribute `0x04`; its physical effect still needs verification on the wheel.
- Constant force and ramp-force parameter handlers remain unimplemented.
- Envelope and conditional effect parameter handlers were unimplemented in this initial patch. The envelope handler is added by the follow-up `FFB-WHEEL-ENVELOPE-PATCH.md`; conditional effects remain unimplemented.
- The existing duration handling has not been reworked in this pass.

The user's `fftest` run reported `EINVAL` when uploading Spring and Damper. That is a separate capability/driver result; this patch does not change it.

## Build on CachyOS / Arch Linux

Install the AVR toolchain if it is not already present:

```bash
sudo pacman -S avr-gcc avr-libc avrdude
```

Then, from this project directory:

```bash
make clean
make
```

The makefile remains configured for its existing ATmega32U4 / Teensy 2 target. No programmer command is run automatically. Check the target board, bootloader/programmer settings and output HEX before flashing.

## First hardware verification

Keep the wheel securely held, clear pinch points, and begin with low gain. Close other force-feedback applications. Start the USB serial debug monitor and then start a single periodic effect.

Expected serial behavior:

- A Device Gain report of `0xBF` (75%) should produce `F1 30 40 00 5F 00`.
- Device gain 0 should produce `F1 0F 00 00 00 00`.
- A periodic report for effect 2 with magnitude 115, Set Effect gain 255, offset 0 and period 500 ms should produce an amplitude update `F1 4D 47 02 39 00`. The default 500 ms period is already encoded in the F0 creation message, so no period F1 update is needed in that case.
- Changing that running effect's Set Effect gain to 128 should produce `F1 69 47 02 1D 00`.
- Changing its period to 750 ms should produce `F1 10 4A 02 6E 05`.

These are packet-level checks, not a claim that the wheel has been physically tested with this build. Confirm actual force changes at low settings first.

## Validation performed for this patch

- The first-pass implementation was previously compiled to an AVR ATmega32U4 object using Clang's AVR target.
- Host-side regression tests in `tests/run-host-tests.sh` pass for the new phase conversion, F0 pre-upload storage, F1 live phase update, and all six F3 device-control commands.
- A complete firmware image and physical phase/device-control test have **not** been produced/performed in this environment. Build the full project with the AVR GCC toolchain on the target machine before flashing.

## Hardware power warning

The upstream wheel-development notes warn about back-powering the adapter when the wheel is powered before the adapter has USB power. Follow the documented order: USB to adapter first; then wheel 12 V and wait for wheel initialization; then connect the gameport plug. When shutting down, remove wheel 12 V before USB. See the upstream [wheel development discussion](https://github.com/tloimu/adapt-ffb-joy/discussions/54).


## Follow-up patch: phase and device controls

This revision adds the periodic phase mapping and the remaining wheel F3 device-control commands.

### Periodic phase

The SideWinder Wheel wiki documents F1 attribute `0x04` as the signed 14-bit periodic X-offset. The USB PID phase field is an 8-bit value representing one complete revolution. This patch maps it linearly into signed 14-bit space using the wheel's documented F0 default bytes `00 40` as phase zero:

- USB phase `0` -> signed-14 value `-8192` -> F0 bytes `00 40`
- USB phase `64` -> signed-14 value `-4096`
- USB phase `128` -> signed-14 value `0`
- USB phase `192` -> signed-14 value `4096`
- USB phase `255` -> signed-14 value `8128`

The F1 numeric value and the F0 packed two-byte representation are deliberately handled separately. Phase is cached in `share_data[5..6]` so repeated reports do not send redundant updates. Physical phase behavior has not yet been verified on the user's wheel.

### Device controls

The wheel's documented F3 commands are now mapped for all six USB PID device-control operations: actuator enable, actuator disable, stop all, reset, pause and continue.

### Testing status

- Confirmed by the user: device master gain and periodic magnitude affect physical wheel output.
- Confirmed by serial trace: periodic period and Y-offset updates are emitted as F1 messages.
- Added here but still requiring physical test: periodic phase and the additional F3 device-control operations.
- Still not implemented after the initial periodic/gain patch: constant force, ramp force, conditional effects, and mapping of effect direction. Envelope support is added by the follow-up `FFB-WHEEL-ENVELOPE-PATCH.md`.
