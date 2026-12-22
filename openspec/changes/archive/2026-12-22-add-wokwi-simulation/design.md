# Design

## Context

See `proposal.md` for the motivation. What shapes the approach:

- The firmware talks to real peripherals: 1-Wire (GPIO 16), I2C (GPIO 21, 22), SPI for the SD
  card (CS GPIO 5, SCK 18, MISO 19, MOSI 23), two analog inputs (34, 35), PWM (2) and a
  tachometer interrupt (4). A simulator must emulate all of them, or the firmware does not get
  past its configuration.
- `VoltmeterThreshold` 8 V with the 1000/150 divider is 1.04 V on the pin.
- `chiller-control` goes back to off right after starting the PC if there is still no PC
  voltage.

Facts about Wokwi below come from its documentation, unless a run is mentioned.

## Goals / Non-Goals

**Goals:**

- Starting the simulation needs only a normal build and a Wokwi account, no compiler for the
  custom parts.
- The same files work in Wokwi for VS Code and in `wokwi-cli`.

**Non-Goals:**

- A model of the cooling circuit or of the PC.
- Custom parts that are complete copies of the real chips. They only do what this firmware
  uses.

## Decisions

### Wokwi as the simulator
Wokwi supports I2C, SPI, ADC, PWM, timers and Wi-Fi on the ESP32, and custom parts.

*Alternative:* Espressif's QEMU is free and runs offline, but its feature table lists I2C,
general SPI and Wi-Fi as not supported for the ESP32. The firmware could not read its
configuration, because the SD card is on SPI.

*Alternative:* unit tests on the computer. They would suit the PID and dew point calculations,
but not tasks, mutexes, serial and startup. They remain a separate task.

### File layout

```
wokwi.toml                       paths to the firmware, SD card folder and custom parts
diagram.json                     parts and connections
simulation/
  sdcard/Configuration.json      configuration for the simulation
  sdcard-broken/Configuration.json   invalid JSON, for the faulty card test
  chips/<name>.chip.c            source of a custom part
  chips/<name>.chip.json         its pins and controls
  chips/<name>.chip.wasm         compiled part
  requests/CoolFirst.json        one-line request for the test scenarios
  scenarios.md                   test scenarios and expected results
```

`wokwi.toml` and `diagram.json` are in the repository root, because VS Code looks for
`wokwi.toml` there and the documentation does not say whether firmware paths may point to a
parent folder.

The compiled `.wasm` files are committed, so that running the simulation does not need the
WASI SDK. A changed part is rebuilt with `wokwi-cli chip compile`. *Alternative:* compile on
every machine. That downloads an SDK for parts that rarely change.

### VS Code and the command line
Both are supported and work with the same files. VS Code is better for testing by hand, and
`wokwi-cli` for repeatable checks, but its free plan includes only 50 minutes per 30 days.

| | VS Code | `wokwi-cli` |
|---|---|---|
| Change inputs | in the diagram | only with a scenario file |
| Serial | terminal, or a network port (`rfc2217ServerPort = 4000`) | `--interactive` |
| Empty card | change the `[[sdcard]]` folder | `--no-sdcard` |
| Broken file | change the `[[sdcard]]` folder | `--sdcard simulation/sdcard-broken` |
| Get log files | `writeback` on a copy of the folder | `--sdcard-out <folder>` |

Writeback stays off in `wokwi.toml`. This gives the same start every time and never changes
files in the repository.

### Configuration for the simulation
It is a copy of the example `Configuration.json` with three differences:

| Value | Simulation | Reason |
|---|---|---|
| DS18B20 `Address` | see below | the simulated sensors have their own addresses |
| NTC `Target` | 0 | see below |
| `Wifi` | `Wokwi-GUEST`, empty password | Wokwi's open network with internet access |

`Password` is written as an empty string. If the key were missing, the firmware would use the
text `null` as the password.

**DS18B20 addresses.** Wokwi sets a 6-byte device ID per sensor, but does not document its byte
order. IDs with six equal bytes avoid the question, and the byte can be the `Target`:

| `Target` | `deviceID` | `Address` |
|---|---|---|
| 1 room | `010101010101` | 40, 1, 1, 1, 1, 1, 1, 90 |
| 2 PC case | `020202020202` | 40, 2, 2, 2, 2, 2, 2, 150 |
| 3 cold circuit | `030303030303` | 40, 3, 3, 3, 3, 3, 3, 210 |
| 4 hot circuit | `040404040404` | 40, 4, 4, 4, 4, 4, 4, 23 |

**NTC.** The firmware corrects the ADC value with a table measured on a real ESP32. If the
simulated ADC is exact, 25 °C is reported as 22.1 °C. Runs showed 22.08 °C at 25 °C and
36.9 °C at 40 °C. With `Target` 1, as in
the example, this would lower the room temperature by about 1 °C and shift every control test.
*Alternative:* turn off the correction for the simulation. Rejected, because the firmware must
stay unmodified.

### PC voltage is a potentiometer
A Wokwi potentiometer on GPIO 35 sets the PC voltage by hand. To test a PC start, the user
holds the button for a few seconds and raises the voltage while `PowerSignal` is HIGH, when the
firmware ignores it.

*Alternative:* a custom part that behaves like a PC and turns its voltage on after a button
press. More realistic, but a fourth part to write, and it would hide faults such as a PC that
ignores the press. It can be added later.

### Chiller outputs are LEDs
Three labelled LEDs show `ChillerPsSignal`, `ChillerSignal` and `PowerSignal`. Relay modules
would add nothing, because no load is simulated. Each output has a 10 kΩ pull-down resistor,
because the firmware does not drive these pins before it has a configuration, and the simulator
showed random levels without the resistors.

### Custom part: potentiometer
An I2C device at address 46. It stores the byte written to register 0 and prints each new value
to the Wokwi chip console.

### Custom part: BME280
An I2C device at address 118 with sliders for temperature, humidity and pressure. It implements
the registers the library uses: chip ID, reset, calibration, control and measurement.

The library calculates values from raw data and calibration constants. The part uses constants
that make these formulas linear, so a slider value converts directly to raw data:

- `T1` 27504, `T2` 26435, `P1` 36477, `H2` 100, all others 0

Checked with the library's formulas in a script: temperature is within 0.01 °C, humidity within
0.01 % and pressure within 0.3 Pa over the whole range in the spec.

The library treats two raw values as "sensor turned off" and returns 0. With these constants
they are ordinary values: exactly 50 % humidity (`0x8000`), and about 26.5 °C or 89832 Pa
(`0x80000`). The part must add 1 to the raw value in these cases. Otherwise 50 % humidity
would be reported as 0 %, and the dew point could not be calculated.

### Custom part: fan
It measures the duty cycle of the 1 kHz PWM signal from its edges and produces tachometer pulses
with a timer: 3000 RPM is 100 pulses per second. At 0 % and 100 % the signal has no edges, so
after 2 ms without an edge the part uses the current level.

This makes the fan load visible in the normal status messages. *Alternative:* a constant pulse
rate. Simpler, but it would test only the RPM calculation and not the load curve.

### Test scenarios are run by hand
`simulation/scenarios.md` lists the steps and expected results. The result of the first run goes
into the pull request.

*Alternative:* Wokwi automation scenarios. They are in alpha, their documentation does not list
custom parts among the parts they can control, and free command line use is limited to 50 minutes
per 30 days. They can be added later for the same steps.

## Risks / Trade-offs

- [A test passes in the simulator but fails on a board] → `CONTRIBUTING.md` says what the
  simulation cannot prove. Checks on the board stay part of the workflow.
- [`analogReadMilliVolts` gives wrong values in the simulator] → Check the PC voltage before
  building anything that depends on it. Confirmed: the chiller turns on between 25 % and 29 % of
  the slider instead of 32 %. This fits an ADC without calibration data, which reads about
  0.14 V too high here. The slider can still be set to both sides of the threshold.
- [The simulation is much slower than real time] → Confirmed: 20 simulated seconds took 289
  seconds with `wokwi-cli` on the free plan, about 14 times slower. The cause is not known: a
  1 ms pause in the serial task, tested in a copy of the firmware, made no clear difference.
  Times in the spec are simulated times.
- [A long configuration command is split, because the firmware treats every read as one complete
  request] → Confirmed for the network serial port: a 1.5 KB request arrived in three parts and
  was rejected. A `write-serial` step in a scenario worked twice, and failed once when it was sent
  right after the start. Documented in `CONTRIBUTING.md`.
- [Wokwi's API for custom parts is in beta and can change] → The parts are small, and their
  source is in the repository.
- [A committed `.wasm` does not match its source] → `CONTRIBUTING.md` says to rebuild and commit
  both together.
- [The Wokwi token gets into the repository] → It is only read from the `WOKWI_CLI_TOKEN`
  environment variable.
