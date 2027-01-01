# Tasks

## 1. Test setup

- [x] 1.1 Add the `native` environment, `default_envs` and `test_ignore` to `platformio.ini`, as listed in `design.md`. Verify, with no board connected, that `pio run` builds only the ESP32 firmware, and that `pio test --list-tests` and `pio test -e esp32doit-devkit-v1` run and upload nothing
- [x] 1.2 Add virtual destructors to `BaseSensor`, `BaseRequest` and `BaseSerializableObject`. Verify that `pio run` succeeds without new warnings from `src/`, and write the RAM and flash size before and after in the pull request
- [x] 1.3 Add the replaced headers, the simulated board, the replaced services, the base configuration and the power-on helper in `test/`. Verify with a first test in `test/test_chiller`: after power-on without PC voltage both chiller outputs are LOW, and `pio test -e native` passes
- [x] 1.4 Turn on the memory checks. Verify with a temporary test that reads freed memory: the run ends with an error that shows the line. Remove the test afterwards
- [x] 1.5 Add a test that applies a second configuration. Verify that it passes, and that the PID values of one test do not change the result of the next one when the order is reversed
- [x] 1.6 Add a "Unit tests" section to `CONTRIBUTING.md`: what is needed (macOS or Linux, WSL on Windows), how to run all tests and one group, how to add a test, and why `pio test` must not be used with the ESP32 environment. Verify by following it from the start

## 2. Control logic

Each test names its spec and requirement. Report every difference between code and spec to the
user before continuing.

- [x] 2.1 `test_chiller`: PC voltage, following the PC power state, power button, starting the PC at once and after cooling first, button while the PC is on. Verify that every scenario of these requirements has a passing test
- [x] 2.2 `test_chiller`: target temperature for each `ChillerType`, cooling power control, potentiometer limits and I2C bytes, chiller load. Verify that every scenario has a passing test, and that a temporary change of the PID formula makes a test fail
- [x] 2.3 `test_pwm`: outputs after applying a configuration, load curve, below the first point, empty curve, full speed cases, speed measurement. Verify that every covered scenario has a passing test for fans and pumps, and that a temporary change of the load curve makes a test fail
- [x] 2.4 `test_temperature`: order of the sensors, sensor without target, measurement interval, several sensors on one bus, two BME280, NTC at its base temperature, average, dew point. Verify that every covered scenario has a passing test

## 3. Configuration and serial messages

- [x] 3.1 `test_configuration`: reading the file, wrong request type, missing and unknown keys, all four validation errors, applying a configuration while the PC is on and while a start is pending. Verify that every covered scenario has a passing test
- [x] 3.2 `test_configuration`: load the example `Configuration.json` and compare it with the reply to a currentConfiguration request. Verify that a temporary wrong JSON size makes the test fail and shows the lost key
- [x] 3.3 `test_serial`: response envelope, requests before the configuration is ready, request types 20, 21 and 50 to 54, ignored type 1, failed write, and the contents of the temperatureSensors and pwms messages. Verify that every covered scenario has a passing test

## 4. Project rules and final checks

- [x] 4.1 Update `CLAUDE.md` (commands, the rule about automated tests, feature list, code map) and the `verify-firmware` skill, so that the tests run after every change of the logic. Verify that no text still says there are no automated tests, and that the board checklist is still required
- [x] 4.2 Verify that `pio test -e native`, `pio run` and `openspec validate --all` succeed, and that `git diff develop -- src` shows only the three destructors
- [x] 4.3 Check in the simulator that applying and resetting a temporary configuration still works (scenarios 21 and 22 in `simulation/scenarios.md`). Verify that status messages continue with the same sensors, and write the result in the pull request

## Workflow follow-up

- Archive the change after the pull request has been reviewed.
