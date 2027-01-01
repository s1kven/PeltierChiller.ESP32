# Proposal

## Why

Requests 51 and 52 empty `/Configuration.json` before they write the new content (GitHub issue #33).
If the write fails or the power is lost, the only copy is gone. After the next restart the chiller is
not controlled, and 51 and 52 are rejected, so the file cannot be repaired over serial.

This was measured with the real file code and an emulated SD card on a computer. It has not been
seen on a board.

## What Changes

- A save first keeps the previous configuration in a second file, `/CONFIG.BAK`. Only then is
  `/Configuration.json` changed. After a successful save `/CONFIG.BAK` is emptied, but stays on the
  card.
- After writing, the content is read back from the card and compared. Today only the number of
  written bytes is checked, so a card that loses data reports success.
- If a save fails or the power is lost at any moment, the card still has either the previous or the
  new configuration. The device starts with it, request 20 returns it, and 51 and 52 keep working.
- `/CONFIG.BAK` is used only after an unfinished save. A file that was broken or deleted by hand is
  reported as today.
- Reading a file ends when the card stops answering. Today the device hangs in an endless loop, with
  the chiller control stopped. When the card answers again, requests and logs work without a restart.

The replies and the format of `Configuration.json` do not change.

**Different from the issue:** the issue suggests writing the *new* configuration to the second file
and then replacing the old file. With the SD card library this can still lose the configuration
when the power fails, see `design.md`. So the second file holds the *previous* one.

Out of scope:

- Why writing fails in the simulator (issue #14), and log files.
- Request 52 with a configuration that fails validation: it still replaces the file, as the spec
  says.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `configuration`: new requirements for what is on the card during and after a save, and for which
  file is used after an unfinished one.
- `serial-protocol`: requests 51 and 52 keep the previous configuration when the write fails.

## Impact

- **Changed files:** `FileService`, `ConfigurationService`, `UpdateConfigurationCommand`, tests in
  `test/`, and `README.md` (one note about `CONFIG.BAK`).
- **SD card:** one more small file. It contains the Wi-Fi password only while a save is not finished.
  If the card is completely full, a save can fail that succeeds today, mostly the first one.
- **Time:** a save takes longer, by estimate about 0.1 s. Chiller control waits during a save, as
  today.
- **Size:** 1.3 KB more flash, no more static RAM, and about 80 bytes more stack when the
  configuration is saved or read.
- **Not changed:** `main.cpp` and the log code.
