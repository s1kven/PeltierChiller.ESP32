# Proposal

## Why

The firmware can only be tested on a real board, which may be cooling a running PC. There are
no automated tests, so today a mistake in the control logic is first seen on real hardware.
A simulated device makes it possible to try changes, and faults such as a missing
configuration, without that risk (GitHub issue #7).

## What Changes

- Add a simulated device for the [Wokwi](https://wokwi.com) ESP32 simulator, with everything
  the example `Configuration.json` uses: temperature sensors, microSD card, power button, PC
  voltage, chiller outputs, potentiometer and a fan.
- Add three custom simulated parts that Wokwi does not have: the I2C digital potentiometer,
  the BME280, and a fan with a tachometer.
- Add a separate configuration for the simulation. The example `Configuration.json` does not
  change.
- Add a list of test scenarios with expected results, and run it once.
- Describe in `CONTRIBUTING.md` how to run the simulation and what it cannot prove.

The firmware does not change. A bug found with the simulation gets its own issue.

Out of scope:

- PID tuning: the simulator does not reproduce real cooling.
- Electrical checks (3.6 V limit, relays, noise, ADC accuracy) and 24/7 stability.
- Running the simulation in CI, and automating the test scenarios.

## Capabilities

### New Capabilities

- `simulation`: the simulated device: what it contains, which inputs can be changed while it
  runs, and what can be observed.

### Modified Capabilities

None. The simulation runs the firmware as it is, so no existing requirement changes.

## Impact

- **New files:** `wokwi.toml` and `diagram.json` in the repository root, and a `simulation/`
  folder.
- **Changed files:** `CONTRIBUTING.md`, `CLAUDE.md` (feature list and code map), `.gitignore`.
- **Not changed:** `src/`, `platformio.ini`, `Configuration.json`, `README.md`.
- **New tools for developers:** a Wokwi account, and Wokwi for VS Code or `wokwi-cli`. People
  who only install the firmware need neither.
- **Data sent to a third party:** `wokwi-cli` uploads the compiled firmware to Wokwi's
  servers. The firmware contains no Wi-Fi password, because that is only on the SD card, and
  the simulated card uses a public test network.
