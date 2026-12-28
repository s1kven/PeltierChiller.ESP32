# Proposal

## Why

When the wire of an NTC breaks, the device reads about -45 °C and uses it as a real temperature
(GitHub issue #32). The rules for lost sensors from #11, #12 and #27 then do not work: the PC can
start without cooling, the fans stop, or a room NTC makes the chiller cool at full power.

## What Changes

- An NTC has no measurement when its raw analog value is at the end of the range: 0, or 4080 and
  higher (of 0 to 4095). It is then treated like a DS18B20 that is not connected.
- The status message (`ResponseType` 1) shows -127 for it, the same number as for a DS18B20 that is
  not connected. Today it shows about -45 for a broken wire and -273.15 for a short circuit. The
  message format stays the same.
- With the example values, an NTC can measure from -39.7 °C to 124.7 °C. Today the lowest value is
  -45 °C, which is also what a broken wire gives. The highest value does not change.

A short circuit is already recognised today, because -273.15 °C is not a possible temperature. Only
the reported number changes.

Out of scope:

- A sensor that reports a wrong but possible temperature.
- A message or alarm about a lost sensor.
- `AdcResolution` other than 12 gives wrong temperatures, see `design.md`.
- `getSensorAddress()` of an NTC returns 0 instead of the pin. Nothing uses it.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `temperature-sensing`: when an NTC has no measurement, and what is reported then.

## Impact

- **Changed files:** `src/Models/TemperatureSensors/NTC.h` and `.cpp`, a comment in
  `src/Services/TemperatureService.cpp`, tests in `test/test_temperature`, `test/test_chiller` and
  `test/test_pwm`, and the shared test configuration `test/BaseConfiguration`.
- **Not changed:** the configuration format, `chiller-control` and `pwm-control`, tasks, mutexes,
  `README.md`.
- **Depends on** the fixes for #11, #12 and #27 (pull requests 26, 20 and 30).
