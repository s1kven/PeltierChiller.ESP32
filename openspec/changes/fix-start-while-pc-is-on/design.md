# Design

## Context

See `proposal.md` for the problem. What the device does today, measured with the unit test board and
not on a real board. The button was held for 300 ms:

| Situation | Today |
|---|---|
| PC turned on 10 s after the press, target reached 1 minute later | `PowerSignal` is HIGH for 310 ms, the PC is on |
| PC turned on and off again before the target | the chiller stays on, and the PC is started at the target |
| PC turned on before the button is released | the press is passed on at once, as for a running PC |
| Option turned off, PC turned on after the press | the press is passed on at once. The gap between press and `PowerSignal` is one round |
| One reading above the threshold in the off state | the chiller is on for one round (10 ms), as the spec says |

`_powerSignalTimer != _oldPowerSignalTimer` already says whether a press is being passed on. A round
is normally 10 ms, but about 120 ms when the sensors are read, so a number of rounds is not a time.

## Goals / Non-Goals

**Goals:**

- The old press never starts while the device can see that the PC is on.
- No new configuration option, no new state.

**Non-Goals:**

- Filtering the PC voltage in the other states.

## Decisions

### Two parts: hold the press at once, forget it after 1 second

| Rule | Short disturbance | Target reached right after the PC was turned on |
|---|---|---|
| Forget the press at the first reading above the threshold | **the start is lost** | safe |
| Forget it after some time, ignore the voltage until then | nothing happens | **the running PC gets the press** |
| **Hold the press at the first reading, forget it after some time** | nothing happens, or the start is later by the length of the disturbance | safe |

Because the press is held from the first reading on, the length of the waiting time does not affect
the safety. It only decides which disturbances the device survives.

### 1 second, as a constant

| Time | Assessment |
|---|---|
| `ButtonMinPressTime` (20 ms) | Shorter than one round with sensor readings. Two disturbed readings in a row would cancel the start |
| `ComputePidDelay` (5 s) | Works, but has nothing to do with the voltage, and is 0 when the key is missing |
| **1 second** | More than eight of the longest normal rounds. A relay or motor disturbs the voltage for much less time |

The time starts at the first reading above the threshold and starts again after every reading that is
not above it. The value 1 second is a choice, not a measurement: how long disturbances are on a real
board is not known.

### Follow the PC when it turns off again

After 1 second the device is in the running state, so the existing rule applies: the chiller turns
off with the PC. The alternative, keeping the press until the PC is off and then starting it, would
turn on a PC that somebody has just turned off. If the PC was on for less than 1 second, the press is
still there and the start goes on.

### Same result as with a lost sensor

#28 already has the scenario "PC was turned on in another way" for a sensor that is not connected.
Its result does not change: the chiller stays on and `PowerSignal` stays LOW. The device only gets
there after 1 second instead of 9 seconds. The cooling power then follows the rule of #11 for a
missing measurement.

### Only while the press waits

The rule does not apply when `StartupPcAfterFeatTargetTemperature` is off. The press is then never
old, and a press on a running PC is passed on at once as well.

### Where the code goes

About 15 lines in the state starting of `ChillerService::handleChillerState()`, a constant and two new
fields. `manageChillerLoad()` does not change, so #35 can change it afterwards. A trial in a copy of
the project passed all existing unit tests.

## Risks / Trade-offs

- **The target is reached in the moment between turning the PC on and the voltage rising above the
  threshold.** The press is then passed on, as in a normal start. → The device cannot see the PC
  earlier. This time is short compared with the cooling.
- **The voltage falls below the threshold for a moment in the first second, exactly when the target
  is reached.** The press is then passed on. → Needs both within 1 second.
- **A disturbance longer than 1 second**, for example a loose wire, cancels the start. → The PC stays
  off, which is safe, and the user presses again.
- **A PC that turns off and on again by itself during its first start** also turns the chiller off and
  on. → As today when the PC is turned on without the button.
- **The unit tests replace the voltage divider and the PC.** → Board checklist in the pull request.
