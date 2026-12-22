---
name: add-config-option
description: Add, rename or change an option in the PeltierChiller Configuration.json. Use when the user wants a new setting, a new configuration section, a changed default or type, or validation of a configuration value.
---

# Add or change a configuration option

The configuration is read from the SD card and is also sent over serial, so one option touches
the model, the parser, the examples and the README.

## 1. Agree on the spec first

This changes the configuration format, so it needs an approved OpenSpec change. If there is
none, use `openspec-propose` first. The proposal must settle:

- the JSON key, type, unit and allowed range
- what happens when the key is missing, because users have older files on their SD cards
- whether a wrong value is unsafe and must be rejected

## 2. Add a field to an existing section

1. `src/Communication/Models/Configurations/<Section>Configuration.h` and `.cpp`: private field,
   `init(...)` parameter, getter, and a line in `createPayload()`.
2. Same class: raise the number in `_payloadSize`, add `JSON_STRING_SIZE(length)` for a string,
   or raise the `getFloatJsonSizeWorkaround` count for a float.
3. `src/Services/JsonService.cpp`: read the key in the section's `deserialize...` method and pass
   it to `init(...)`.
4. The service that uses it: read it in the constructor.

## 3. Add a new section

Do step 2 for a new class (copy `LogConfiguration`), then also:

1. `Configuration.h` and `.cpp`: pointer field, `init(...)` parameter, copy, size, deletion of
   the passed pointer, getter, `createPayload()`, and deletion in `clear()`.
2. `Configuration.h`: recount `_payloadSize`. It currently says 11, but the object already has 13
   top-level keys, so do not just add one.
3. `JsonService.h` and `.cpp`: declare and write the new `deserialize...` method and call it from
   `deserializeConfiguration`.
4. `ConfigurationService::initConfiguration`: pass the section to its service. A new service also
   needs a global in `main.cpp` and the same create, swap and delete steps as the others.

## 4. Handle missing and unsafe values

- A missing number becomes 0, a missing boolean false, and a missing string the text `"null"`.
  Set a default in `JsonService` when that is not acceptable.
- If a wrong value could damage hardware or stop cooling, reject it in
  `ConfigurationService::validateConfiguration` with a clear message.
- `validateConfiguration` does not run for `updateTempConfiguration`, so also limit the value in
  the service when it matters for safety.

## 5. Update every example

- `Configuration.json`
- `Requests/Commands/UpdateConfiguration.json`
- `Requests/Commands/UpdateAndApplyConfiguration.json`
- `Requests/Commands/UpdateTempConfiguration.json`
- the numbered option list in `README.md`

Never put a real Wi-Fi name or password in these files.

## 6. Finish

Use `verify-firmware`. For the board checklist, include: an old file without the new key, the new
key with a valid value, the new key with an invalid value, and an `sdConfiguration` request
(`{ "RequestType": 20 }`) to confirm the value is returned complete.
