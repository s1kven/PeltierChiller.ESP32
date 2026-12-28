# chiller-control Specification

## Purpose

Defines how the device switches the chiller, controls its cooling power, detects whether
the PC is on, and passes power button presses on to the PC.

How temperatures are measured is in `temperature-sensing`. Fans and pumps are in
`pwm-control`.

### Pins

| Configuration key | Direction | Meaning |
|---|---|---|
| `Pins.PowerButton` | input with pull-up | LOW while the user holds the power button |
| `Pins.PowerSignal` | output | HIGH presses the power button of the PC |
| `Pins.ChillerPsSignal` | output | HIGH turns on the power supply of pumps and fans |
| `Pins.ChillerSignal` | output | HIGH turns on the power supply of the Peltier modules |
| `Pins.PcVoltage` | analog input | PC supply voltage after the resistor divider, below 3.6 V |

The digital potentiometer that sets the cooling power is on the I2C bus (SDA GPIO 21,
SCL GPIO 22).

### States

`ChillerPsSignal` and `ChillerSignal` always have the same level.

| State | Both chiller outputs | Next state |
|---|---|---|
| off | LOW | starting, when a button press is registered; running, when the PC voltage is above the threshold |
| starting | HIGH | running, when the press has been passed on to the PC or when the PC was turned on in another way; off, when the start is cancelled |
| running | HIGH | stopping, when a button press is registered; off, when the PC voltage is below the threshold |
| stopping | HIGH | off, when the PC voltage is below the threshold |

## Requirements

### Requirement: PC voltage
The device SHALL calculate the PC voltage as
`pin voltage * (VoltmeterR1 + VoltmeterR2) / VoltmeterR2`.

#### Scenario: Divider for a 12 V line
- **GIVEN** `VoltmeterR1` is 1000 and `VoltmeterR2` is 150
- **WHEN** the voltage on the pin is 1.5 V
- **THEN** the PC voltage is 11.5 V

### Requirement: Follow the PC power state
Except while it is starting the PC, the device SHALL turn the chiller on when the PC voltage
is above `VoltmeterThreshold`, and off when it is below.

#### Scenario: PC is already on
- **GIVEN** the state is off
- **WHEN** the PC voltage is above the threshold
- **THEN** both chiller outputs become HIGH without a button press

#### Scenario: PC turns off
- **GIVEN** the state is running or stopping
- **WHEN** the PC voltage falls below the threshold
- **THEN** both chiller outputs become LOW

### Requirement: Power button
The device SHALL register a press that is longer than `Timers.ButtonMinPressTime` when the
button is released, and SHALL remember how long it was held.

#### Scenario: Button is held and released
- **GIVEN** `Timers.ButtonMinPressTime` is 20
- **WHEN** the user holds the button for 300 ms and releases it
- **THEN** a press of about 300 ms is registered on release

### Requirement: Start the PC
When a press is registered in the off state, the device SHALL turn on both chiller outputs
and hold `PowerSignal` HIGH for as long as the user held the button. The PC voltage SHALL be
ignored until this is finished.

#### Scenario: Start immediately
- **GIVEN** `StartupPcAfterFeatTargetTemperature` is false
- **WHEN** a press is registered in the off state
- **THEN** the chiller turns on and the press is passed on to the PC at once

#### Scenario: Cool first
- **GIVEN** `StartupPcAfterFeatTargetTemperature` is true
- **AND** the cold circuit is warmer than the target temperature
- **WHEN** a press is registered in the off state
- **THEN** the chiller turns on and `PowerSignal` stays LOW
- **AND** the potentiometer is set to `MaxPotentiometerValue` within `ComputePidDelay` milliseconds
- **AND** the press is passed on to the PC when the cold circuit temperature is at or below the target temperature

#### Scenario: Cool first without a measurement
- **GIVEN** `StartupPcAfterFeatTargetTemperature` is true
- **AND** a cold circuit sensor, or with `ChillerType` 2 or 3 a room sensor, has not been measured yet or is a DS18B20 or BME280 that is not connected
- **WHEN** a press is registered in the off state
- **THEN** the chiller turns on and `PowerSignal` stays LOW
- **AND** the press is passed on to the PC when all these sensors have been measured and the cold circuit temperature is at or below the target temperature

### Requirement: Power button while the PC is on
When a press is registered in the running state, the device SHALL hold `PowerSignal` HIGH
for as long as the user held the button, and SHALL keep the chiller on until the PC voltage
falls below the threshold.

#### Scenario: PC shuts down
- **GIVEN** the state is running
- **WHEN** the user presses the button and the PC shuts down
- **THEN** the chiller stays on during the shutdown
- **AND** turns off when the PC voltage falls below the threshold

#### Scenario: PC ignores the press
- **GIVEN** the state is running
- **WHEN** the user presses the button and the PC stays on
- **THEN** the chiller stays on
- **AND** the next press is also passed on to the PC

### Requirement: Target temperature
The device SHALL calculate the target temperature of the cold circuit from `ChillerType`.

| `ChillerType` | Target temperature |
|---|---|
| 1 | `TargetTemperature` |
| 2 | room temperature + `TargetTemperature` |
| 3 | dew point of the room + `TargetTemperature` |

#### Scenario: Fixed temperature
- **GIVEN** `ChillerType` is 1 and `TargetTemperature` is 18
- **WHEN** the room temperature changes
- **THEN** the target temperature stays 18 °C

#### Scenario: Difference from room temperature
- **GIVEN** `ChillerType` is 2 and `TargetTemperature` is -4
- **WHEN** the room temperature is 25 °C
- **THEN** the target temperature is 21 °C

#### Scenario: Difference from dew point
- **GIVEN** `ChillerType` is 3 and `TargetTemperature` is 2
- **WHEN** the dew point of the room is 14 °C
- **THEN** the target temperature is 16 °C

### Requirement: Cooling power control
In every state except starting, the device SHALL calculate the potentiometer value every
`ComputePidDelay` milliseconds:

- `error = target temperature - cold circuit temperature`
- `integral = previous integral + error * Dt`, limited to `MinIntegral`..`MaxIntegral`
- `derivative = (error - previous error) / Dt`
- `value = whole part of (error * Kp + integral * Ki + derivative * Kd) + PidRatio`

`Dt` is the configured number, not the measured time between calculations.

#### Scenario: Cold circuit is 1 °C too warm
- **GIVEN** `Kp` -50, `Ki` -0.1, `Kd` -100, `Dt` 20, `PidRatio` 45, and integral limits of -450 and 450
- **AND** the previous integral is 0 and the previous error is -1
- **WHEN** the target is 21 °C and the cold circuit is 22 °C
- **THEN** the potentiometer value is 97

### Requirement: Potentiometer limits
The device SHALL limit the potentiometer value to
`MinPotentiometerValue`..`MaxPotentiometerValue`, and SHALL write it as one byte to
register 0 of the potentiometer at I2C address `PotentiometerAddress`.

#### Scenario: Value is too high
- **GIVEN** `MaxPotentiometerValue` is 130
- **WHEN** the calculated value is 149
- **THEN** the device writes 130

#### Scenario: Value is too low
- **GIVEN** `MinPotentiometerValue` is 10
- **WHEN** the calculated value is -55
- **THEN** the device writes 10

### Requirement: Chiller load
After each calculation the device SHALL set the chiller load to
`potentiometer value / MaxPotentiometerValue * 100`, without the fraction. `pwm-control`
uses this value.

#### Scenario: Half load
- **GIVEN** `MaxPotentiometerValue` is 130
- **WHEN** the potentiometer value is 65
- **THEN** the chiller load is 50 %
