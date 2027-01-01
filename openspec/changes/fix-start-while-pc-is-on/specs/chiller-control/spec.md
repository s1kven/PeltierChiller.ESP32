# Spec Delta

## MODIFIED Requirements

### Requirement: Start the PC
When a press is registered in the off state, the device SHALL turn on both chiller outputs
and hold `PowerSignal` HIGH for as long as the user held the button. The PC voltage SHALL be
ignored until this is finished or the start is cancelled, except while the press waits for the
target temperature (see "PC is turned on before the start").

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

#### Scenario: PC voltage rises while the press is passed on
- **GIVEN** `PowerSignal` is HIGH because a press is being passed on to the PC
- **WHEN** the PC voltage rises above the threshold
- **THEN** `PowerSignal` stays HIGH for as long as the user held the button
- **AND** the chiller stays on

## ADDED Requirements

### Requirement: PC is turned on before the start
While a press waits for the target temperature, the device SHALL NOT start to pass it on as long as
the PC voltage is above `VoltmeterThreshold`. When the voltage has been above the threshold for
1 second without a break, the device SHALL forget the press and change to the running state.

#### Scenario: PC is turned on while the device cools
- **GIVEN** the device cools before the PC start
- **WHEN** the PC voltage stays above the threshold
- **THEN** both chiller outputs stay HIGH
- **AND** `PowerSignal` stays LOW, also when the cold circuit reaches the target temperature
- **AND** after 1 second the potentiometer value is calculated as in the running state

#### Scenario: Target temperature is reached right after the PC was turned on
- **GIVEN** the PC voltage has been above the threshold for less than 1 second
- **WHEN** the cold circuit reaches the target temperature and the PC voltage stays above the threshold
- **THEN** `PowerSignal` stays LOW

#### Scenario: Disturbance of the PC voltage
- **GIVEN** the device cools before the PC start
- **WHEN** the PC voltage is above the threshold for less than 1 second, once or several times
- **THEN** the device goes on cooling
- **AND** the press is passed on to the PC at the target temperature

#### Scenario: PC turns off again
- **GIVEN** the press was forgotten because the PC was turned on
- **WHEN** the PC voltage falls below the threshold
- **THEN** both chiller outputs become LOW and `PowerSignal` stays LOW
- **AND** the next press starts the PC as usual

#### Scenario: Button is pressed after the PC was turned on
- **GIVEN** the press was forgotten because the PC was turned on
- **WHEN** the user presses the button again
- **THEN** only the new press is passed on to the PC

#### Scenario: Needed sensor is not connected
- **GIVEN** the device cools before the PC start and a needed sensor is not connected
- **WHEN** the PC voltage has been above the threshold for 1 second before the start is cancelled
- **THEN** the press is forgotten and both chiller outputs stay HIGH
- **AND** `PowerSignal` stays LOW, also when the sensor is measured again
