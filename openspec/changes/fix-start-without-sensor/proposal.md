# Proposal

## Why

With `StartupPcAfterFeatTargetTemperature` turned on, the device cools at full power until the cold
circuit has reached its target, and then starts the PC. If a sensor it needs is lost during this
time, the PC correctly stays off, but the cooling stays at its maximum with no time limit (GitHub
issue #28). The PC gives off no heat then, so the water can fall below the dew point or freeze.

## What Changes

- When a needed sensor has no measurement for too long while the device cools before the PC start,
  the device **cancels the start**: it sets the potentiometer to `MinPotentiometerValue`, turns the
  chiller off and forgets the button press. The PC stays off.
- "Too long" is `ComputePidDelay` plus two `TemperatureSensorsRequestDelay`, which is 9 seconds with
  the example configuration. If the sensor is measured again before that, nothing changes: the
  device goes on cooling at full power and starts the PC at the target temperature.
- After a cancelled start, nothing turns on by itself when the sensor is back. The user presses the
  power button again.
- Cooling before the PC start with all sensors connected does not change.

**This changes a scenario that was added for #12.** There, a press with a disconnected sensor turns
the chiller on and waits without a limit until the sensor is connected. Now this wait ends after the
same time. The decision that the PC stays off while a needed sensor is not connected stays.

`design.md` compares this with minimum cooling, the rule from #11.

Out of scope:

- Pressing the power button again to cancel the start. The device now leaves this state by itself,
  see `design.md`.
- A time limit for cooling when all sensors work.
- An NTC with a broken wire. It looks like a low temperature and is not recognised as missing.
- `StartupPcAfterFeatTargetTemperature` turned off. The press is then passed on at once, and #11
  covers a lost sensor after that.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `chiller-control`: the start of the PC is cancelled when a measurement is missing for too long.

## Impact

- **Changed files:** `src/Services/ChillerService.h` and `.cpp`, `test/test_chiller/test_chiller.cpp`,
  one sentence in `README.md`, and the state table in `openspec/specs/chiller-control/spec.md`.
- **Changed tests:** four tests of #12 expect that the chiller stays on while a sensor is not
  connected.
- **Not changed:** the serial protocol, the configuration format, tasks, mutexes.
- **Depends on** the fixes for #11 (pull request 26) and #12 (pull request 20), and is written after
  the fix for #13, which changes the same file. The change `fix-control-start-values` has to be
  archived first, because this one uses its definition of a missing measurement.
