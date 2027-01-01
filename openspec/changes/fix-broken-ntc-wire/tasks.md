# Tasks

## 1. Tests that show the problem

- [x] 1.1 Add tests to `test/test_temperature`: reported value for a broken wire and a short circuit with `AdcResolution` 9 to 12, wire connected again, lowest and highest temperature. Verify that they fail before the fix, except those that describe behaviour of today
- [x] 1.2 Add tests to `test/test_chiller` and `test/test_pwm` for an NTC in the cold circuit, hot circuit and room: broken wire, short circuit, one bad reading, connected again, and the first values that are and are not measured at both ends. Verify the same way

## 2. Fix

- [x] 2.1 Check the raw value in `NTC::sensorRequest()` and correct the comment in `TemperatureService::isSensorMeasured()`, as described in `design.md`. Verify that all tests pass, and that removing one of the two limits or moving it by 1 makes a test fail
- [x] 2.2 Verify that `git diff` shows no change in `src/` outside `NTC` and `TemperatureService`

## 3. Final checks

- [x] 3.1 Run `pio test -e native`, `pio run` and `openspec validate --all`, and compare RAM and flash with the last commit. Verify that all succeed without new warnings from `src/`
- [x] 3.2 Write a checklist for the real board in the pull request, and say there that it has not been run. Verify that it has an NTC that is unplugged, short-circuited and connected again, and the raw value or reported temperature to look for

## Workflow follow-up

- Run the checklist on the board, with the user.
- Archive the change after the pull request has been reviewed.
