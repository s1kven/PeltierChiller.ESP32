# Tasks

Start only when the user has approved the proposal and issue 13 is finished.

## 1. Tests that show the problem

- [ ] 1.1 Move the branch onto `fix/13-short-button-press`. Verify that all unit tests pass before anything is changed
- [ ] 1.2 Add tests to `test/test_chiller/test_chiller.cpp` for every scenario of "Cancel the start without a measurement": lost cold circuit sensor, lost room sensor with `ChillerType` 1, 2 and 3, sensor not connected at the press, one failed reading at different times, press right after power-on with several values of `TemperatureSensorsRequestDelay`, sensor back before and after the cancel, PC turned on in another way, and a long cooling time with all sensors. Verify that the tests about cancelling fail before the fix, and that those describing behaviour of today pass
- [ ] 1.3 Change the four tests of #12 that expect the chiller to stay on (`startPc_coldDs18b20IsNotConnected`, `startPc_oneOfTwoColdSensorsIsNotConnected`, `startPc_coldBme280IsNotConnected`, `startPc_coldNtcHasAShortCircuit`) to the new scenario. Verify that they still check that `PowerSignal` stays LOW

## 2. Fix

- [ ] 2.1 Cancel the start in the state starting of `ChillerService`, as described in `design.md`. Verify that all tests pass, and that removing the waiting time, the write to the potentiometer or the check for a press that is being passed on makes a test fail
- [ ] 2.2 Add "off, when the start is cancelled" to the state starting in the table of `openspec/specs/chiller-control/spec.md`, because a spec delta cannot change that section, and one sentence about the cancelled start to `StartupPcAfterFeatTargetTemperature` in `README.md`. Verify with `openspec validate --all` and by reading both

## 3. Final checks

- [ ] 3.1 Run `pio test -e native`, `pio run` and `openspec validate --all`, and compare RAM and flash with the last commit. Verify that all succeed without new warnings from `src/`
- [ ] 3.2 Write a checklist for the real board in the pull request, and say there that it has not been run. Verify that it contains: normal cooling before the PC start, disconnecting and connecting a real cold circuit and room sensor, both relays after the cancel, and a new start with the button

## Workflow follow-up

- Run the checklist on the board, with the user.
- Archive the change after the pull request has been reviewed, and after `fix-control-start-values`.
