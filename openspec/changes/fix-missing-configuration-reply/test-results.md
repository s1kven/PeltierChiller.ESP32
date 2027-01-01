# Test results

28 December 2026. **Nothing was run on a board or in the simulator.**

## Unit tests and build

| Check | Result |
|---|---|
| `pio test -e native` | 97 tests passed, 8 of them new, with the memory checks on |
| New tests before the fix | 5 stopped at the null pointer and 1 got `Success` true for a rejected file. The other 2 check behaviour that does not change, and passed |
| Without the line that keeps the start conditions | the test for the temporary configuration fails, as it should |
| `pio run` | succeeds, no new warnings from `src/`. RAM 47712 bytes (unchanged), flash 942373 → 942821 bytes |
| `openspec validate --all` | passed |

Temporary tests, not in the repository:

- **Memory:** 100 requests 20 and 100 startup reads for a missing, malformed or rejected file and for
  `RequestType` 20, 51, 53 and 99. No growth. Before the fix, types 51 and 53 lost about 1.5 KB per
  read.
- **Together with pull requests 20, 21 and 23:** they merge without conflicts and all 114 tests pass.
  This includes request 21 after a startup with a missing or malformed file, which cannot be tested
  on this branch alone because of issue #10.

## Still to check in the simulator

- [ ] Start with an empty card (scenario 3), send `{"RequestType":20}` and `{"RequestType":21}`
- [ ] Start with the broken configuration (scenario 4) and send the same requests
- [ ] Scenario 19: both requests with a valid configuration return it as before

The expected replies are the same as on the board.

## Still to check on a board

Do steps 1 to 4 when the board is not cooling a running PC.

- [ ] 1. Start **without an SD card**. Send `{"RequestType":20}`, then `{"RequestType":21}`: types 20 and 21 with `Success` false, `Data` null and the text from the spec. The reports with type 100 continue and the device does not restart
- [ ] 2. In the same state, send a temporary configuration (53): the device starts with it. Request 21 still answers `Success` false
- [ ] 3. Start with a file that is not valid JSON, and with one that has `RequestType` 53: same replies as in step 1. Leave the second one running for at least 10 minutes without a restart
- [ ] 4. Start with a file without `TemperatureSensors`: request 20 returns the file, request 21 answers `Success` false. Send request 53: the chiller stays off
- [ ] 5. Start with a valid configuration: requests 20 and 21 return it completely, as before
- [ ] 6. While it runs, send requests 20 and 21 repeatedly for at least 30 minutes: no restart, and status messages, chiller and fans continue
- [ ] 7. While it runs, remove the card and send both requests: 20 answers `Success` false and 21 returns the configuration. The device does not restart
