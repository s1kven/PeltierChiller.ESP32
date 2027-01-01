# Test results

## Before the fix

The 9 new tests were run with the old `PwmService`, and all 9 failed. The fan went to 0 % after the
hot circuit sensor was lost, and to 80 % after a configuration was applied while the first reading of
a sensor failed.

## After the fix

`pio test -e native`: 120 tests passed. 1 is skipped, because it waits for the fix of #16 (pull
request 22).

`pio run`: builds without new warnings from `src/`. RAM 47704 bytes (no change), flash 943137 bytes
(+160), compared with commit 85d3e13.

Each of these deliberate errors makes at least one test in `test_pwm` fail:

- no check for the hot circuit, no check for the room
- no waiting, waiting for 5 or 15 seconds, waiting without a configured sensor
- no full speed after waiting
- start with full speed, or with a ΔT of 0 °C
- time not restarted by a measurement, or not started when the configuration is applied

## Not checked

Nothing was run in the simulator or on a real board. The checklist is in the pull request.
