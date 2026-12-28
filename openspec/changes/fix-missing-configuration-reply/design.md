# Design

## Context

See `proposal.md` for the problem. These facts shape the fix:

- `ConfigurationService::getSdConfiguration` and `getConfiguration` already return `nullptr` when
  there is no configuration. Only the two requests do not check it.
- At startup `readConfigurationFromSd` stores a rejected configuration in `_currentConfiguration`.
  The fix for issue #16 kept this only because request 21 could not handle a missing one.
- While the file is rejected, `trySetupConfigTask` in `main.cpp` reads it again every 100 ms. Each
  time, replacing the stored configuration also sets `_isInit` to false. So a temporary
  configuration (request 53) does not start the device in this case.

## Goals / Non-Goals

**Goals:**

- No null pointer in requests 20 and 21.
- The conditions under which the device starts to control the chiller stay the same.

**Non-Goals:**

- Changes to `JsonService`, `ErrorRequest` or `main.cpp`. Other open pull requests change them.

## Decisions

### Check in the requests

Each request checks the pointer and sends `Response(responseType, message)`, which already exists
and sets `Success` false and `Data` null. `getConfigurationDeepCopy` does not change: the only
caller checks first.

### Fixed error texts

The texts are fixed. The alternative for request 20 was the parser error followed by the file
content, as in the startup report. A damaged file can still contain the Wi-Fi password and can be
long, and the startup report already gives this detail. It would also depend on `ErrorRequest`,
which pull request 23 changes.

### Do not store a rejected configuration

`readConfigurationFromSd` deletes a rejected configuration in every case, so `getConfiguration`
returns only a valid one or `nullptr`. This is what the fix for issue #16 already does once a main
configuration is in use.

The alternative was to keep returning the rejected one from request 21. But `Success` true with a
configuration that the device does not use is misleading, and request 20 returns the same file.

### Keep the start conditions

When a configuration is rejected and no main configuration is in use, `readConfigurationFromSd`
sets `_isInit` to false itself. Without this line, a temporary configuration would start the
chiller in a case where it does not today. The `configuration` spec promises that start only when
the file is missing or is not valid JSON.

### Free a request that is not used

This was found during the implementation. When the file has another known `RequestType`, for example
because an example command was copied to the card, both functions that read the file created the
request and never deleted it. In the unit tests, types 51 and 53 lost about 1.5 KB on every read.
At startup the file is read every 100 ms.

Both functions now delete this request. `UpdateTempConfigurationCommand` hands its configuration
over when it is carried out, so it only deletes the configuration if that did not happen.

## Risks / Trade-offs

- **A program that reads the serial port uses `Data` without checking `Success`.** → The response
  envelope in the spec already says that `Data` is null when `Success` is false.
- **A temporary configuration sent in the first 100 ms, before the first read of a rejected file.**
  Today the device starts with it, because nothing is stored yet. After the fix it is ignored, as
  at any later moment. → Accepted: it is not useful to depend on this timing.
- **The unit tests replace the SD card library.** → Starting without a card has to be checked on a
  board.
- **Reading a malformed file at startup cannot be tested on this branch.** The startup report uses
  freed memory (issue #10), which stops the test run. → It was tested together with pull request 23,
  see `test-results.md`.
