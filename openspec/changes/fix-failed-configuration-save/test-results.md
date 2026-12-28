# Test results

28 December 2026. **Nothing was run on a board or in the simulator.**

## Unit tests and build

| Check | Result |
|---|---|
| `pio test -e native` | 111 tests passed, 14 of them new, with the memory checks on |
| New tests before the fix | 13 failed. The other one checks a normal save, and passed |
| `pio run` | succeeds, no new warnings from `src/`. RAM 47712 bytes (unchanged), flash 942321 → 943649 bytes |
| Stack, from the compiler | 80 bytes more when the configuration is saved or read. The deepest calls are inside the SD library, as before |
| `openspec validate --all` | passed |

## Emulated SD card

The unit tests replace `FileService`. So the real `FileService.cpp`, the real SdFat 2.3 library, and
`saveConfiguration` and `readStoredConfiguration` from `ConfigurationService.cpp` were run on a
computer with an SD card emulated on the level of SPI bytes. The program is not in the repository.

There were 4 layouts (FAT16 with 512 byte clusters, FAT32 with 4 KB and 32 KB clusters, directory
entries in one or two sectors), files from 1.5 to 9 KB, and the first save on a card and a later one.

| Case | Runs | Wrong results |
|---|---|---|
| Power cut after every sector write, then a restart, new log files, another restart and a save | 854 | 0 |
| A second power cut during the next save | 5110 | 0 |
| Card rejects or loses data, one or all writes fail, one or all reads fail, a read error while loading | 9266 | 0 |
| Read error and power cut in the same save | 960 | 0 |
| Completely full card | 8 | 0 |

A result is correct when the content is completely the previous or the new configuration, `Success`
matches it, request 20 and a restart agree, and the next save works. Reading never wrote to the card.

- **Full card:** 7 saves failed and the previous configuration stayed. With 4 KB clusters, a later
  save of the same size was successful.
- **Card fails during a save and a log entry, then works again:** request 20 and the logs work again
  without a restart.
- **No card, missing file, empty card:** as before.

This emulated card follows the SD protocol. It does not show how a real card behaves when it loses
power, and exFAT was not tested.

## Still to check in the simulator

- [ ] Scenario 23: requests 51 and 52. Writing the configuration fails there (issue #14). Expected now: `Success` false, and request 20 still returns the previous configuration

## Still to check on a board

The card has to work first. Use a copy of its files, and do steps 3 to 6 when the board is not
cooling a running PC.

- [ ] 1. Send a changed configuration with request 51: `Success` true, request 20 returns it, request 21 the old one. After a restart, 21 returns it too. On a computer, `Configuration.json` is complete and `CONFIG.BAK` has 1 byte
- [ ] 2. The same with request 52. Note the time until the reply, before and after this change. Chiller, fans and status messages continue
- [ ] 3. Disconnect the power right after sending request 51, at least 20 times with different delays. Every time the device starts with the old or the new configuration and accepts the next request 51
- [ ] 4. Copy the files `Configuration.json` with the single character `{` and `CONFIG.BAK` with a complete configuration to the card: the device starts with it. Request 51 makes `Configuration.json` complete again
- [ ] 5. With a complete `CONFIG.BAK`, start with a `Configuration.json` that is not valid JSON, and once without the file: type 100 with `Success` false, the chiller stays off
- [ ] 6. Fill the card completely, without `CONFIG.BAK` on it, and send request 51: `Success` false, request 20 returns the previous configuration, also after a restart
- [ ] 7. Remove the card while the device runs and send requests 20 and 51: `Success` false, no restart, and chiller and fans continue
- [ ] 8. Send requests 20 and 51 again and again for at least 30 minutes, with logging on: no restart, and the log file is complete
