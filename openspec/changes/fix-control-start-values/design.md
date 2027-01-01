# Design

## Context

See `proposal.md` for the problem. How the values come about today:

- `computePID` keeps `integral` and `prevErr` in `static` variables. They survive when
  `ChillerService` is replaced.
- The new `ChillerService` calculates in its first round, because its timer starts at 0. The new
  sensor objects still contain 0 °C. They are read right after that, in the same round.
- A new DS18B20 reports 85 °C until its second reading. A BME280 is reset when a configuration is
  applied, so its first reading can fail. Both are then measured after one
  `TemperatureSensorsRequestDelay`.
- The new service writes nothing until its first calculation. The potentiometer is a separate chip
  and keeps its value until then.
- `areSensorsMeasured()` from the fix for #12 already says whether the needed sensors have a
  measurement.

**What happens today when a sensor is lost while the PC is on.** Measured with the unit test board,
with the values of the example configuration and the cold circuit at its target:

| Lost sensor | Read as | Potentiometer value today | Afterwards, sensor back and at the target |
|---|---|---|---|
| cold circuit DS18B20 | -127 °C | 10 (minimum) | 130 once, then 10 for at least 25 s |
| room DS18B20, `ChillerType` 2 | -127 °C | 130 (maximum), fans at 100 % | 10 once, then 90 |
| room BME280, `ChillerType` 2 | 0 °C | 130 (maximum). The target falls from 21 to 8.5 °C, below the dew point of 14 °C | not tested |
| room BME280, `ChillerType` 3 | 0 °C and 0 % | not a number | not a number until the device restarts, also after a new configuration |

"Not a number" is the result of the logarithm of 0 % humidity. It stays in the integral forever, so
the control no longer reacts to any temperature. What the ESP32 writes to the potentiometer in this
case was not checked.

## Goals / Non-Goals

**Goals:**

- One rule for every missing measurement, whatever the reason.
- No visible step of the potentiometer when a configuration with the same sensors is applied.

**Non-Goals:**

- Alarms or messages about a lost sensor. The temperature in the status message already shows it.
- New configuration options.

## Decisions

### The PID state belongs to the service

`integral` and `prevErr` become private fields that start at 0. The service is replaced with every
configuration, so nothing has to be reset by hand. A normal start already begins with 0, so its
first calculation does not change.

### Wait, then use the minimum

When a calculation is due and `areSensorsMeasured()` is false, the service remembers when it started
to wait and writes nothing. After `ComputePidDelay` it writes `MinPotentiometerValue`, updates the
chiller load, and repeats this every `ComputePidDelay`. The check runs in every round, so the
calculation starts at most 10 ms after the measurement.

| Option while a measurement is missing | Short gap (new configuration, one failed reading) | Sensor lost for a long time |
|---|---|---|
| Keep the last value | no step | **Unsafe.** The cooling stays at any value, up to the maximum, without control. With a low load on the PC the water can fall below the dew point, and condensation can reach the electronics |
| Minimum at once | step down after every new configuration, against the issue | Safe against condensation |
| Maximum | step up, the bug in the issue | **Unsafe.** Coldest water, highest risk of condensation |
| Turn the chiller off | power supplies switch off and on | Pumps and fans stop too, so the PC loses its cooling completely |
| **Keep the last value for `ComputePidDelay`, then the minimum** | no step | Safe against condensation. Pumps, fans and some cooling stay on |

With the minimum the PC can get warmer. That is the smaller risk: a PC lowers its speed or switches
off when it is too hot, but nothing protects it from water. For a lost cold circuit sensor it is
also what the device does today.

`ComputePidDelay` is used as the waiting time because it needs no new option. With the example
values (5 s, sensors every 2 s) there are two more readings before the minimum is used.

### The same rule during normal running

The issue is only about the time after a configuration is applied. A rule only for that time was
considered: wait until the sensors have been measured once, and then behave as today. It needs the
same waiting and the same minimum, because a sensor can already be disconnected when the
configuration arrives, plus a flag to turn the rule off afterwards. It is more code and keeps the
full cooling power of the table above.

### A dew point is needed with `ChillerType` 3

Found during the implementation: the temperature, humidity and pressure of a BME280 are read one
after another, and a reading that fails returns 0. If only the humidity fails, the sensor still
counts as connected, but the dew point is not a number and stays in the integral. So
`areSensorsMeasured()` also checks that the target temperature is a number. `isMeasured()` does not
check the humidity, because the other chiller types work without it.

### The integral is kept while waiting

When the sensor is back, the control continues with the integral and the error from before. This
fits a short gap, and after a long one the integral is still a value that was calculated from
measured temperatures.

### The workaround in the tests is removed

`Device::clearPidValues()` runs an extra configuration before every test to clear the `static`
variables. It is no longer needed, and without it the tests also prove that the values are gone.

## Risks / Trade-offs

- **A lost cold circuit sensor sets the minimum up to 5 seconds later than today** (example values).
  → The temperature of the water changes much more slowly.
- **`ComputePidDelay` shorter than `TemperatureSensorsRequestDelay`.** The minimum can then be set
  for a moment after a configuration is applied. → No damage, and the next reading ends it. The
  example values are not affected.
- **New limits or a new potentiometer address.** Until the first calculation, the potentiometer can
  have a value outside the new `MinPotentiometerValue`..`MaxPotentiometerValue`. Today this takes
  about 10 ms, with this change up to `ComputePidDelay`. → Only while a sensor has no measurement.
- **The chiller load is 0 until the first calculation.** Fans then follow their load curve, even if
  the potentiometer still has a high value. → At most `ComputePidDelay`, normally about 10 ms.
- **An NTC with a broken wire is not recognised.** As a room sensor it still causes full cooling. →
  Needs a check of the raw value in `NTC`, see `proposal.md`.
- **Only the temperature of a BME280 fails.** It is then read as 0 °C, which is a possible
  temperature, so it is not recognised and the target is too low until the next reading. → As today.
- **The unit tests replace the sensors.** How fast a real BME280 or DS18B20 has a measurement after a
  configuration is applied is only known from reading the libraries. → Board checklist.
