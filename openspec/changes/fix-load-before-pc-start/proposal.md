# Proposal

## Why

While the device cools at full power before the PC start, fans with `SetToMaxWhenChillerLoad` can
stay at their load curve instead of running at 100 % (GitHub issue #35). The potentiometer is set to
its maximum, but the chiller load keeps the value of the last calculation, or 0 if there was none.

This also happens long after power-on, which the issue does not say. With the cold circuit only
0.2 °C above its target, the fan stays at 35 % whenever the button is pressed.

## What Changes

- The chiller load always belongs to the potentiometer value that was set last. While the
  potentiometer is at its maximum before the PC start, the load is 100 %.
- With `SetToMaxWhenChillerLoad` 60, the fan then runs at 100 % at the latest `ComputePidDelay` +
  `UpdatePwmDelay` after the press, which is 6 seconds with the example configuration.
- `SetToMaxWhenChillerLoad` -1 still turns this off.

What stays the same:

- When and how the potentiometer is set, before and after the PC start.
- The calculation right after the press has been passed on to the PC. It now gets a test and a
  scenario, because the fans depend on it.

**Side effect, also with `StartupPcAfterFeatTargetTemperature` turned off:** the potentiometer is
sometimes at its maximum for a moment while a press is passed on. Fans can now run at 100 % for that
moment too, about 1 second after a short press.

Out of scope:

- Fans when a sensor is lost (#27).
- The cooling power before the PC start.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `chiller-control`: the chiller load is set together with every potentiometer value.

## Impact

- **Changed files:** one line in `src/Services/ChillerService.cpp`, and tests in
  `test/test_chiller/test_chiller.cpp` and `test/test_pwm/test_pwm.cpp`.
- **Not changed:** the serial protocol, the configuration format, tasks, mutexes, `README.md`.
- **Depends on** the fix for #11 (pull request 26). The change `fix-control-start-values` has to be
  archived first, because both change the requirement "Chiller load". The code is written after #34,
  which changes the same file.
