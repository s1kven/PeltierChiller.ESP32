# Proposal

## Why

When the hot circuit sensor is lost while the PC is on, the fans stop and the pumps go to their
lowest load, but the chiller keeps running. The hot side can overheat (GitHub issue #27). A lost
DS18B20 is read as -127 °C and a lost BME280 as 0 °C, and the load curve uses these values as real
temperatures.

## What Changes

- When a hot circuit or room measurement has been missing for 10 seconds, all fans and pumps run at
  100 %. This is what they already do when no such sensor is configured.
- Until then they keep the load of the last measured temperatures, so one failed reading changes
  nothing.
- After a configuration is applied there are no last temperatures. Until the first measurement a fan
  is off and a pump runs at the load of its first point, for at most 10 seconds. The fans do not go
  to full speed.
- When the sensor is measured again, the load curve is used again.
- The same applies while the chiller is off, as for a sensor that is not configured. Fans and pumps
  that are connected as in `README.md` have no power then, because `ChillerPsSignal` switches it off.

**More than the issue describes:** a lost room sensor today makes the fans faster, up to the load of
the last point. With this change they also go to 100 %. `design.md` explains why.

Out of scope:

- The potentiometer value without a measurement (#11).
- An NTC with a broken wire. It looks like a low temperature and is not recognised as missing.
- A message or alarm about a lost sensor.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `pwm-control`: load of fans and pumps while a hot circuit or room measurement is missing.

## Impact

- **Changed files:** `src/Services/PwmService.h` and `.cpp`, `test/test_pwm/test_pwm.cpp`.
- **Not changed:** the serial protocol, the configuration format, tasks, mutexes, `README.md`.
- **Depends on** the fix for #12 (pull request 20), which added the check for measured sensors.
- Pull request 25 also changes `pwm-control`, but another requirement (Speed measurement).
