# PeltierChiller.ESP32

ESP32 firmware (Arduino framework, PlatformIO) that controls a Peltier chiller for PC
cooling. It is meant to run 24/7 and can switch the chiller power supply and press the PC
power button, so a crash or a wrong output has physical effects.

`README.md` is only for people who install and use the firmware. Keep it up to date when
requests or configuration options change, but put nothing about development in it: that goes
in `CONTRIBUTING.md`.

## Commands

```bash
pio test -e native       # unit tests on the computer
pio run                  # build
pio run -t upload        # flash the board
pio device monitor       # serial monitor, 460800 baud
openspec list --specs    # list feature specs
openspec validate --all  # check specs and changes
```

If `pio` is not on PATH, use `~/.platformio/penv/bin/pio`.

- **Never flash the board without asking first.** It may be cooling a running PC.
- **Only run `pio test` with `-e native`.** For the ESP32 environment it would upload to the board;
  `test_ignore = *` in `platformio.ini` prevents that and must stay.
- After every code change, run the unit tests and build, then list what has to be checked on the
  board. The tests do not cover `main.cpp`, Wi-Fi, time, logs or real hardware. Never claim
  behaviour was verified when only the build ran.
- New or changed behaviour that the tests can cover gets a test. The expected result comes from the
  spec. How to add one is in `CONTRIBUTING.md`.

## Spec-driven development

`openspec/specs/<feature>/spec.md` describes how the firmware behaves now.
`openspec/changes/<change>/` holds planned work.

**Use it for** new or changed requests and responses, chiller/PID/PWM control logic, the
configuration format, and changes to tasks, mutexes or startup.

**Skip it for** typos, docs, log text, refactoring with no behaviour change, and bug fixes
that make the code match its spec.

Flow: `openspec-propose` → the user reviews → `openspec-apply-change` → build and check on
the board → `openspec-archive-change`.

- Do not start implementing until the user has approved the proposal.
- Every existing feature has a spec. A new feature gets its own spec as part of its first
  change.
- If code and spec disagree, report it and ask which one is right.
- Specs describe behaviour visible from outside (serial, SD card, pins), not classes.

Features: `serial-protocol`, `configuration`, `chiller-control`, `temperature-sensing`,
`pwm-control`, `connectivity` (Wi-Fi, NTP), `logging`, `simulation` (Wokwi), `unit-tests`.

## Code map

| Path | Contents |
|---|---|
| `src/main.cpp` | global services, mutexes, FreeRTOS tasks |
| `src/Services/` | chiller, PWM, temperature, configuration, JSON, SD files, logs, Wi-Fi, time |
| `src/Communication/Services/` | serial transport |
| `src/Communication/Models/Requests/` | requests; state-changing ones in `Commands/` |
| `src/Communication/Models/Responses/` | response envelope and data classes |
| `src/Communication/Models/Configurations/` | one class per configuration section |
| `src/Models/` | sensors, PWM devices, relay, button, enums |
| `Configuration.json`, `Requests/` | example configuration and example messages |
| `test/` | unit tests: one `test_*` folder per spec, simulated board, `fakes/` for Arduino and libraries |
| `wokwi.toml`, `diagram.json`, `simulation/` | simulated device, its configuration, custom parts and test scenarios |

## Rules that are easy to break

**Mutexes.** Always take them in this order, and release in reverse:
setup → communication → chiller → Wi-Fi → log. `readCommunicationDataTask` takes all five,
so any other order can deadlock. Request handlers already run with all five held: never
take a mutex inside `invoke()`, and keep it short.

**Task stacks** are 4096 bytes. Keep large buffers and JSON documents on the heap
(`DynamicJsonDocument`), not in local arrays.

**Services are replaced at runtime.** Applying a configuration creates new temperature, PWM,
chiller, Wi-Fi, time and log services and deletes the old ones. Use the global pointers each
time, never keep a copy, and free everything in `clear()` or the destructor.

**Memory ownership** (raw pointers):
- `sendResponse(response)` deletes the response and its data. Do not use it afterwards.
- `RequestService` calls `invoke()`, `clear()`, then deletes the request.
- `Configuration::init(...)` copies the section objects and deletes the ones passed in.
- Do not store `c_str()` of a local or by-value `String`. Store the `String`.
- Check for `nullptr` before using a configuration: reading it from the SD card can fail.

**JSON sizes are calculated by hand.** Each serializable class sets its size from
`_payloadSize` (`JSON_OBJECT_SIZE(number of fields)`) plus `JSON_STRING_SIZE` for each
string, and `JsonHelper::getFloatJsonSizeWorkaround` for floats in configuration classes.
If you add a field and forget this, ArduinoJson silently drops data.

**Missing JSON keys do not fail.** Numbers become 0, booleans false, and a missing string
becomes the text `"null"`. Handle this wherever a wrong default would be unsafe.

**Hardware limits.** The PC voltage pin must stay below 3.6 V. Potentiometer output must stay
between `MinPotentiometerValue` and `MaxPotentiometerValue`.

## Conventions

- Namespaces follow folders: `Services`, `Models`, `Communication::Models::Requests::Commands`.
- Classes and files in PascalCase, methods in camelCase, private fields `_camelCase`,
  JSON keys in PascalCase. Indentation is mostly tabs, some files use 4 spaces: match the file.
- Headers use `#pragma once` plus an include guard. Forward-declare services and use `extern`
  for global service pointers to avoid circular includes.
- Enums are `.cpp` files that are included directly. `RequestType.cpp` and `ResponseType.cpp`
  have no include guard, so including one twice in the same file breaks the build.
- RTTI is enabled on purpose (`build_unflags = -fno-rtti`) because `dynamic_cast` is used.

## Git

Full rules are in `CONTRIBUTING.md`.

- **Branch** from an up-to-date `develop`: `<type>/<task number>-<short-description>`, for
  example `feat/12-fan-status-request`. Never commit directly to `develop` or `main`.
- **Commits** follow [Conventional Commits 1.0.0](https://www.conventionalcommits.org/en/v1.0.0/),
  with the task number in a footer: `Refs: #12`. Put it in the same footer block as any
  `Co-Authored-By` line.
- **Pull requests** go into `develop`.
- The task number is the GitHub issue number. If you don't know it, ask. Never invent one.

## Skills

- `add-request`: add a serial request or command
- `add-config-option`: add or change a configuration option
- `verify-firmware`: build, compare size, and prepare the board checklist
