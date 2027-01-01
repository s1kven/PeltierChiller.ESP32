# Proposal

## Why

The control logic can only be checked by hand, on a board or in the slow Wokwi simulator, so a
mistake in the PID, the fan curve or the JSON handling is easy to miss. Unit tests check this
logic on a computer in one command, after every change (GitHub issue #15).

## What Changes

- Add unit tests that run on a computer with `pio test -e native`, without an ESP32. They cover
  `chiller-control`, `pwm-control`, `temperature-sensing`, `configuration` and
  `serial-protocol`.
- The tests run the real firmware classes. Only the hardware and the Arduino libraries are
  replaced, so the control code does not have to be restructured for the tests.
- Make sure that `pio test` never uploads anything to the board, and that `pio run` still builds
  only the firmware.
- Add a virtual destructor to three base classes in `src/`. Objects are deleted through these
  classes today, which is undefined behaviour in C++. It stops the tests when a second
  configuration is applied. Nothing visible changes on the device.
- Describe in `CONTRIBUTING.md` how to run and add tests, and update the project rules that say
  there are no automated tests.

Out of scope:

- Tasks, mutexes, startup, Wi-Fi, NTP, log files and the real SD card. These stay in the
  simulator and on the board.
- Fixing the open bugs #10, #11, #12 and #13, and the bugs that the tests found: #16, #17 and
  #18. The tests for that behaviour are added or turned on with each fix.
- Running the tests in CI.

## Capabilities

### New Capabilities

- `unit-tests`: what a test run checks, what it needs, and what it must never do, such as
  uploading to the board.

### Modified Capabilities

None. The tests check the existing requirements and do not change them.

## Impact

- **New files:** a `test/` folder.
- **Changed files:** `platformio.ini`, three headers in `src/`, `CONTRIBUTING.md`, `CLAUDE.md`,
  the `verify-firmware` skill.
- **Not changed:** the serial protocol, the configuration format, pins, `README.md` and the
  simulation.
- **New tools for developers:** a C++ compiler for the computer. PlatformIO downloads its
  `native` platform and the Unity test framework on the first run.
- **Operating system:** macOS or Linux. On Windows the tests need WSL, because the memory checks
  are not available in MinGW.
- **Difference from issue #15:** the issue planned to separate calculations from the hardware
  access. A trial showed that this is not needed.
