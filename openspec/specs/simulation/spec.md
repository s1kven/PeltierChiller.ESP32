# simulation Specification

## Purpose

Defines the simulated device that runs the firmware on a computer, without an ESP32 or a
chiller: what it contains, which inputs can be changed while it runs, and what can be
observed. How the firmware itself behaves is in the other specs.

## Requirements

### Requirement: Unmodified firmware
The simulation SHALL run the firmware produced by the normal build. The firmware MUST NOT
contain code or build options that exist only for the simulation.

#### Scenario: Start after a normal build
- **GIVEN** the firmware was built in the normal way
- **WHEN** the simulation is started
- **THEN** the device sends a response with `ResponseType` 100 and `Success` true
- **AND** then sends status messages periodically

### Requirement: Simulated parts
The simulation SHALL contain every part used by the example `Configuration.json`, connected to
the same pins and I2C addresses: four DS18B20 sensors, an NTC thermistor, a BME280, a digital
potentiometer, a fan with a tachometer, a microSD card, a power button, the PC voltage and the
three chiller and PC outputs.

#### Scenario: All sensors are found
- **WHEN** the device sends a temperatureSensors response
- **THEN** it contains four DS18B20 sensors, one NTC and one BME280
- **AND** each DS18B20 and the BME280 report the temperature set in the simulation

### Requirement: Separate configuration
The simulation SHALL use its own configuration file on the simulated microSD card. The file
MUST NOT contain the name or password of a real Wi-Fi network.

#### Scenario: Example configuration is edited
- **WHEN** the example `Configuration.json` in the repository root is changed
- **THEN** the configuration used by the simulation does not change

### Requirement: Same start every time
Each start of the simulation SHALL begin with the same files on the card, whatever the device
wrote to it in an earlier run.

#### Scenario: Configuration was changed in an earlier run
- **GIVEN** an updateConfiguration command changed the file in an earlier run
- **WHEN** the simulation is started again
- **THEN** the device reads the original simulation configuration

### Requirement: Start with a faulty card
It SHALL be possible to start the simulation with an empty card, and with a configuration
file that is not valid JSON.

#### Scenario: Empty card
- **WHEN** the simulation is started with an empty card
- **THEN** the device repeatedly sends a response with `ResponseType` 100 and `Success` false
- **AND** the chiller outputs stay LOW

#### Scenario: Broken file
- **WHEN** the simulation is started with a configuration file that is not valid JSON
- **THEN** the device repeatedly sends a response with `ResponseType` 100 and `Success` false

### Requirement: Inputs can be changed while running
While the simulation runs, the user SHALL be able to change the temperature of each sensor,
the humidity and pressure of the BME280 and the PC voltage, and to hold and release the power
button.

#### Scenario: Cold circuit gets warmer
- **GIVEN** the cold circuit sensor is set to 20 °C
- **WHEN** the user sets it to 30 °C
- **THEN** a later temperatureSensors response reports 30 °C for `Target` 3
- **AND** the other sensors do not change

#### Scenario: PC is switched on
- **GIVEN** the PC voltage is 0 V and the chiller is off
- **WHEN** the user raises the PC voltage above `VoltmeterThreshold`
- **THEN** both chiller outputs become HIGH

### Requirement: Temperatures do not react to cooling
The simulated temperatures SHALL change only when the user changes them. They MUST NOT react
to the potentiometer value or to the fan speed.

#### Scenario: Cooling at full power
- **GIVEN** the cold circuit is warmer than the target temperature
- **WHEN** the potentiometer value rises to `MaxPotentiometerValue`
- **THEN** the cold circuit temperature stays the same

### Requirement: Simulated BME280
The simulated BME280 SHALL cover -20 to 60 °C, 1 to 100 % humidity and 30000 to 110000 Pa. The
device SHALL report the set values with a deviation of at most 0.1 °C, 0.1 % and 10 Pa.

#### Scenario: Normal room
- **WHEN** the BME280 is set to 25 °C, 50 % and 101325 Pa
- **THEN** the device reports a temperature of 24.9-25.1 °C, a humidity of 49.9-50.1 % and a pressure of 101315-101335 Pa

### Requirement: NTC does not affect control
In the simulation configuration the NTC SHALL have `Target` 0, because the firmware corrects
its value for the ADC of a real ESP32 and the simulated ADC can differ.

#### Scenario: NTC shows a different temperature
- **WHEN** the reported NTC temperature differs from the temperature set in the simulation
- **THEN** the target temperature and the fan load are not affected

### Requirement: Simulated potentiometer
The simulation SHALL show the last value the device wrote to register 0 of the potentiometer.

#### Scenario: Cold circuit is too cold
- **GIVEN** `MinPotentiometerValue` is 10 and the PC voltage is above the threshold
- **WHEN** the cold circuit is set 3 °C below the target temperature
- **THEN** the simulation shows the value 10 within two periods of `ComputePidDelay`

#### Scenario: Cold circuit is too warm
- **GIVEN** `MaxPotentiometerValue` is 130 and the PC voltage is above the threshold
- **WHEN** the cold circuit stays 10 °C above the target temperature
- **THEN** the simulation shows the value 130 within two periods of `ComputePidDelay`

### Requirement: Simulated fan
The simulated fan SHALL produce two tachometer pulses per revolution, at a speed proportional
to the duty cycle of its PWM input: 3000 RPM at 100 % and no pulses at 0 %.

#### Scenario: Half load
- **WHEN** the load of the fan is 50 %
- **THEN** the device reports 1400-1600 RPM

#### Scenario: Full load
- **WHEN** the PWM output is constantly HIGH
- **THEN** the device reports 2900-3100 RPM

#### Scenario: Fan is off
- **WHEN** the PWM output is constantly LOW
- **THEN** the device reports 0 RPM

### Requirement: Visible outputs
The simulation SHALL show the current levels of `ChillerPsSignal`, `ChillerSignal` and
`PowerSignal` while it runs.

#### Scenario: Press is passed on to the PC
- **GIVEN** the PC is off and `StartupPcAfterFeatTargetTemperature` is false
- **WHEN** the user holds the power button for 3 seconds and releases it
- **THEN** the simulation shows both chiller outputs HIGH
- **AND** shows `PowerSignal` HIGH for about 3 seconds

### Requirement: Serial access
The user SHALL be able to read everything the device sends over serial, and to send requests
to it while the simulation runs.

#### Scenario: Request is answered
- **WHEN** the user sends `{ "RequestType": 21 }`
- **THEN** the device answers with `ResponseType` 21 and the simulation configuration

### Requirement: Network and log files
The device SHALL be able to connect to a simulated Wi-Fi network with internet access. The
user SHALL be able to get the files the device wrote to the card, without changing the
simulation configuration in the repository.

#### Scenario: Log file with a known time
- **GIVEN** logging is turned on and the NTP server answers
- **WHEN** the simulation has run longer than `Wifi.ReconnectionTimeout` and is stopped
- **THEN** the user can open a log file whose name contains the UTC time at which the configuration was applied
