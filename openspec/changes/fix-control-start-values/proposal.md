# Proposal

## Why

When a configuration is applied while the device runs, the cooling jumps to full power and then
stays too high, even if the cold circuit is at its target temperature. Fans can also go to full
speed (GitHub issue #11). The control calculates before the new sensors have been measured, and it
keeps old values from the previous configuration.

The same calculation with invalid temperatures also happens when a sensor is lost while the PC is
on. A lost room sensor then sets the cooling to full power for as long as it is missing, which can
cool the water below the dew point.

## What Changes

- After a configuration is applied, the cooling power control starts without old values.
- The device calculates the cooling power only from measured temperatures. After a configuration is
  applied, it calculates as soon as the sensors have been measured.
- While a measurement is missing, the potentiometer keeps its last value for `ComputePidDelay`
  milliseconds. After that it is set to `MinPotentiometerValue`, until the sensors are measured
  again.
- A normal start does not change: the first calculation takes place `ComputePidDelay` milliseconds
  after the device was switched on.

**More than the issue asks for:** the third point also applies when a sensor is lost during normal
running. The issue only describes the time after a configuration is applied. `design.md` explains
why both are solved with one rule.

Out of scope:

- The state starting. While the device cools before it starts the PC, the potentiometer stays at
  its maximum, also without a measurement.
- An NTC with a broken wire. It looks like a low temperature and is not recognised as missing.
- Fans and pumps when the hot circuit sensor is lost.
- Very short button presses (#13).

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `chiller-control`: start values of the cooling power control, cooling power without a
  measurement, and the chiller load in both cases.

## Impact

- **Changed files:** `src/Services/ChillerService.h` and `.cpp`, `test/test_chiller/test_chiller.cpp`,
  `test/Device.h` and `.cpp`.
- **Not changed:** the serial protocol, the configuration format, tasks, mutexes, `README.md`.
- **Depends on** the fix for #12 (pull request 20), which added the check for measured sensors.
