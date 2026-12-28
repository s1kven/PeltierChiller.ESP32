# Design

## Context

See `proposal.md` for the problem. How the NTC is read today:

- **Wiring.** The formula in the code and in the spec needs the NTC between the pin and ground, and
  `Resistance` between the pin and 3.3 V. The simulation is wired like this. `README.md` does not say
  it clearly. A broken NTC wire then gives 3.3 V on the pin, and a short circuit gives 0 V.
- **Range.** The firmware never changes the resolution of the ADC, so `analogRead()` always returns
  0 to 4095. `AdcResolution` is only used in the formula.
- **Lost sensors.** `TemperatureService::isMeasured()` accepts -55 to 125 °C. A broken wire gives
  -45 °C with the example values, so it is accepted. A short circuit gives -273.15 °C and is not.

What the ADC does at the ends of its range:

| | Value | Source |
|---|---|---|
| 4095 is reached at | 3.06 to 3.21 V, different for each chip | Known: calibration table of Espressif, ESP-IDF 4.4.7 |
| 0 is returned up to about | 0.14 V | Known only as the offset in the same source. The real value differs for each chip |
| Coldest temperature below 4095 | -23 to -38 °C, different for each chip | Calculated from the first row, example values |
| Noise at 3.3 V | too small to go below 4080 | **Assumed**, to be checked on the board |

So a broken wire (3.3 V) always gives 4095, with at least 0.09 V to spare, and a real NTC that is
very cold gives 4095 too. The correction table in the firmware comes from one chip and is not exact
at the ends.

## Goals / Non-Goals

**Goals:** recognise both faults for every NTC configuration, without a new option.

**Non-Goals:** a more exact temperature near the ends of the range.

## Decisions

### Check the raw value, 0 and 4080 or higher

| Option | Lowest temperature, example values | Result |
|---|---|---|
| Higher limit in °C, for example -40 | -40 °C | Wrong for other values: with a 100 kΩ NTC and a 10 kΩ resistor a broken wire gives -10 °C |
| Raw 4095 only | -43.1 °C | One noisy reading of 4094 starts the PC without cooling, and starts the 10 seconds of the fans again |
| **Raw 4080 and higher** | **-39.7 °C** | 16 values of margin. Costs 3 °C of the calculated range |
| Raw 4000 and higher | -33.6 °C | More margin, but a cooler with antifreeze can get close |

At the low end the limit is 0, without a margin. The pin has 0 V and the ADC returns 0 up to about
0.14 V, so there is enough margin already. Values from 1 on stay limited by 125 °C as today.

If somebody connects the NTC to 3.3 V instead of ground, the two faults change places. Both still
count as no measurement.

### Report -127

| Option | Result |
|---|---|
| Keep -45 and store separately that nothing was measured | The user sees a wrong temperature |
| `null` | A program that expects a number can fail |
| **-127** | A number, and the same one as for a DS18B20 that is not connected. It is already outside -55 to 125 °C, so `isMeasured()` works without a change |

### No waiting time in the sensor

One bad reading is already handled where the temperature is used: the fans keep their load for 10
seconds, and the potentiometer keeps its value for `ComputePidDelay`.

## Risks / Trade-offs

- **A real cold circuit below about -23 to -38 °C** counts as lost, depending on the chip. → The PC
  does not start and the cooling goes to its minimum, so the circuit gets warmer and is measured
  again. The ADC cannot measure such temperatures anyway.
- **The wire between the pin and the resistor breaks.** The pin is then open and can have any value. →
  Not recognised. This wire is normally on the board and not part of the sensor cable.
- **`AdcResolution` other than 12** gives wrong temperatures today, for example 25 °C instead of
  52 °C with 11. → Not changed here, because the ADC itself is always used with 12 bits. The check for
  a broken wire works with every value. It needs its own issue.
- **The unit tests replace the ADC.** → Unplug an NTC on the board and check the value there.
