# Tasks

## 1. Tests

- [x] 1.1 Let the simulated SD card in `test/` fail or lose power after a chosen step of a save, and fail while reading. Verify that all existing tests still pass
- [x] 1.2 Add tests to `test_configuration` for both new requirements: successful save, failed step, full card, power loss after each step followed by a restart, the next save, a read error, and a file broken, replaced or deleted by hand. Verify that the tests for a failed or interrupted save fail before the fix. Lost data and short writes happen inside `FileService`, so task 2.1 checks them
- [x] 1.3 Add tests to `test_serial` for a failed write with requests 51 and 52, followed by request 20 and a restart, in a separate block because pull request 23 changes the same file. Verify that they fail before the fix

## 2. Fix

- [x] 2.1 Write a file in place, read it back and check `close()` in `FileService`, end reading on an error, and tell whether a file is complete. Verify with the emulated card: power cut after every sector write, a second cut, rejected, short and lost writes, read errors, and a full card
- [x] 2.2 Add the save order and the choice of the file to `ConfigurationService`, and use them in `UpdateConfigurationCommand`, at startup and for request 20. Verify that all tests from group 1 pass
- [x] 2.3 Add a note about `CONFIG.BAK` to `README.md`. Verify that it says when the file is used and that it must not be deleted after a failed save

## 3. Checks

- [x] 3.1 Run `pio test -e native`, `pio run` and `openspec validate --all`. Verify that they succeed, and write the firmware size and the results of the emulated card to `test-results.md`
- [x] 3.2 Write a checklist for a real board with a real SD card: normal save, time until the reply, power loss during a save, and a full card. Verify that `test-results.md` says that none of it was done

## Workflow follow-up

- Archive the change after the pull request has been reviewed and the board has been checked, and after `fix-missing-configuration-reply`.
