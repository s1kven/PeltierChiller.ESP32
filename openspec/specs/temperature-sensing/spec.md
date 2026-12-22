# temperature-sensing Specification

## Purpose

Defines which temperature sensors the device supports, how often and how it reads them, and
how it calculates the temperatures and the dew point used by `chiller-control` and
`pwm-control`.

The message that reports sensor values is in `serial-protocol`.

### Sensor types

| Value | Sensor | Connection | Measures |
|---|---|---|---|
| 1 | DS18B20 | 1-Wire | temperature |
| 2 | BME280 | I2C | temperature, pressure, humidity |
| 3 | NTC thermistor | analog pin | temperature |

### Targets

| Value | Target | Used for |
|---|---|---|
| 0 | none | reporting only |
| 1 | room | target temperature, dew point, PWM control |
| 2 | PC case | reporting only |
| 3 | cold circuit | chiller control |
| 4 | hot circuit | PWM control |

## Requirements

### Requirement: Configured sensors
The device SHALL support any number of sensors of each type, each with its own `Name` and
`Target`, and SHALL report them in the order DS18B20, NTC, BME280.

#### Scenario: Sensors of several types
- **GIVEN** one BME280, one NTC and two DS18B20 sensors are configured
- **WHEN** the device reports temperature sensors
- **THEN** the message contains the two DS18B20 sensors, then the NTC, then the BME280

#### Scenario: Sensor without a target
- **GIVEN** a sensor has `Target` 0
- **WHEN** the device reports temperature sensors
- **THEN** the message contains the sensor
- **AND** its temperature is not used for control

### Requirement: Measurement interval
The device SHALL read the sensors every `Timers.TemperatureSensorsRequestDelay`
milliseconds, but SHALL NOT read a DS18B20 or BME280 more than once per second.

#### Scenario: Interval shorter than one second
- **GIVEN** `Timers.TemperatureSensorsRequestDelay` is 500
- **WHEN** the device is running
- **THEN** NTC sensors are read about every 500 ms
- **AND** DS18B20 and BME280 sensors are read at most once per second

### Requirement: DS18B20 sensors
The device SHALL read all DS18B20 sensors from one bus on `DS18B20.Pin`, select each one by
its 8-byte `Address`, and use a resolution of `TemperaturePrecision` bits, limited to 9-12.

#### Scenario: Several sensors on one pin
- **GIVEN** two DS18B20 sensors with different addresses are on the same pin
- **WHEN** the device reads the sensors
- **THEN** each sensor gets its own temperature

#### Scenario: Conversion takes time
- **WHEN** the device reads a DS18B20
- **THEN** it starts a new conversion without waiting for it
- **AND** the temperature it gets is the result of the previous conversion

### Requirement: BME280 sensors
The device SHALL read temperature in °C, pressure in Pa and relative humidity in % from the
BME280 at I2C address `Address`.

#### Scenario: Two sensors
- **GIVEN** BME280 sensors with addresses 118 and 119 are configured
- **WHEN** the device reads the sensors
- **THEN** both report temperature, pressure and humidity

### Requirement: NTC sensors
The device SHALL calculate the temperature of an NTC thermistor connected between the analog
pin and ground, with a resistor of `Resistance` ohms between the pin and `SupplyVoltage`:

- the ADC value is corrected with a built-in table for the ESP32 ADC
- `Rt = Resistance * pin voltage / (SupplyVoltage - pin voltage)`
- `1 / T = 1 / T0 + ln(Rt / ResistanceNTC) / BCoefficient`, with `T` and `T0` in kelvin,
  where `T0` is `BaseTemperature`

#### Scenario: Thermistor at its base temperature
- **GIVEN** `AdcResolution` is 12, `ResistanceNTC` is 10000 and `BaseTemperature` is 25
- **WHEN** the resistance of the thermistor is 10000 ohms
- **THEN** the temperature is about 25 °C

### Requirement: Several sensors for one target
When several sensors have the same `Target`, the device SHALL use the average of their
temperatures, whatever their type.

#### Scenario: Two cold circuit sensors
- **GIVEN** two sensors have `Target` 3
- **WHEN** they measure 20 °C and 22 °C
- **THEN** the cold circuit temperature is 21 °C

### Requirement: Dew point
The device SHALL calculate the dew point of the room from the average temperature `T` of all
room sensors and the average humidity `RH` of the room BME280 sensors:

- `f = 17.27 * T / (237.7 + T) + ln(RH / 100)`
- `dew point = 237.7 * f / (17.27 - f)`

#### Scenario: Normal room
- **WHEN** the room temperature is 25 °C and the humidity is 50 %
- **THEN** the dew point is about 13.8 °C

#### Scenario: Room sensors of different types
- **GIVEN** a BME280 and a DS18B20 have `Target` 1
- **WHEN** the device calculates the dew point
- **THEN** it uses the average temperature of both and the humidity of the BME280
