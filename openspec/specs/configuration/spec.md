# configuration Specification

## Purpose

Defines the configuration of the device: where it is stored, its structure, how missing
values are treated, what is validated, and what happens when a configuration is applied.

The commands that read and change the configuration are in `serial-protocol`. The effect
of each value is in the spec named in the tables below.

All times are in milliseconds, resistances in ohms and temperatures in °C, unless a table
says otherwise.

### General values

| Key | Type | Spec |
|---|---|---|
| `Pins.PowerButton`, `Pins.PowerSignal`, `Pins.ChillerPsSignal`, `Pins.ChillerSignal`, `Pins.PcVoltage` | GPIO number | chiller-control |
| `ChillerType` | 1, 2 or 3 | chiller-control |
| `TargetTemperature` | decimal | chiller-control |
| `VoltmeterThreshold` | decimal, volts | chiller-control |
| `VoltmeterR1`, `VoltmeterR2` | integer | chiller-control |
| `StartupPcAfterFeatTargetTemperature` | boolean | chiller-control |

### `ChillerSettings` and `Timers`

| Key | Type | Spec |
|---|---|---|
| `ChillerSettings.PotentiometerAddress` | integer, I2C address | chiller-control |
| `ChillerSettings.MaxPotentiometerValue`, `ChillerSettings.MinPotentiometerValue` | integer | chiller-control |
| `ChillerSettings.Kp`, `Ki`, `Kd`, `Dt`, `PidRatio`, `MinIntegral`, `MaxIntegral` | decimal | chiller-control |
| `ChillerSettings.ComputePidDelay` | integer | chiller-control |
| `Timers.ButtonMinPressTime` | integer | chiller-control |
| `Timers.CommunicationDelay` | integer | serial-protocol |
| `Timers.TemperatureSensorsRequestDelay` | integer | temperature-sensing |
| `Timers.UpdatePwmDelay` | integer | pwm-control |

### `TemperatureSensors`

Every sensor in an `Items` array also has `Name` (string) and `Target` (0-4).

| Key | Type | Spec |
|---|---|---|
| `BME280.Items[].Address` | integer, I2C address | temperature-sensing |
| `NTC.AdcResolution` | integer, bits | temperature-sensing |
| `NTC.Items[].Address` | GPIO number | temperature-sensing |
| `NTC.Items[].Resistance`, `ResistanceNTC`, `BCoefficient` | integer | temperature-sensing |
| `NTC.Items[].BaseTemperature` | whole degrees | temperature-sensing |
| `NTC.Items[].SupplyVoltage` | decimal, volts | temperature-sensing |
| `DS18B20.Pin` | GPIO number | temperature-sensing |
| `DS18B20.TemperaturePrecision` | integer, bits | temperature-sensing |
| `DS18B20.Items[].Address` | array of 8 integers | temperature-sensing |

### `PWMs`, `Wifi` and `Log`

| Key | Type | Spec |
|---|---|---|
| `PWMs[].Tacho`, `PWMs[].PWM` | GPIO number | pwm-control |
| `PWMs[].Name` | string | pwm-control |
| `PWMs[].SetToMaxWhenChillerLoad` | integer, percent, or -1 | pwm-control |
| `PWMs[].Value[].Temperature` | decimal | pwm-control |
| `PWMs[].Value[].Load` | integer, percent | pwm-control |
| `PWMs[].ControlType` | 0-3 | pwm-control |
| `Wifi.SSID`, `Wifi.Password`, `Wifi.NtpServer` | string | connectivity |
| `Wifi.ReconnectionTimeout` | integer | connectivity, logging |
| `Log.IsEnabled` | boolean | logging |
| `Log.Delay` | integer | logging |
| `Log.CreateNewLogTime` | string, `HH:MM:SS` | logging |
| `Log.LogExpiration` | integer, days | logging |

## Requirements

### Requirement: Configuration file
The device SHALL keep its main configuration in the file `/Configuration.json` on the
microSD card. The file SHALL be a JSON object with `RequestType` 1 and the configuration in
`Data`.

#### Scenario: File is read
- **GIVEN** the card contains a valid `/Configuration.json`
- **WHEN** the device starts
- **THEN** it applies the configuration from `Data`

#### Scenario: Different request type
- **WHEN** the file is valid JSON but its `RequestType` is not 1
- **THEN** the configuration is not applied
- **AND** the device reports the failure as described in `serial-protocol`

### Requirement: Missing and unknown keys
The device SHALL accept a configuration with missing keys. A missing number SHALL be read
as 0, a missing boolean as false and a missing string as the text `null`. Unknown keys
SHALL be ignored.

#### Scenario: Sensor type is not used
- **WHEN** `TemperatureSensors` has no `BME280`, `NTC` or `DS18B20` object
- **THEN** the device runs without sensors of that type

#### Scenario: Boolean is missing
- **WHEN** the configuration has no `StartupPcAfterFeatTargetTemperature`
- **THEN** the device behaves as if it were false

#### Scenario: File is rewritten by a command
- **WHEN** a command writes a received configuration to the card
- **THEN** missing keys are written with the values above
- **AND** unknown keys are not written

### Requirement: Validation
When the device reads the configuration in order to apply it, it SHALL check that the
sensors needed by the selected `ChillerType` are configured, and SHALL reject the
configuration at the first failed check. Other values are not checked, and neither is
whether a sensor is really connected.

#### Scenario: No sensors
- **WHEN** no temperature sensor is configured
- **THEN** the configuration is rejected
- **AND** the error starts with "Failed to configure chiller. Empty temperature sensors list!"

#### Scenario: No cold circuit sensor
- **WHEN** no sensor has `Target` 3
- **THEN** the configuration is rejected
- **AND** the error is "Failed to configure chiller. No temperature sensor was found for the cold circuit."

#### Scenario: Room difference mode without a room sensor
- **WHEN** `ChillerType` is 2 and no sensor has `Target` 1
- **THEN** the configuration is rejected
- **AND** the error starts with "Failed to configure chiller. No temperature sensor was found for the room."

#### Scenario: Dew point mode without a room BME280
- **WHEN** `ChillerType` is 3 and no BME280 sensor has `Target` 1
- **THEN** the configuration is rejected
- **AND** the error starts with "Failed to configure chiller. No BME280 temperature sensor was found for the room."

### Requirement: No control before a configuration is applied
Until a configuration has been applied, the device SHALL NOT drive the pins of the chiller,
the PC power signal or the PWM devices, and SHALL NOT send status messages.

#### Scenario: File is missing
- **GIVEN** the card has no `/Configuration.json`
- **WHEN** the device starts
- **THEN** the chiller stays off and pressing the power button has no effect

### Requirement: Start with a temporary configuration
While the configuration file is missing or is not valid JSON, the device SHALL start with a
configuration received in an updateTempConfiguration command.

#### Scenario: Temporary configuration replaces a missing file
- **GIVEN** the card has no `/Configuration.json`
- **WHEN** the device receives an updateTempConfiguration command
- **THEN** it starts controlling the chiller with that configuration
- **AND** it stops trying to read the file until it restarts
- **AND** commands that need the main configuration are still rejected

### Requirement: Applying a configuration
The device SHALL apply a configuration as a whole and without restarting the board. All
features SHALL start again with the new values.

#### Scenario: PC is running
- **GIVEN** the PC and the chiller are on
- **WHEN** a configuration with the same pins is applied
- **THEN** the chiller stays on
- **AND** PWM outputs are set to 0 until the first PWM update
- **AND** the Wi-Fi connection is closed and opened again
- **AND** logging continues in a new file

#### Scenario: PC start is pending
- **GIVEN** the device is cooling before it starts the PC
- **WHEN** a configuration is applied
- **THEN** the pending start is cancelled and the chiller turns off
