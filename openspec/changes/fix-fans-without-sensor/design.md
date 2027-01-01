# Design

## Context

See `proposal.md` for the problem. Measured today with the unit test board, not on a real board: hot
circuit 6 °C above the room (load 50 %), chiller load 34 %, `SetToMaxWhenChillerLoad` 60, sensors
read every 2 s.

| Situation | Fan | Pumps |
|---|---|---|
| Hot circuit DS18B20 or BME280 lost | 0 % | 20 %, the first point |
| One failed reading of the hot circuit | 0 % for 2 s | 20 % for 2 s |
| Room DS18B20 or BME280 lost | 80 %, the last point | 80 % |
| New configuration, all sensors measured | 0 at once, 50 % at the next update | same |
| New configuration, first reading of the room BME280 fails | 80 % for 2 s, then 50 % | same |
| No hot circuit sensor configured, chiller off | 100 %, without a time limit | 100 % |
| All sensors measured, chiller off, water at room temperature | 100 %, without a time limit | 100 % |

Constraints:

- `PwmItem` writes 0 to its pin when it is created. So the output always is 0 right after a
  configuration is applied, and nothing remains of the old load.
- `PwmService` gets only `UpdatePwmDelay` and `PWMs`. It knows neither the other timers nor the state
  of the chiller. `ConfigurationService`, `ChillerService` and `main.cpp` are being changed in other
  pull requests and stay as they are.

## Goals / Non-Goals

**Goals:** one rule for hot circuit and room, for every kind of missing measurement.

**Non-Goals:** new configuration options, a different rule for each `ControlType`.

## Decisions

### 100 % when a measurement stays missing

| Option | Hot circuit sensor lost | Room sensor lost |
|---|---|---|
| Keep the last load | **Unsafe.** The PC load can rise later and nobody notices | same |
| Load of the last point | Follows the curve of the user, but the curve can end far below 100 % | as today |
| **100 %** | Safe, the same as without a sensor | Louder than needed, but safe and the same rule |

The noise also tells the user that something is wrong. For the room there is no safe replacement
value: after a wrong guess the fans can be too slow.

A fan with an empty `Value` also goes to 100 %. It does so today when no sensor is configured.

### Keep the last ΔT, not the last output

`PwmService` keeps the last measured ΔT and calculates every output from it. So
`SetToMaxWhenChillerLoad`, `ControlType` 0 and empty curves keep working while a measurement is
missing, without extra code. It starts below every curve, which gives the fan off and the pump at its
first point: the slowest load that is allowed anyway. After 10 seconds ΔT becomes "not a number",
which already means 100 % today.

Taking over ΔT from the old service would avoid the short stop after a new configuration, but the new
sensors can be different ones, and values that survive a configuration were the cause of #11.

### 10 seconds, as a fixed number

| Option | Result |
|---|---|
| No waiting | Fans jump to 100 % after one failed reading and after a new configuration |
| `ComputePidDelay`, as for the potentiometer | 5 s in the example. `PwmService` does not get it, and it has nothing to do with fans |
| New option | One more thing to configure, which nobody needs to change |
| **10 s fixed** | Five readings with the example values. The load does not fall during this time |

### No exception while the chiller is off

A sensor that is not configured already gives 100 % while the chiller is off. With the example values
so does warm water, because the chiller load is then 100 %. `ChillerPsSignal` is LOW in that state,
so pumps and fans connected as in `README.md` have no power. An exception would need the chiller
state in `PwmService`, for no effect.

## Risks / Trade-offs

- **Fans are off for up to 10 seconds** when a configuration is applied while a sensor is lost. →
  They are off for a moment after every configuration today, and stay off with a lost sensor.
- **`TemperatureSensorsRequestDelay` of 10 s or more.** One failed reading, or a new configuration,
  can then set 100 % until the next reading. → Only noise. The example uses 2 s.
- **One of several sensors is lost.** The others are not used on their own, so the fans go to 100 %. →
  Same rule as for the cold circuit in #11. An average with -127 °C is wrong in any case.
- **A real hot circuit of exactly 85.0 °C** counts as missing. → The last load, then 100 %.
- **An NTC with a broken wire** in the hot circuit still stops the fans. → Out of scope, see
  `proposal.md`.
- **The unit tests replace the sensors and the tasks of `main.cpp`.** → Board checklist.
