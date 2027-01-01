# Design

## Context

See `proposal.md` for the motivation. What shapes the approach:

- The logic is in classes that also use the pins, for example `ChillerService::computePID` and
  `PwmService::getCurrentPwmValue`. Both are private.
- The firmware uses few hardware functions: `millis`, pin and analog functions, one interrupt,
  `Wire`, `Serial`, `ESP.restart`, and four libraries for sensors and the SD card.
- `computePID` keeps `integral` and `prevErr` in `static` variables, so they survive when the
  service is replaced (bug #11).
- For an ESP32 environment, `pio test` builds a test program and **uploads it to the board**.

**Trial.** Before this design, all sources except `main.cpp`, the file, log, time and Wi-Fi
services and `BaseTimerCallback` were compiled on a Mac against small replacements, outside the
repository. All 48 files compiled without changes. With the destructors from this change, the
PID example of the spec (97), potentiometer limits, dew point, load curve, RPM, button time,
validation errors and a complete configuration round trip gave the expected values. A changed
PID formula and a wrong JSON size were both detected. The trial did not use PlatformIO, so its
settings are first checked in task 1.1.

## Goals / Non-Goals

**Goals:**

- A test reads like a scenario in a spec: set inputs, let time pass, check outputs.
- Adding a test needs no knowledge of the replacements.

**Non-Goals:**

- Complete copies of the Arduino libraries. The replacements only do what this firmware uses.
- Tests of single private methods.
- A coverage percentage.

## Decisions

### Test the real classes, replace the hardware
The tests compile the files in `src/` and provide their own `Arduino.h`, `Wire.h`, `OneWire.h`,
`DallasTemperature.h`, `GyverBME280.h`, `SdFat.h` and a few empty headers. ArduinoJson and
LinkedList are the real libraries.

*Alternative:* move the calculations into separate classes without hardware access, as issue #15
planned. It needs changes in the control code that no test protects yet, and it would not test
the states, the button or the pins.

*Alternative:* the ArduinoFake library. It does not know the ESP32 functions used here, and it
checks which functions were called, while the specs describe levels and values over time.

*Alternative:* run the tests on an ESP32. They would replace the firmware on the board.

### Tests use pins, serial and the card
A test sets temperatures, pin levels and the PC voltage, sends JSON requests, and checks pin
levels, PWM values, bytes on the I2C bus and JSON replies. This is what the specs describe, so
the tests stay valid when the classes change.

The potentiometer value makes the target temperature visible: with the cold circuit at the
target and no old error it equals `PidRatio`.

### Replaced services
`FileService`, `WifiService`, `TimeService` and `LogService` keep their headers, but the tests
link their own versions: files are kept in memory, and the other three do nothing. `main.cpp` is
not compiled, because it contains the tasks. The tests define its global variables themselves.

### Every test starts like a power-on
A helper sets the clock to 0, clears pins, bus, files and services, and applies the
configuration of the test. Starting at 0 matters: the sensors are then read before the first PID
calculation, as after a real power-on.

To clear the `static` PID values, the helper first runs a configuration with `MinIntegral` and
`MaxIntegral` 0 and the cold circuit at its target. This part is removed when #11 is fixed.

Test configurations are built from one base configuration in `test/`, with the values used in the
spec scenarios. A test changes only the values it is about. The example `Configuration.json` is
used by one test, which checks that no key is lost, so tuning the example does not break other
tests.

### Virtual destructors
`BaseSensor`, `BaseRequest` and `BaseSerializableObject` get `virtual ~Name() = default;`. Today
their subclasses are deleted through a pointer to the base class, which is undefined behaviour.
It works with the ESP32 compiler, but Clang on a Mac stops the program there, so no test could
apply a second configuration.

This is the only change in `src/`. *Alternative:* use GCC for the tests. On a Mac, `g++` is also
Clang, so every developer would have to install another compiler, and the mistake would stay.

### Memory checks are always on
The tests are built with AddressSanitizer and UndefinedBehaviorSanitizer, and stop at the first
error. In the trial this found the cause of #10 at once.

Leak detection stays off, because Apple's compiler does not support it and the result would
differ between computers.

*Alternative:* a second environment with these checks. It would be forgotten. The cost is that
Windows needs WSL.

### PlatformIO settings

| Setting | Where | Reason |
|---|---|---|
| `default_envs = esp32doit-devkit-v1` | `[platformio]` | `pio run` builds only the firmware |
| `test_ignore = *` | ESP32 environment | `pio test` never uploads to the board |
| `platform = native` | new environment `native` | tests run on the computer |
| `test_build_src = yes`, `build_src_filter` | `native` | compile `src/` without the files listed above, and without the enum files, which are included directly |
| `lib_compat_mode = off` | `native` | LinkedList is marked as Arduino only |
| `-std=gnu++11` | `native` | same C++ version as the firmware |

Unity is the test framework, because it is the default of PlatformIO.

### File layout

```
test/
  fakes/              headers that replace Arduino and the hardware libraries
  *.h, *.cpp          simulated board, replaced services, base configuration, helper
  test_chiller/       chiller-control
  test_pwm/           pwm-control
  test_temperature/   temperature-sensing
  test_configuration/ configuration
  test_serial/        serial-protocol
```

PlatformIO builds the files directly in `test/` into every group, and treats only folders that
start with `test_` as groups.

### What stays in the simulator or on the board

| Spec | Not covered by unit tests | Reason |
|---|---|---|
| `chiller-control` | target temperature and button right after startup, presses shorter than `ButtonMinPressTime`, first calculation after a new configuration | bugs #11, #12, #13 |
| `pwm-control` | 1 kHz signal, update every `UpdatePwmDelay` | hardware, tasks |
| `temperature-sensing` | sensor resolution, accuracy of the ADC table | library, hardware |
| `configuration` | behaviour before a configuration is applied, retries, Wi-Fi and log restart | tasks, network |
| `serial-protocol` | baud rate, framing, startup report, time between status messages | tasks, hardware |
| `serial-protocol` | Invalid requests | bug #10: the reply is built from freed memory, so the run stops |
| `connectivity`, `logging`, `simulation` | everything | network, files, timers |

The tests found three more bugs. They are handled like #10 to #13:

| Bug | Spec | Behaviour | Test |
|---|---|---|---|
| #16 | `serial-protocol` | After updateAndApplyConfiguration with an invalid configuration, the running DS18B20 sensors read their addresses from freed memory | written, but skipped until the bug is fixed |
| #17 | `serial-protocol` | sdConfiguration without a valid file, and currentConfiguration before a configuration was read, use a null pointer | none, the spec does not say what the reply is |
| #18 | `pwm-control` | The first RPM after a configuration is applied can be wrong, because the start time is not set | none, the spec does not describe the first report |

## Risks / Trade-offs

- [A replacement behaves differently from the real part, and a test passes wrongly] → The
  replacements stay small and contain no logic of their own. The simulator and the board remain
  part of the workflow.
- [A computer has 64-bit pointers, so JSON documents need more memory than on the ESP32] → The
  JSON sizes scale with it: one field takes 32 bytes instead of 16, text takes the same. Spare
  bytes therefore hide fewer mistakes than on the ESP32. A size that is large enough in the tests
  is also large enough on the device.
- [Decimal numbers change slightly, for example -0.1 is returned as -0.100000001] → Decimal
  values are compared with a small tolerance.
- [`millis()` restarts at 0 after 49.7 days on the ESP32, but `unsigned long` is larger on a Mac]
  → The replaced `millis()` returns 32 bits, so calculations with it work as on the ESP32.
- [Virtual destructors change the firmware] → Build before and after, compare the size, and check
  applying a configuration in the simulator.
- [`pio test -e esp32doit-devkit-v1 -i <pattern>` replaces `test_ignore` and could upload] →
  `CONTRIBUTING.md` gives only the safe command and explains why the setting exists.
