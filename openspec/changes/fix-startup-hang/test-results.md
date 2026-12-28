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

Not run yet.

## Board

Not checked yet.
