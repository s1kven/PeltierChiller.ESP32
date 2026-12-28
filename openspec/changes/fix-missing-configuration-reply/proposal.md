# Proposal

## Why

A request for the configuration uses a null pointer when there is none (GitHub issue #17). On a
board this is expected to restart the device, also while it is cooling a running PC. It was found
with the unit tests and has not been seen on a board.

| Request | When it happens |
|---|---|
| 20 sdConfiguration | the card cannot be read, or the file is missing, is not valid JSON or has a `RequestType` other than 1 |
| 21 currentConfiguration | no main configuration was read since the start, also while the device runs with a temporary one |

The `serial-protocol` spec accepts both requests at any time, but does not say what the reply is in
these cases.

## What Changes

- Both requests are always answered. Without a configuration, the reply has the `ResponseType` of
  the request, `Success` false, `Data` null and the reason in `ErrorMessage`.
- A main configuration that was rejected at startup, for example because it has no sensors, is no
  longer returned by request 21. Today it is returned with `Success` true, although the device does
  not use it. Request 20 still returns it, because it returns the file without checking it.
- Reading a file with another known `RequestType` no longer uses up memory. Without this, the device
  would run out of memory and restart after some time.

Replies with a valid configuration do not change.

Out of scope:

- Request 53 (temporary configuration) while the file on the card is rejected: the reply is
  `Success` true, but the device does not start with it. This was found by reading the code and
  stays as it is.
- The reports the device sends at startup (`ResponseType` 100).

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `serial-protocol`: "Read the SD card configuration" and "Read the main configuration" define the
  reply when there is no configuration. The second one also says that a rejected configuration does
  not count.

## Impact

- **Changed files:** `SdConfigurationRequest`, `CurrentConfigurationRequest`,
  `ConfigurationService.cpp`, `UpdateTempConfigurationCommand.cpp`, and tests in
  `test/test_serial/test_serial.cpp`.
- **Programs that read the serial port:** they have to check `Success` before they use `Data` of
  types 20 and 21. Until now it was always true.
- **Not changed:** `main.cpp`, the configuration format, and `README.md`, which does not describe
  requests 20 and 21.
