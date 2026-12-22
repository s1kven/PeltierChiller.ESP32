---
name: verify-firmware
description: Build the PeltierChiller firmware, compare its size, and prepare a checklist for testing on the ESP32 board. Use after changing C++ code, before committing firmware changes, before archiving an OpenSpec change, or when the user asks to verify, check or test the firmware.
---

# Verify the firmware

There are no automated tests. The build proves that the code compiles and fits, nothing more.

## 1. Build

```bash
pio run
```

If `pio` is not on PATH, use `~/.platformio/penv/bin/pio run`.

- Fix every error, and every new warning from files in `src/`. The `FreeStack is not defined`
  warning comes from the SdFat library and can be ignored.
- PlatformIO only prints warnings for files it recompiles.

## 2. Compare the size

Read the `RAM:` and `Flash:` lines. To compare fairly, build the last commit in a separate
worktree instead of stashing the user's work:

```bash
git worktree add <temporary folder> HEAD
pio run -d <temporary folder>
git worktree remove --force <temporary folder>
```

Ignore flash differences of a few hundred bytes: the same code built in two folders differed by
about 500 bytes.

Tell the user if static RAM grows by more than 1 KB or flash use goes over 85%. The `RAM` figure
does not include the heap, so review new `new`, `String` and `DynamicJsonDocument` use by reading.

## 3. Review what the build cannot catch

Check the changed code against "Rules that are easy to break" in `CLAUDE.md`: mutex order, stack
use, memory ownership, null pointers, JSON sizes, and services replaced at runtime.

## 4. Check the specs

```bash
openspec validate --all
```

Compare the changed behaviour with the scenarios in the related spec.

## 5. Write the board checklist

Turn each affected spec scenario into a step: what to send or do, and what to expect. Add the
checks for the area that changed:

| Area | Also check |
|---|---|
| Serial | valid request, malformed JSON, request before configuration is ready |
| Configuration | valid file, missing file, invalid file, apply and reset a temporary configuration |
| Chiller, PID, PWM | output stays within limits, chiller turns off when the PC turns off |
| Tasks, mutexes, memory | run for at least 30 minutes with status messages and repeated requests, no restart |
| Logging, Wi-Fi, time | with Wi-Fi, without Wi-Fi, SD card removed |

## 6. Report

Say separately what was built, what was reviewed by reading, and what still needs the board.

Do not run `pio run -t upload` unless the user agrees in this conversation. The board may be
cooling a running PC.
