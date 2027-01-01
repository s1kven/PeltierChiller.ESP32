# Spec Delta

## MODIFIED Requirements

### Requirement: Start the PC
When a press is registered in the off state, the device SHALL turn on both chiller outputs
and hold `PowerSignal` HIGH for as long as the user held the button. The PC voltage SHALL be
ignored until this is finished or the start is cancelled.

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
- **AND** if all these sensors are measured before the start is cancelled, the press is passed on to the PC when the cold circuit temperature is at or below the target temperature

## ADDED Requirements

### Requirement: Cancel the start without a measurement
While the device cools before the PC start, it SHALL cancel the start when a measurement (see
"Measurements for the cooling power") is missing for `ComputePidDelay` plus two
`Timers.TemperatureSensorsRequestDelay` milliseconds without a break. It then SHALL set
`MinPotentiometerValue`, change to the off state and forget the press. A press that is already being
passed on to the PC SHALL be finished.

#### Scenario: Cold circuit sensor is lost
- **GIVEN** the device cools before the PC start, `ComputePidDelay` is 5000 and `Timers.TemperatureSensorsRequestDelay` is 2000
- **WHEN** the cold circuit sensor is disconnected
- **THEN** 9 seconds after the first failed reading the potentiometer value is `MinPotentiometerValue` and both chiller outputs are LOW
- **AND** `PowerSignal` stays LOW

#### Scenario: Room sensor is lost
- **GIVEN** the device cools before the PC start and `ChillerType` is 2 or 3
- **WHEN** a room sensor is disconnected
- **THEN** the start is cancelled after the same time

#### Scenario: Room sensor is not needed
- **GIVEN** the device cools before the PC start and `ChillerType` is 1
- **WHEN** a room sensor is disconnected
- **THEN** the device goes on cooling and passes the press on at the target temperature

#### Scenario: Sensor is not connected when the button is pressed
- **GIVEN** a needed sensor is not connected
- **WHEN** a press is registered in the off state
- **THEN** the chiller turns on, and the start is cancelled after the same time

#### Scenario: One reading fails
- **GIVEN** the device cools before the PC start
- **WHEN** one reading of a needed sensor fails and the next one succeeds
- **THEN** the chiller stays on and the potentiometer value stays `MaxPotentiometerValue`
- **AND** the press is passed on to the PC at the target temperature
- **AND** the next failed reading starts the full waiting time again

#### Scenario: Button is pressed right after the device was switched on
- **GIVEN** all sensors are connected and `Timers.TemperatureSensorsRequestDelay` is at least 1000
- **WHEN** the user presses the button before the sensors have been measured for the first time
- **THEN** the start is not cancelled

#### Scenario: Sensor is connected again after the start was cancelled
- **GIVEN** the start was cancelled
- **WHEN** the sensor is measured again
- **THEN** both chiller outputs and `PowerSignal` stay LOW
- **AND** the next press starts the PC as usual

#### Scenario: PC was turned on in another way
- **GIVEN** the device cools before the PC start and a needed sensor is not connected
- **WHEN** the PC voltage is above the threshold and the start is cancelled
- **THEN** both chiller outputs stay HIGH
- **AND** `PowerSignal` stays LOW, also when the sensor is measured again

#### Scenario: All sensors work
- **GIVEN** no measurement is missing
- **WHEN** the cold circuit needs a long time to reach the target temperature
- **THEN** the start is not cancelled
