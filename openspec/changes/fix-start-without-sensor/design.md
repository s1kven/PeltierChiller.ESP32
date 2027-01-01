# Design

## Context

See `proposal.md` for the problem. What the device does today, measured with the unit test board and
the values of the example configuration, not on a real board:

| Situation while cooling before the PC start | Today |
|---|---|
| Cold circuit sensor lost for 1 hour | potentiometer 130 (maximum), chiller on, PC off |
| Button pressed again | nothing changes |
| Sensor back | cools on, starts the PC at the target |
| PC turned on in another way, for example over the network, then sensor back | the device passes the old press on to the **running** PC, which can shut it down |

`areSensorsMeasured()` from #12 and #11 already says whether a needed measurement is missing. The
state starting does not look at it for the cooling power.

## Goals / Non-Goals

**Goals:**

- The device leaves the state starting by itself when a sensor is lost.
- No new configuration option, no new state.

**Non-Goals:**

- A message about the lost sensor. The temperature in the status message already shows it.

## Decisions

### Turn the chiller off and cancel the start

| Option while the measurement is missing | Condensation and frost | Sensor is back |
|---|---|---|
| Full power, as today | **Unsafe**, no limit | goes on |
| Minimum cooling, as in #11 | **Not known to be safe.** The Peltier modules still cool, without heat from the PC, without a measurement and without a time limit. How cold the water gets depends on `MinPotentiometerValue` and the power supply | goes on at full power and starts the PC, perhaps hours later |
| Turn the chiller off, keep the press | Safe | **chiller and PC turn on by themselves**, perhaps while somebody has the hands in the case to fix the sensor |
| **Turn the chiller off and cancel the start** | Safe | stays off until the user presses the button |

#11 uses the minimum because the PC is on there: without pumps and fans it would lose its cooling.
Here the PC is off, so nothing needs cooling and that reason does not apply. Off is the only cooling
power that is safe without a measurement.

It also ends the state starting, so the device follows the PC voltage again, and the old press can
no longer reach a PC that was turned on in another way.

The price: after a longer loss, for example a loose connector, the PC does not start, and the user
has to press the button again. With minimum cooling it would start later by itself.

### Wait for `ComputePidDelay` plus two sensor readings

The waiting time starts with the press and again with every successful measurement. #11 uses
`ComputePidDelay` alone. That is not enough here, because a wrong decision now costs the start and
not only a few seconds of cooling power:

- A DS18B20 has its first measurement at the second reading. With `TemperatureSensorsRequestDelay`
  4000 this is after 8 seconds, so with `ComputePidDelay` alone (5 seconds) a press right after
  power-on would always be cancelled.
- If `ComputePidDelay` is shorter than `TemperatureSensorsRequestDelay`, one failed reading would
  cancel the start.

With the example values the time is 5 + 2 * 2 = 9 seconds, which allows four failed readings in a
row. The device cools at full power during this time. An estimate, not a measurement: 200 W of
cooling power change 1 litre of water by about 0.4 °C in 9 seconds.

### Set the potentiometer when the start is cancelled

The device writes `MinPotentiometerValue` once when it cancels. After that the rule of #11 applies in
the off state. Without this write, the potentiometer would stay at its maximum for up to another
`ComputePidDelay`, also if the PC is turned on in this time.

### Pressing the button again does not cancel

Recommendation: leave it out. The reason for it in the issue was that nothing else ended this state,
and now it ends by itself. It would also be a new function for the normal case with working sensors,
where a second press today only changes how long `PowerSignal` is held. That needs its own decision,
and its code would overlap with #13. If the user wants it, it is a separate task.

### Where the code goes

About 12 lines in the state starting of `ChillerService::handleChillerState()`, and one new field for
the time of the last measurement. `manageChillerLoad()` does not change. A trial in a copy of the
project passed all other unit tests; only the four tests named in `proposal.md` failed.

## Risks / Trade-offs

- **A flaky sensor can cancel the start while nobody is watching.** → Only after at least 9 seconds
  without any successful reading. The PC stays off, which is safe.
- **Very short delays.** DS18B20 and BME280 are not read more than once per second. If
  `ComputePidDelay` and `TemperatureSensorsRequestDelay` are both far below one second, a press right
  after power-on can be cancelled. → The user presses again. The example values are not affected.
- **Pumps and fans stop together with the Peltier modules.** → As today when the PC turns off.
- **A sensor that reports a wrong but possible temperature** is not recognised, for example an NTC
  with a broken wire. → As today, see `proposal.md`.
- **The unit tests replace sensors and relays.** → Board checklist in the pull request.
