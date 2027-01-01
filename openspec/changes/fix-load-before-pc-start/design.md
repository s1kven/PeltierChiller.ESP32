# Design

## Context

See `proposal.md` for the problem. Measured with the unit test board, not on a real board.
`ComputePidDelay` is 5000, `UpdatePwmDelay` 1000, `SetToMaxWhenChillerLoad` 60, target 21 °C:

| Cold circuit | Press after power-on | Fan today | Fan with the fix |
|---|---|---|---|
| 25 °C | 1 s, 3 s | 35 % | 100 % |
| 25 °C | 6 s, 21 s, 24 s | 100 %, because the last calculation was already at the maximum | 100 % |
| 21.2 °C | 1 s, 3 s, 6 s, 21 s, 24 s | 35 % | 100 % |

## Goals / Non-Goals

**Goals:**

- The load can no longer differ from the potentiometer value.

**Non-Goals:**

- Changing when the potentiometer is set.

## Decisions

### Use `setChillerLoad()` in the state starting

`manageChillerLoad()` calls `setChillerLoad(_maxPotentiometerValue)` instead of
`setPotentiometerValue(...)`. This is the only changed line. After it, every write to the
potentiometer also sets the load.

### Do not set the maximum at once when the state starts

| | With the potentiometer, as today | **At once with the press** |
|---|---|---|
| Fan at 100 % after the press | at the latest after 5 + 1 seconds | at the latest after 1 second |
| Press when the target is already reached | nothing changes, except for the side effect in `proposal.md` | potentiometer at its maximum for up to 3.8 s and fan at 100 % for up to 3 s in the trial, at every start |
| Changes the cooling power | no | yes, the issue excludes that |

Recommendation: the first one. In the seconds until the potentiometer is at its maximum, the fans
follow the last calculated load, as at any other time.

### Keep writing the potentiometer in every round

In the state starting `_chillerLoadTimer` is not updated, so the potentiometer is written in every
round, 100 times per second. This stays:

- It is why the device calculates 10 ms after the press has been passed on. When the timer was
  updated in a trial, the maximum and the fan at 100 % stayed for up to 4.8 seconds while the PC was
  already on. The tests of #34 notice this when the PC was turned on in another way. This change adds
  a test for the normal start.
- One write takes about 0.3 ms of a 10 ms round (estimated for 100 kHz). Register 0 of an MCP4561,
  the example in `README.md`, is volatile, so writing does not wear it out.
- A write that was lost is repeated.

### Load after the press has been passed on

| Potentiometer before | Load until the next calculation |
|---|---|
| Was set to its maximum | 100 % for one round, then calculated. The fan follows at its next update |
| Was not set, because the start took less time than was left until the next calculation | the last calculated value, or 0 before the first calculation. The calculation is due as usual |
| At its maximum, and a sensor is lost at this moment | 100 % for `ComputePidDelay`, then the load of `MinPotentiometerValue` (rule of #11) |

## Risks / Trade-offs

- **Fans can be at 100 % for a moment at a start without cooling first.** Measured: 1 second after a
  press of 200 ms, 3 seconds after a press of 3 seconds, and only when a calculation is due while
  the press is passed on. → The chiller is at full power in the same moment, so this is what the option asks for.
- **Fans are louder while the device cools before the PC start.** → Intended. -1 turns it off.
- **In the first seconds after power-on the potentiometer has its own start value**, which the
  device does not know, and the load is 0. → As today, at most `ComputePidDelay`.
- **The unit tests replace the potentiometer and the fan.** → Board checklist in the pull request.
