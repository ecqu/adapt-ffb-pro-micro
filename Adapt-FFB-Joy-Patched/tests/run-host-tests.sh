#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
# AVR uses byte alignment for these packed MIDI payload structures; match it
# in the host harness so field offsets and payload sizes mirror the target.
cc -std=c99 -Wall -Wextra -Werror -fpack-struct=1 \
  -Itests/stubs -I. \
  tests/test_wheel_phase_control.c -o /tmp/adapt-ffb-wheel-tests
/tmp/adapt-ffb-wheel-tests
rm -f /tmp/adapt-ffb-wheel-tests
