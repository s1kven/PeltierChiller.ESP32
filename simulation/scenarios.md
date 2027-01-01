# Test scenarios

Run these in the Wokwi simulator. How to start it, send requests and change the card is in
[CONTRIBUTING.md](../CONTRIBUTING.md#simulation). Write the results in the pull request.

Unless a step says otherwise, start the simulation again before each scenario and wait
10 seconds. The start values are:

| Input | Value |
|---|---|
| Room (DS18B20 and BME280) | 25 °C, 50 %, 101325 Pa |
| PC case | 30 °C |
| Cold circuit | 21 °C, which is exactly the target temperature |
| Hot circuit | 29 °C |
| PC voltage | 0 V |

Scenarios 10, 21 and 23 need a long request. See CONTRIBUTING.md for how to send it.

The potentiometer value is shown in the Wokwi chip console. "Chiller LEDs" are `ChillerPs` and
`Chiller`.

## Startup

| # | Steps | Expected | Spec |
|---|---|---|---|
| 1 | Start the simulation | `ResponseType` 100 with `Success` true, then types 1 and 2 about every 2 s | serial-protocol: Startup configuration report, Periodic status |
| 2 | Look at a type 1 response | Targets 3, 1, 2, 4 with 21, 25, 30 and 29 °C, then the NTC with `Target` 0, then the BME280 with 25 °C, 50 % and about 101325 Pa | temperature-sensing: Configured sensors |
| 3 | Start with an empty card | `ResponseType` 100 with `Success` false again and again, chiller LEDs off | configuration: No control before a configuration is applied |
| 4 | Start with the broken configuration | Same as 3 | serial-protocol: Startup configuration report |

## Chiller states

| # | Steps | Expected | Spec |
|---|---|---|---|
| 5 | Turn the PC voltage up slowly, then down | Both chiller LEDs turn on at about 27 % of the slider and off below it | chiller-control: Follow the PC power state |
| 6 | Hold the power button for 3 s and release it. Turn the PC voltage up while `PowerSignal` is on | Chiller LEDs on and `PowerSignal` on for about 3 s. The chiller stays on afterwards | chiller-control: Start the PC |
| 7 | Same as 6, but leave the PC voltage at 0 | The chiller turns off when `PowerSignal` turns off | chiller-control: Follow the PC power state |
| 8 | Turn the PC voltage up. Press the button for 1 s, then turn the PC voltage down | `PowerSignal` on for about 1 s. The chiller stays on until the voltage is down | chiller-control: Power button while the PC is on |
| 9 | Turn the PC voltage up. Press the button for 1 s, wait, and press it again | `PowerSignal` turns on both times and the chiller stays on | chiller-control: Power button while the PC is on |
| 10 | Set the cold circuit to 25 °C, send `requests/CoolFirst.json`, wait 10 s, and press the button for 1 s. After 10 s, set the cold circuit to 20 °C | Chiller LEDs on, `PowerSignal` off and potentiometer value 130. `PowerSignal` turns on after the change to 20 °C | chiller-control: Start the PC |

## Cooling power

Wait 10 seconds after each change.

| # | Steps | Expected | Spec |
|---|---|---|---|
| 11 | Change nothing | Potentiometer value 45 | chiller-control: Cooling power control |
| 12 | Set the cold circuit to 18 °C | Potentiometer value 10 | chiller-control: Potentiometer limits |
| 13 | Set the cold circuit to 31 °C | Potentiometer value 130, and the cold circuit stays at 31 °C | chiller-control: Potentiometer limits |

## Fan

| # | Steps | Expected | Spec |
|---|---|---|---|
| 14 | Change nothing (ΔT is 4 °C) | About 1050 RPM (35 %) | pwm-control: Load curve |
| 15 | Set the hot circuit to 26 °C (ΔT is 1 °C) | 0 RPM | pwm-control: Below the first point |
| 16 | Set the hot circuit to 31 °C (ΔT is 6 °C) | About 1500 RPM (50 %) | pwm-control: Load curve |
| 17 | Set the hot circuit to 45 °C (ΔT is 20 °C) | About 3000 RPM (100 %) | pwm-control: Load curve |
| 18 | Set the cold circuit to 31 °C | About 3000 RPM, because the chiller load is above 60 % | pwm-control: Full speed at high chiller load |

## Serial requests

Do 19-23 one after another, without a new start.

| # | Steps | Expected | Spec |
|---|---|---|---|
| 19 | Send `{"RequestType":21}`, then `{"RequestType":20}` | Types 21 and 20 with the simulation configuration | serial-protocol: Read the main configuration, Read the SD card configuration |
| 20 | Send `{"RequestType":` | `ResponseType` 101 with `Success` false. Status messages continue | serial-protocol: Invalid requests |
| 21 | Send `requests/CoolFirst.json` | `ResponseType` 53 with `Success` true. Status messages continue with the same sensors | serial-protocol: Apply a temporary configuration |
| 22 | Send `{"RequestType":54}` | `ResponseType` 54 with `Success` true | serial-protocol: Return to the main configuration |
| 23 | Send `requests/CoolFirst.json` with `RequestType` 52 and `TargetTemperature` -8 | `ResponseType` 52 with `Success` false and "Failed write configuration to SD.", because of a [limit of the simulated card](../CONTRIBUTING.md#limits-of-the-simulated-card). On a real board `Success` is true, and type 21 returns -8 | serial-protocol: Update and apply the stored configuration |
| 24 | Start the simulation again and send `{"RequestType":21}` | `TargetTemperature` is -4 again | simulation: Same start every time |
| 25 | Send `{"RequestType":50}` | The device restarts and sends `ResponseType` 100 | serial-protocol: Soft reset |

## Wi-Fi and log files

| # | Steps | Expected | Spec |
|---|---|---|---|
| 26 | Run for more than 40 s, stop, and open the card files | One file in `Logs`, named with the UTC time of the start. The first 512 bytes are empty, because of the same limit as in 23 | logging: Log file at startup |
