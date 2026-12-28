# Spec Delta

## MODIFIED Requirements

### Requirement: Full speed when the load cannot be calculated
The device SHALL run a PWM device at 100 % when its `ControlType` is 0. It SHALL run all PWM
devices at 100 % when no sensor is configured for the hot circuit or for the room, and when a
measurement of one of them has been missing for 10 seconds, until no measurement is missing.

#### Scenario: Control type is not specified
- **GIVEN** `ControlType` is 0
- **WHEN** the device updates the PWM outputs
- **THEN** the load is 100 %

#### Scenario: No hot circuit sensor
- **GIVEN** no sensor has `Target` 4
- **WHEN** the device updates the PWM outputs
- **THEN** the load of every PWM device is 100 %, including fans

#### Scenario: Hot circuit sensor is lost
- **GIVEN** the chiller is on and the load is 50 %
- **WHEN** a hot circuit sensor is disconnected
- **THEN** the load of every PWM device stays 50 % for 10 seconds
- **AND** is 100 % after that, including fans

#### Scenario: Room sensor is lost
- **GIVEN** the chiller is on and the load is 50 %
- **WHEN** a room sensor is disconnected
- **THEN** the load of every PWM device stays 50 % for 10 seconds
- **AND** is 100 % after that, including fans

#### Scenario: Sensor is connected again
- **GIVEN** the load is 100 % because a measurement is missing
- **WHEN** the sensor is measured again
- **THEN** the load comes from the load curve

#### Scenario: Chiller is off
- **GIVEN** the chiller is off
- **WHEN** a hot circuit measurement has been missing for 10 seconds
- **THEN** the load is 100 %, as without a hot circuit sensor

## ADDED Requirements

### Requirement: Measurements for the load curve
The device SHALL calculate ΔT only while every hot circuit sensor and every room sensor has a
measurement. A measurement is missing:

- until the sensor has been read after a configuration was applied
- while a DS18B20 or BME280 is not connected
- while the temperature is outside -55..125 °C
- while a DS18B20 reports exactly 85 °C, its value before the first measurement

#### Scenario: One of two room sensors is not connected
- **GIVEN** two sensors have `Target` 1
- **WHEN** one of them is not connected
- **THEN** ΔT is not calculated from the other one

### Requirement: Load while a measurement is missing
For the first 10 seconds without a measurement, the device SHALL use the last calculated ΔT. If
there is none since the configuration was applied, it SHALL treat ΔT as below the first point. The
time SHALL start at the last PWM update without a missing measurement, or when the configuration is
applied.

#### Scenario: One reading fails
- **GIVEN** the load is 50 % and `Timers.TemperatureSensorsRequestDelay` is 2000
- **WHEN** one reading of a hot circuit or room sensor fails and the next one succeeds
- **THEN** the load stays 50 %

#### Scenario: Configuration is applied
- **GIVEN** the load is 50 % and the first reading of a room sensor fails after a configuration is applied
- **WHEN** the device updates the PWM outputs
- **THEN** a fan is off, and a pump runs at the load of the first point
- **AND** the load is 50 % after the next reading, without going to 100 % in between

#### Scenario: Configuration is applied while a sensor is not connected
- **WHEN** a configuration is applied while the hot circuit sensor is not connected
- **THEN** a fan is off, and a pump runs at the load of the first point
- **AND** the load is 100 % after 10 seconds

#### Scenario: High chiller load
- **GIVEN** `SetToMaxWhenChillerLoad` is 60 and a measurement is missing
- **WHEN** the chiller load is above 60 %
- **THEN** the load is 100 % without waiting
