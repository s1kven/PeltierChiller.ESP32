# Tasks

## 1. Fix

- [ ] 1.1 Add the pause to `readCommunicationDataTask` in `src/main.cpp` as described in `design.md`. Verify that `git diff` shows no other change in `src/`
- [ ] 1.2 Verify that `pio test -e native` and `pio run` succeed, and write down the change in firmware size. The unit tests do not cover this fix, they only show that nothing else broke

## 2. Simulator

Ask the user before each group of runs: the free plan has 50 minutes per 30 days, and `wokwi-cli`
uploads the firmware, which contains the user's folder paths. Set `cpuFrequency` in a temporary
copy of `diagram.json` and do not commit it.

- [ ] 2.1 Start with `cpuFrequency` 4 and 6. Verify that the device sends `ResponseType` 100 with `Success` true, and then status messages
- [ ] 2.2 Start with the default speed and run scenarios 1, 19 and 20 from `simulation/scenarios.md`. Verify that the requests are answered. The wrong text in the reply of scenario 20 is issue #10
- [ ] 2.3 Write the results in `test-results.md` in this change. If a run was not done, say so there

## 3. Board

- [ ] 3.1 Give the user a checklist for the real board: several cold starts, short requests, a complete configuration, status messages, chiller and fans. Verify that the user has reported the result, and add it to `test-results.md`

## Workflow follow-up

- Archive the change after the pull request has been reviewed.
