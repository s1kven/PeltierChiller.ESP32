# Tasks

## 1. Tests

- [x] 1.1 Add tests to `test/test_serial/test_serial.cpp` for request 20 with the file missing, not valid JSON, and with a different `RequestType`, before and after a normal startup. Verify that they fail before the fix because of the null pointer
- [x] 1.2 Add tests for request 21 before any configuration was read, after a startup with a rejected file and one with a different `RequestType`, and with only a temporary configuration. Verify that they fail before the fix. A startup with a missing or malformed file needs the fix for issue #10, so check it in a temporary test together with pull request 23
- [x] 1.3 Add a test that request 20 returns a file that fails validation, and a test that a temporary configuration still does not start the device while the file is rejected. Verify that both pass before and after the fix

## 2. Fix

- [x] 2.1 Check for a missing configuration in `SdConfigurationRequest` and `CurrentConfigurationRequest`. Verify that the tests from 1.1 pass, and those from 1.2 except the rejected file
- [x] 2.2 Stop storing a rejected configuration in `ConfigurationService::readConfigurationFromSd` and keep the start conditions, as described in `design.md`. Verify that all tests pass, also the existing ones for valid configurations
- [x] 2.3 Delete a request that was read from the file and is not used. Verify with a temporary test that memory does not grow when a file with `RequestType` 20, 51 or 53 is read 100 times
- [x] 2.4 Verify that `README.md` does not describe the replies to requests 20 and 21. If it does, update it

## 3. Checks

- [x] 3.1 Verify that `pio test -e native`, `pio run` and `openspec validate --all` succeed, and write down the change in firmware size
- [x] 3.2 Write a checklist for the real board, including a start without an SD card, and the simulator steps that were not run. Verify that the results file says which checks were not done

## Workflow follow-up

- Archive the change after the pull request has been reviewed and the board has been checked.
