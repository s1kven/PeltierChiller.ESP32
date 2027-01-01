# Test results

## Before the fix

The tests were run with the old `NTC`, and 9 failed: 6 new ones, and 3 of `test_pwm` that now also
use an NTC. With a broken wire of the NTC in the cold circuit the PC started at once, with one in the
hot circuit the fan stopped, and with one in the room the potentiometer went to its maximum of 130.
The other 5 new tests describe behaviour that was already right: the lowest and highest temperature,
and a wire that is connected again.

## After the fix

`pio test -e native`: 130 tests passed. 1 is skipped, because it waits for the fix of #16 (pull
request 22). `test_temperature`, `test_chiller` and `test_pwm` also pass when this change is merged
with the branch of #28 (pull request 31).

`pio run`: builds without new warnings from `src/`. RAM 47704 bytes (no change), flash 943173 bytes
(+36), compared with commit 646d48c.

Each of these deliberate errors makes at least one test fail:

- no check for a short circuit, no check for a broken wire
- limit for a broken wire 4079 or 4081 instead of 4080
- -45 instead of -127 without a measurement

## Not checked

Nothing was run in the simulator or on a real board. The checklist is in the pull request. It also
checks the assumption that noise stays above the limit of 4080 while a wire is broken.
