# Tasks

Start only when the user has approved the proposal.

## 1. Tests that show the problem

- [x] 1.1 Add tests to `test/test_chiller/test_chiller.cpp` for every scenario of "PC is turned on before the start" and for "PC voltage rises while the press is passed on": every `ChillerType`, target reached before and after 1 second, disturbances of different lengths and with slow rounds, PC off again, a new press, a lost sensor. Verify that those about the old press fail before the fix
- [x] 1.2 Add tests for behaviour that must not change: PC on before the button is released, and `StartupPcAfterFeatTargetTemperature` off with the PC turned on in every round after the press. Verify that they pass before the fix

## 2. Fix

- [x] 2.1 Hold and forget the press in the state starting of `ChillerService`, as described in `design.md`. Verify that all tests pass, and that removing the holding, the waiting time, its restart or the check for a press that is being passed on makes a test fail
- [x] 2.2 Add "or when the PC was turned on in another way" to the state starting in the table of `openspec/specs/chiller-control/spec.md`, because a spec delta cannot change that section, and one sentence to `StartupPcAfterFeatTargetTemperature` in `README.md`. Verify with `openspec validate --all` and by reading both

## 3. Final checks

- [x] 3.1 Run `pio test -e native`, `pio run` and `openspec validate --all`, and compare RAM and flash with the last commit. Verify that all succeed without new warnings from `src/`
- [x] 3.2 Write a checklist for the real board in the pull request, and say there that it has not been run. Verify that it contains: normal start with cooling first, PC turned on in another way while cooling, PC off again, and the PC voltage while the relays switch

## Workflow follow-up

- Run the checklist on the board, with the user.
- Archive the change after the pull request has been reviewed, and after `fix-start-without-sensor`.
