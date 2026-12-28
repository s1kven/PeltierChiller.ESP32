# Proposal

## Why

With `StartupPcAfterFeatTargetTemperature` turned on, a button press first starts the cooling and is
passed on to the PC when the cold circuit has reached its target. If the PC is turned on in another
way during this time, for example over the network, the device does not notice it and later presses
the power button of the running PC. This can shut the PC down or put it to sleep (GitHub issue #34).

## What Changes

While the device cools before the PC start and has not passed the press on yet:

- It does not start to pass the press on while the PC voltage is above `VoltmeterThreshold`.
- When the voltage has been above the threshold for **1 second** without a break, the device forgets
  the press and changes to the running state. The chiller stays on.
- A shorter disturbance changes nothing: the device goes on cooling and starts the PC at the target
  temperature.
- If the PC turns off again after the press was forgotten, the chiller turns off too, as always in
  the running state. The PC is not started. The user presses the button again.

What stays the same:

- A press that is already being passed on is finished. In a normal start the PC voltage rises during
  this time.
- A press while the PC is on is passed on at once. This includes a press that starts while the PC is
  off, if the PC is on when the button is released.
- `StartupPcAfterFeatTargetTemperature` turned off. The problem does not exist there, because the
  press does not wait: it is passed on in the next round of the control, normally after 10 ms.

Out of scope:

- Pressing the button again to cancel the start.
- The cooling power and chiller load while the device cools before the start (#35).

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `chiller-control`: a press that waits for the target temperature is forgotten when the PC is
  turned on in another way.

## Impact

- **Changed files:** `src/Services/ChillerService.h` and `.cpp` (only the state starting),
  `test/test_chiller/test_chiller.cpp`, one sentence in `README.md`, and the state table in
  `openspec/specs/chiller-control/spec.md`.
- **Not changed:** the serial protocol, the configuration format, tasks, mutexes.
- **Depends on** the fix for #28 (pull request 31). The change `fix-start-without-sensor` has to be
  archived first, because both change the requirement "Start the PC".
