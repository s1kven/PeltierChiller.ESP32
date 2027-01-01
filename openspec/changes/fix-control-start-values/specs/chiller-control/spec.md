# Spec Delta

## MODIFIED Requirements

### Requirement: Cooling power control
In every state except starting, the device SHALL calculate the potentiometer value every
`ComputePidDelay` milliseconds, unless a measurement is missing:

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

### Requirement: Chiller load
After each calculation, and when it sets `MinPotentiometerValue` because a measurement is missing,
the device SHALL set the chiller load to `potentiometer value / MaxPotentiometerValue * 100`,
without the fraction. When a configuration is applied, the load SHALL be 0 until then.
`pwm-control` uses this value.

#### Scenario: Half load
- **GIVEN** `MaxPotentiometerValue` is 130
- **WHEN** the potentiometer value is 65
- **THEN** the chiller load is 50 %

#### Scenario: Configuration is applied at the target temperature
- **GIVEN** the PC is on, the cold circuit is at the target temperature and the potentiometer value is 45 of 130
- **AND** `SetToMaxWhenChillerLoad` of a fan is 60
- **WHEN** a configuration is applied
- **THEN** the fan does not go to 100 %

## ADDED Requirements

### Requirement: Start of the cooling power control
When a configuration is applied, the device SHALL start with a previous integral of 0 and a
previous error of 0. The first calculation SHALL take place as soon as no measurement is missing,
but not earlier than `ComputePidDelay` milliseconds after the device was switched on or restarted.

#### Scenario: Device is switched on
- **GIVEN** `ComputePidDelay` is 5000
- **WHEN** the device is switched on with a configuration on the SD card
- **THEN** the first potentiometer value is written after 5000 ms

#### Scenario: Configuration is applied at the target temperature
- **GIVEN** the potentiometer value is 45, which is `PidRatio`, and all temperatures are at the target
- **WHEN** an updateTempConfiguration, updateAndApplyConfiguration or resetTempConfiguration command applies a configuration
- **THEN** the potentiometer value stays 45

#### Scenario: Old values are not used
- **GIVEN** the cold circuit was too warm for a long time, so the integral is at its limit
- **WHEN** the cold circuit is at the target temperature and a configuration is applied
- **THEN** the potentiometer value is `PidRatio` from the first calculation on

### Requirement: Measurements for the cooling power
The device SHALL calculate the potentiometer value only while every cold circuit sensor, and with
`ChillerType` 2 or 3 also every room sensor, has a measurement. A measurement is missing:

- until the sensor has been read after a configuration was applied
- while a DS18B20 or BME280 is not connected
- while the room humidity is 0 %, with `ChillerType` 3
- while the temperature is outside -55..125 °C
- while a DS18B20 reports exactly 85 °C, its value before the first measurement

#### Scenario: Room sensor is not needed
- **GIVEN** `ChillerType` is 1
- **WHEN** a room sensor is not connected
- **THEN** the potentiometer value is calculated as usual

#### Scenario: One of two cold circuit sensors is not connected
- **GIVEN** two sensors have `Target` 3
- **WHEN** one of them is not connected
- **THEN** the potentiometer value is not calculated from the other one

### Requirement: Cooling power without a measurement
When a calculation is due and a measurement is missing, the device SHALL keep the potentiometer
value and wait. As soon as no measurement is missing, it SHALL calculate, with the previous integral
and the previous error from before. After waiting for `ComputePidDelay` milliseconds it SHALL set
`MinPotentiometerValue` and keep that value until then.

#### Scenario: Sensor has not been measured yet
- **GIVEN** the PC is on and the potentiometer value is 45
- **WHEN** a configuration with a new cold circuit sensor is applied
- **THEN** the potentiometer value stays 45 until the new sensor has been measured
- **AND** then the device calculates at once

#### Scenario: One reading fails
- **GIVEN** the potentiometer value is 45 and `ComputePidDelay` is longer than `Timers.TemperatureSensorsRequestDelay`
- **WHEN** one reading of the cold circuit sensor fails and the next one succeeds with the same temperature as before
- **THEN** the potentiometer value stays 45

#### Scenario: Cold circuit sensor is lost
- **GIVEN** the PC is on
- **WHEN** the cold circuit sensor is disconnected
- **THEN** the potentiometer value is `MinPotentiometerValue` at the latest two `ComputePidDelay` after the first failed reading
- **AND** the chiller stays on

#### Scenario: Room sensor is lost
- **GIVEN** the PC is on and `ChillerType` is 2 or 3
- **WHEN** a room sensor is disconnected
- **THEN** the potentiometer value is `MinPotentiometerValue` at the latest two `ComputePidDelay` after the first failed reading
- **AND** it never rises above the last calculated value while the sensor is missing

#### Scenario: Sensor is connected again
- **GIVEN** the potentiometer value was 45 at the target temperature, and is `MinPotentiometerValue` because a sensor is missing
- **WHEN** the sensor is measured again and all temperatures are at the target
- **THEN** the potentiometer value is 45 again
