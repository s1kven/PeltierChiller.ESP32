---
name: add-request
description: Add or change a serial request or command in the PeltierChiller firmware. Use when the user wants the PC to ask the ESP32 for data or tell it to do something over serial, or mentions a new RequestType, ResponseType, request class or command class.
---

# Add a serial request or command

A **request** reads something and changes nothing. A **command** changes state.

## 1. Agree on the spec first

This changes the serial protocol, so it needs an OpenSpec change against `serial-protocol`
that the user has approved. If there is none, use `openspec-propose` first. The proposal
must settle:

- the type number and name
- the `Data` it receives and returns
- whether it works before the main configuration is ready
- every failure and its `ErrorMessage`

## 2. Pick the number

Use the same number in both enums:

| Range | Use |
|---|---|
| 1-19 | configuration file and periodic status |
| 20-49 | requests |
| 50-99 | commands |
| 100+ | errors |

## 3. Change the code

Copy the closest existing class: `SdConfigurationRequest` for a request that returns data,
`ResetTempConfigurationCommand` for a command without data, `UpdateTempConfigurationCommand`
for a command that receives a configuration.

1. `src/Communication/Enums/RequestType.cpp` and `ResponseType.cpp`: add the value.
2. `src/Communication/Models/Requests/` (request) or `Requests/Commands/` (command): add the
   `.h` and `.cpp`, with `invoke()`, `clear()` and `isIndependentToConfig()`.
3. `src/Communication/Models/Responses/ResponsesData/`: add a data class only if no existing
   one fits.
4. `src/Services/JsonService.h` and `.cpp`: include the header, declare and write the private
   `deserialize...` method, and add a `case` to `deserializeRequestByType`.
5. `Requests/` or `Requests/Commands/`: add a sample JSON file.
6. `README.md`: add it to the "Commands" section.

## 4. Check these before building

- `invoke()` sends exactly one response on every path, including failures. `SoftResetCommand`
  is the only exception.
- `isIndependentToConfig()` returns `true` only if it works when no configuration was loaded.
- Pointers that can be `nullptr` are checked. `getSdConfiguration()` returns `nullptr` when the
  file cannot be read, and `getConfiguration()` does before the first successful read.
- The response is not used after `sendResponse()`, which deletes it.
- A response data class deletes in `clear()` only what it owns. Sensor and PWM lists belong to
  their services.
- Data returned from the running configuration is a copy (`getConfigurationDeepCopy`), because
  the response deletes its data.
- `invoke()` takes no mutex and does no long waiting: it runs with all mutexes held.
- JSON sizes include every field and string.

## 5. Finish

Use `verify-firmware`. For the board checklist, include the normal case, each failure, and
sending it before the configuration is ready.
