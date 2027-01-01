# Tasks

## 1. Tests that show the problem

- [x] 1.1 Add tests to `test/test_pwm/test_pwm.cpp` for a lost hot circuit sensor (DS18B20 and BME280), a lost room sensor (DS18B20 and BME280), one failed reading, a sensor that is connected again, one of two room sensors lost, and the chiller off, each with `ControlType` 1, 2 and 3. Verify that they fail before the fix, except those that describe behaviour of today
- [x] 1.2 Add tests for a new configuration with a failed first reading and with a lost sensor, and for a high chiller load during the 10 seconds. Verify the same way

## 2. Fix

- [x] 2.1 Keep the last ΔT in `PwmService`, check `isMeasured()` for hot circuit and room, and use 100 % after 10 seconds, as described in `design.md`. Verify that all tests pass, and that removing the check, the waiting time or the start value makes a test fail
- [x] 2.2 Verify that `git diff` shows no change in `src/` outside `PwmService`

## 3. Final checks

- [x] 3.1 Run `pio test -e native`, `pio run` and `openspec validate --all`, and compare RAM and flash with the last commit. Verify that all succeed without new warnings from `src/`
- [x] 3.2 Write a checklist for the real board in the pull request, and say there that it has not been run. Verify that it has a disconnected and reconnected hot circuit and room sensor, a new configuration, and fans and pumps with the chiller off

## Workflow follow-up

- Run the checklist on the board, with the user.
- Archive the change after the pull request has been reviewed.
