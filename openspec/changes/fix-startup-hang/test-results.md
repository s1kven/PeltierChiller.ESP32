# Test results

## Unit tests and build

28 December 2026, on macOS.

| Check | Before | After |
|---|---|---|
| `pio test -e native` | 84 passed, 1 skipped | 84 passed, 1 skipped |
| `pio run`, flash | 942305 bytes (71.9 %) | 942309 bytes (71.9 %) |
| `pio run`, RAM | 47712 bytes (14.6 %) | 47712 bytes (14.6 %) |

The unit tests do not cover `main.cpp`, so they do not check this fix.

## Simulator

28 December 2026, with `wokwi-cli` 0.29.1 and the fixed firmware.

| `cpuFrequency` | Result | Measured |
|---|---|---|
| 4 | pass, 1 run | `ResponseType` 100 with `Success` true, then types 1 and 2. All sensors were found |
| 6 | **not run** | the simulator minutes of the free plan were used up |
| default | **not run** | same reason, so requests were not checked either |

The old firmware was not run again for comparison. That it hangs every time at 4 and 6 MHz comes
from issue #9.

## Board

Not checked yet.
