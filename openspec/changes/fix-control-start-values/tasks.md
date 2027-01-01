# Tasks

## 1. Tests that show the problem

- [x] 1.1 Remove `Device::clearPidValues()` and add tests to `test/test_chiller/test_chiller.cpp` for "Start of the cooling power control": the value stays 45 after requests 52, 53 and 54, checked after every write to the potentiometer, old values are gone after a long time above the target, the first calculation after power-on is at 5000 ms, and the fan does not go to 100 %. Verify that the tests about a new configuration fail before the fix
- [x] 1.2 Add tests for "Measurements for the cooling power" and "Cooling power without a measurement": new cold circuit sensor, one failed reading, lost cold circuit sensor, lost room sensor with `ChillerType` 1, 2 and 3, one of two sensors lost, sensor connected again. Verify that they fail before the fix, except those that describe behaviour of today

## 2. Fix

- [x] 2.1 Make `integral` and `prevErr` fields of `ChillerService`. Verify that the tests about old values pass, and that the other tests pass without `clearPidValues()`
- [x] 2.2 Check `areSensorsMeasured()` before the calculation, wait, and set the minimum as described in `design.md`. Verify that all tests pass, and that removing the check or the minimum makes a test fail
- [x] 2.3 Verify that `git diff` shows no change in `src/` outside `ChillerService`, and that nothing is written to the potentiometer more often than every `ComputePidDelay` outside the state starting

## 3. Final checks

- [x] 3.1 Run `pio test -e native`, `pio run` and `openspec validate --all`, and compare RAM and flash with the last commit. Verify that all succeed without new warnings from `src/`
- [x] 3.2 Write a checklist for the simulator and the real board in the pull request, and say there that neither has been run. Verify that every scenario the tests cannot prove is on the list: real BME280 and DS18B20 sensors after a new configuration, a disconnected sensor, and fans

## Workflow follow-up

- Run the checklist on the board, with the user.
- Archive the change after the pull request has been reviewed.
