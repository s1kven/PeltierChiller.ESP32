# Test results

First run of `simulation/scenarios.md` on 22 December 2026, with `wokwi-cli` 0.29.1 and the
unmodified firmware. To save simulator time, several scenarios were combined, some timers were
shortened, and button presses were 0.4-0.5 s instead of 1-3 s. Starting the simulation in VS Code
was confirmed separately.

| # | Result | Measured |
|---|---|---|
| 1 | pass | `ResponseType` 100 with `Success` true, then status messages |
| 2 | pass | 21, 25, 30, 29 °C, NTC 22.08 °C, BME280 25 °C, 50 %, 101325 Pa |
| 3, 4 | pass | `Success` false repeatedly, all outputs LOW |
| 5 | pass | on between 25 % and 29 % of the slider, off at 0 % |
| 6 | pass | chiller stays on after `PowerSignal` |
| 7 | pass | chiller off 10 ms after `PowerSignal` |
| 8 | pass | chiller off after the PC voltage dropped |
| 9 | pass | both presses passed on, chiller stays on |
| 10 | pass | value 130 and `PowerSignal` LOW until the cold circuit was at 20 °C |
| 11, 12, 13 | pass | 45, 10 and 130 |
| 14 | pass | 1042-1057 RPM |
| 15 | pass | 0 RPM |
| 16 | pass | 1477 RPM |
| 17, 18 | pass | 2991-3017 RPM and 2958-3020 RPM |
| 19 | pass | types 21 and 20 returned the configuration |
| 20 | **differs** | the error message does not contain the received text |
| 21, 22 | pass | types 53 and 54 with `Success` true |
| 23 | **differs** | type 52 with `Success` false: "Failed write configuration to SD." |
| 24 | pass | `TargetTemperature` is -4 after a new start. Saving failed in 23, so there was no changed file to discard |
| 25 | pass | the device restarted and read the configuration again |
| 26 | **differs** | the name has the UTC time, but the first 512 bytes of the file are empty |

## Seen outside the scenarios

Not investigated further yet:

- The device can hang at startup when `readCommunicationDataTask` runs on the same core as
  `setup()`. Reproduced with the simulated CPU limited to 4 and 6 MHz.
- After a new configuration is applied, the potentiometer was set to its maximum for one
  calculation, although the temperatures were at the target.
- From reading the code only: a power button press before the first calculation of the target
  temperature, and presses shorter than `ButtonMinPressTime`.
