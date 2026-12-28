# Spec Delta

## ADDED Requirements

### Requirement: NTC without a measurement
An NTC SHALL have no measurement while its ADC value, before the correction, is 0 or at least 4080
of 4095, whatever `AdcResolution` is. This is the case when a wire of the NTC is broken or
short-circuited. `chiller-control` and `pwm-control` SHALL then treat it like a DS18B20 that is not
connected, and the device SHALL report the temperature -127.

#### Scenario: Wire is broken
- **GIVEN** an NTC measures 25 °C
- **WHEN** a wire of the NTC breaks, so the ADC value is 4095
- **THEN** the reported temperature is -127
- **AND** the NTC has no measurement

#### Scenario: Wires are short-circuited
- **WHEN** the ADC value of an NTC is 0
- **THEN** the reported temperature is -127
- **AND** the NTC has no measurement

#### Scenario: Wire is connected again
- **GIVEN** an NTC has no measurement because a wire is broken
- **WHEN** the wire is connected again
- **THEN** the next reading is a measured temperature

#### Scenario: Lowest temperature
- **GIVEN** `Resistance` and `ResistanceNTC` are 10000, `BCoefficient` is 3950 and `BaseTemperature` is 25
- **WHEN** the ADC value is 4079
- **THEN** the NTC measures about -39.7 °C

#### Scenario: Highest temperature
- **GIVEN** `Resistance` and `ResistanceNTC` are 10000, `BCoefficient` is 3950 and `BaseTemperature` is 25
- **WHEN** the ADC value is 110
- **THEN** the NTC measures about 124.7 °C
