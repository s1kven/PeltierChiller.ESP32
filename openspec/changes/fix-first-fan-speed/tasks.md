# Tasks

## 1. First report

- [x] 1.1 Add tests to `test/test_pwm` for the three new scenarios: first report after startup, first report after a new configuration on a running device, and a report after 0 ms. Verify that the test for the first report after startup fails before the fix
- [x] 1.2 In `PwmItem`, set `_rpmTimer` to the current time when the PWM device is created, before its interrupt is attached. Verify that both tests for a first report after 2000 ms pass
- [x] 1.3 In `PwmItem::getRpm`, return 0 when no time has passed, and keep the counted edges for the next report. Verify that the test for 0 ms passes

## 2. Final checks

- [x] 2.1 Verify that `pio test -e native`, `pio run` and `openspec validate --all` succeed, that the existing speed measurement tests pass without changes, and note the difference in firmware size (RAM unchanged, flash +16 bytes)

## Workflow follow-up

- Check on a board, by the user: with a running fan, the first pwms message after a start and after an updateAndApplyConfiguration command contains a plausible `RPM`.
- Archive the change after the pull request has been reviewed.
