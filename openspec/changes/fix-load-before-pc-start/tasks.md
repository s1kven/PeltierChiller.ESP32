# Tasks

Start only when the user has approved the proposal and issue 34 is finished.

## 1. Fix

- [ ] 1.1 Move the branch onto `fix/34-old-button-press`. Verify that all unit tests pass before anything is changed
- [ ] 1.2 Add tests to `test/test_chiller/test_chiller.cpp` for both new scenarios of "Chiller load": press before and after the first calculation, cold circuit far above and just above the target, and the calculation at once after the press has been passed on. Verify that the tests about the load fail before the fix, and that the one about the calculation passes
- [ ] 1.3 Add tests to `test/test_pwm/test_pwm.cpp` for cooling before the PC start with `SetToMaxWhenChillerLoad` 60 and -1, and for normal running as before. Verify that only the one with 60 fails before the fix
- [ ] 1.4 Set the load together with the potentiometer in the state starting, as described in `design.md`. Verify that all tests pass, and that updating `_chillerLoadTimer` there makes a test fail

## 2. Final checks

- [ ] 2.1 Run `pio test -e native`, `pio run` and `openspec validate --all`, and compare RAM and flash with the last commit. Verify that all succeed without new warnings from `src/`
- [ ] 2.2 Write a checklist for the real board in the pull request, and say there that it has not been run. Verify that it contains: a press right after power-on and a later one just above the target, the fan with 60 and -1, and fan and cooling after the PC has started

## Workflow follow-up

- Run the checklist on the board, with the user.
- Archive the change after the pull request has been reviewed, and after `fix-control-start-values`.
