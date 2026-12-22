# Adapt-FFB-Joy — v4 regression-isolation firmware

This project is a diagnostic rollback of the v3 wheel patch, intended to isolate a force-ramp / effect-gain regression reported after v3.

Read `REGRESSION-TEST-NOTES.md` before building or flashing.

The source keeps the verified wheel master-gain and periodic magnitude work, but disables the two unverified v3 additions: explicit F3 actuator-enable handling and periodic phase-to-F1 mapping.

Build on CachyOS with `avr-gcc` and `avr-libc` installed:

```bash
make clean
make
```

No firmware is flashed automatically.
