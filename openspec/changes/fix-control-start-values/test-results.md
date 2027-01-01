# Test results

## Before the fix

The new tests were run with the old `ChillerService`, and with `clearPidValues()` still in place so
that the tests did not influence each other. 10 of the first 13 failed. After a configuration was
applied at the target temperature the potentiometer value was 130 instead of 45, as in issue #11.
The other 3 describe behaviour that did not change: the first calculation after power-on, a room
sensor that is not needed, and the chiller load at the minimum.

## After the fix

`pio test -e native`: 111 tests passed. 1 is skipped, because it waits for the fix of #16 (pull
request 22).

`pio run`: builds without new warnings from `src/`. RAM 47704 bytes (-8), flash 942477 bytes
(+140), compared with commit d53ef8d.

Each of these deliberate errors makes at least one test in `test_chiller` fail:

- calculation without the check for measured sensors
- no minimum after waiting, minimum at once, minimum written in every round
- chiller load not updated at the minimum
- waiting not ended by a calculation
- integral or previous error `static` again, integral cleared while waiting
- no check for a missing dew point

## Not checked

Nothing was run in the simulator or on a real board. The checklist is in the pull request.
