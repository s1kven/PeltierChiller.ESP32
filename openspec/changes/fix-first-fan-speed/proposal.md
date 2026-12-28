# Proposal

## Why

The first `RPM` value of each PWM device can be wrong after a start and each time a
configuration is applied: 40 edges in 2 seconds were reported as 0 RPM instead of 600
(GitHub issue #18). The device calculates the time since the previous report, but before the
first report that time has no start value. The spec does not say what the first report should
use.

## What Changes

- The first report after a configuration is applied uses the edges and the time since that
  configuration was applied. This includes the configuration that is read at startup.
- A report 0 ms after a configuration was applied contains 0 RPM. Without this rule the
  calculation divides by zero, and the result is not defined.
- All following reports stay the same.

Known limit: status messages keep their own rhythm when a configuration is applied, so the
first one can come after only a few milliseconds. Its `RPM` is then an average over a very
short time and can be inaccurate. The next value is normal.

Out of scope: smoothing the speed, and other changes to how edges are counted.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `pwm-control`: the requirement "Speed measurement" also describes the first report after a
  configuration is applied.

## Impact

- **Changed files:** `src/Models/PwmItem.cpp` and `test/test_pwm/test_pwm.cpp`.
- **Not changed:** the format of the pwms message, `Configuration.json` and `README.md`.
