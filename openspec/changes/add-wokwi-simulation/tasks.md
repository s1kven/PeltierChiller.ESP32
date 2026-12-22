# Tasks

## 1. Start the firmware in the simulator

- [x] 1.1 Ask the user to choose between Wokwi for VS Code and `wokwi-cli`, and to create the account and license or token. Verify that the chosen tool starts and that no token is in the repository
- [x] 1.2 Add `simulation/sdcard/Configuration.json` as described in `design.md`. Verify that a diff with the example `Configuration.json` shows only the DS18B20 addresses, the NTC target and the Wi-Fi values
- [x] 1.3 Add `wokwi.toml` and `diagram.json` with the ESP32 and the microSD card. Verify that after `pio run` the simulation sends `ResponseType` 100 with `Success` true, followed by status messages
- [x] 1.4 Measure how fast the simulation runs compared with real time, and add the result to `design.md`
- [x] 1.5 Add a "Simulation" section to `CONTRIBUTING.md`: setup, start, and what the simulation cannot prove (cooling and PID tuning, electrical limits, ADC accuracy, long runs). Verify by following it from the start

## 2. Built-in parts

- [x] 2.1 Add four DS18B20 sensors on GPIO 16. Verify that changing each one changes only the value with its `Target`
- [x] 2.2 Add the NTC on GPIO 34. Verify that its value follows the slider, and write the measured difference at 25 °C in `CONTRIBUTING.md`
- [x] 2.3 Add the PC voltage potentiometer on GPIO 35 and LEDs on GPIO 32, 33 and 27. Verify that both chiller LEDs switch when the voltage on the pin passes the threshold, about 0.9 V in the simulator (see `design.md`)
- [x] 2.4 Add the power button on GPIO 26. Verify that a press of 3 seconds with the PC off turns both chiller LEDs on and then the `PowerSignal` LED for about 3 seconds

## 3. Custom parts

- [x] 3.1 Create the potentiometer part and add it to the diagram. Verify that it shows 10 when the cold circuit is too cold and 130 when it is too warm, as in the spec
- [x] 3.2 Create the BME280 part and add it to the diagram. Verify 25 °C, 50 % and 101325 Pa, and also 26.5 °C and 89832 Pa, which are the special raw values from `design.md`
- [x] 3.3 Create the fan part and add it to the diagram. Verify the reported RPM at 0 %, 50 % and 100 % load
- [x] 3.4 Ignore the downloaded `wokwi-api.h` in `.gitignore`, and describe in `CONTRIBUTING.md` how to rebuild a part. Verify that a rebuild with the documented command works and `git status` shows no unexpected files

## 4. Serial, faulty card and log files

- [x] 4.1 Document in `CONTRIBUTING.md` how to send requests. Verify with `Requests/CurrentConfigurationRequest.json` and with a long command, `Requests/Commands/UpdateTempConfiguration.json`
- [x] 4.2 Add `simulation/sdcard-broken/Configuration.json` and document starting with an empty and a broken card. Verify that both send `ResponseType` 100 with `Success` false and the chiller LEDs stay off
- [x] 4.3 Document how to get log files. Verify that a log file name contains the UTC time, and that `git status` is clean after the run

## 5. Test scenarios and final checks

- [x] 5.1 Write `simulation/scenarios.md` with steps and expected results for startup, chiller states, PID direction and limits, fan load, and serial commands including applying a new configuration. Verify that each step refers to a requirement in `openspec/specs`
- [x] 5.2 Run every scenario and write the results in the pull request. Verify that each deviation from a spec is reported to the user, and gets its own issue if they confirm it is a bug
- [x] 5.3 Add `simulation` to the feature list and the new files to the code map in `CLAUDE.md`. Verify that every listed path exists
- [x] 5.4 Verify that `pio run` and `openspec validate --all` succeed, and that `git diff origin/develop` shows no change in `src/`, `platformio.ini`, `Configuration.json` or `README.md`

## Workflow follow-up

- Archive the change after the pull request has been reviewed.
