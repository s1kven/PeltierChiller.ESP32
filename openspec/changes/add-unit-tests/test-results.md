# Test results

22 December 2026, on a Mac with Apple Clang 21 and PlatformIO 6.2.0. No ESP32 was connected, and
nothing was checked on a real board. The tests have not been run on Linux.

## Unit tests

`pio test -e native`: 85 tests, 84 passed and 1 skipped, in about 9 seconds. The skipped test
(`updateAndApply_invalidConfiguration`) waits for the fix of #16.
The tests also found #17 and #18.

| Check | Result |
|---|---|
| `pio test` without an environment, and with the ESP32 environment | all tests skipped, nothing uploaded |
| Tests of every group in reverse order | same results |
| Test that reads freed memory | the run stops and shows the line |

## Planted mistakes

Each mistake was made in a copy of `src/`, one at a time. All 12 were noticed.

| Mistake | Failed tests |
|---|---|
| PID: sign of the error | 11 |
| PID: no upper integral limit | 3 |
| PID: derivative without `Dt` | 1 |
| Potentiometer: no upper limit | 2 |
| Chiller stays on when the PC turns off | 3 |
| PC starts before the target temperature is reached | 2 |
| Load curve: wrong slope | 6 |
| `SetToMaxWhenChillerLoad`: at the limit instead of above | 3 |
| Fan runs below the first point | the run stopped with a memory error |
| Dew point: wrong humidity | 3 |
| Average of several sensors is not divided | 25 |
| JSON size of `Pins` too small | 5, and the lost key `/Pins/PcVoltage` was shown |

## Firmware size

| | Before | After |
|---|---|---|
| RAM | 47712 bytes | 47712 bytes |
| Flash | 940173 bytes (71.7 %) | 941805 bytes (71.9 %) |

The build has no new warnings from `src/`.

## Simulator

Scenarios 21 and 22 of `simulation/scenarios.md` in one run with `wokwi-cli`: pass. Types 53 and 54
were answered with `Success` true, and the status messages continued with the same six sensors and
temperatures. As known from #11, the potentiometer was at 130 and the fan at full speed for a short
time after the new configuration was applied.

## To check on a board

- Start with a valid configuration: status messages arrive and the chiller follows the PC.
- Apply a temporary configuration and return to the main one, several times: no restart.
- Run for at least 30 minutes with repeated requests: no restart.
