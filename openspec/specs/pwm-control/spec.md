# pwm-control Specification

## Purpose

Defines how the device controls the speed of fans and pumps with PWM, and how it measures
their speed.

The message that reports PWM devices is in `serial-protocol`. Temperatures come from
`temperature-sensing` and the chiller load from `chiller-control`.

### Control types

| `ControlType` | Device | Below the first point of `Value` | `Value` is empty |
|---|---|---|---|
| 0 | not specified | 100 % | 100 % |
| 1 | fan | off | off |
| 2 | cold circuit pump | load of the first point | 100 % |
| 3 | hot circuit pump | load of the first point | 100 % |

## Requirements

### Requirement: PWM outputs
The device SHALL output an 8-bit PWM signal of 1 kHz on the `PWM` pin of each device in
`PWMs`, and SHALL update it every `Timers.UpdatePwmDelay` milliseconds in every state of the
chiller. The duty cycle SHALL be the load in percent, where 100 % is constantly HIGH.

#### Scenario: Half load
- **WHEN** the load of a device is 50 %
- **THEN** its PWM pin is HIGH for about half of the time

#### Scenario: Configuration has just been applied
- **WHEN** a configuration is applied
- **THEN** all PWM outputs are 0
- **AND** they get their first calculated value after `Timers.UpdatePwmDelay` milliseconds

### Requirement: Load curve
The device SHALL calculate the load from the hot circuit temperature minus the room
temperature (ΔT). Between two points of `Value` it SHALL interpolate linearly and drop the
fraction. Above the last point it SHALL use the load of the last point. The points MUST be
in ascending order of `Temperature`.

#### Scenario: Between two points
- **GIVEN** `Value` has the points 2 °C: 20 %, 6 °C: 50 % and 12 °C: 80 %
- **WHEN** ΔT is 4 °C
- **THEN** the load is 35 %

#### Scenario: Above the last point
- **GIVEN** the last point is 12 °C: 80 %
- **WHEN** ΔT is 15 °C
- **THEN** the load is 80 %

### Requirement: Below the first point
When ΔT is below the first point, the device SHALL turn a fan off, and SHALL keep a pump at
the load of the first point.

#### Scenario: Fan
- **GIVEN** `ControlType` is 1 and the first point is 2 °C: 20 %
- **WHEN** ΔT is 1 °C
- **THEN** the PWM output is 0

#### Scenario: Pump
- **GIVEN** `ControlType` is 2 or 3 and the first point is 2 °C: 20 %
- **WHEN** ΔT is 1 °C
- **THEN** the load is 20 %

### Requirement: Empty load curve
When `Value` has no points, the device SHALL keep a fan off and SHALL run a pump at 100 %.

#### Scenario: Fan
- **GIVEN** `ControlType` is 1 and `Value` is empty
- **WHEN** the device updates the PWM outputs
- **THEN** the PWM output is 0

#### Scenario: Pump
- **GIVEN** `ControlType` is 2 or 3 and `Value` is empty
- **WHEN** the device updates the PWM outputs
- **THEN** the load is 100 %

### Requirement: Full speed when the load cannot be calculated
The device SHALL run a PWM device at 100 % when its `ControlType` is 0, and SHALL run all PWM
devices at 100 % when no sensor is configured for the hot circuit or for the room.

#### Scenario: Control type is not specified
- **GIVEN** `ControlType` is 0
- **WHEN** the device updates the PWM outputs
- **THEN** the load is 100 %

#### Scenario: No hot circuit sensor
- **GIVEN** no sensor has `Target` 4
- **WHEN** the device updates the PWM outputs
- **THEN** the load of every PWM device is 100 %, including fans

### Requirement: Full speed at high chiller load
When the chiller load is above `SetToMaxWhenChillerLoad`, the device SHALL run the PWM device
at 100 %, whatever its load curve. The value -1 SHALL turn this off.

#### Scenario: Chiller load is above the limit
- **GIVEN** `SetToMaxWhenChillerLoad` is 60
- **WHEN** the chiller load is 61 %
- **THEN** the load is 100 %

#### Scenario: Chiller load is at the limit
- **GIVEN** `SetToMaxWhenChillerLoad` is 60
- **WHEN** the chiller load is 60 %
- **THEN** the load comes from the load curve

#### Scenario: Turned off
- **GIVEN** `SetToMaxWhenChillerLoad` is -1
- **WHEN** the chiller load is 100 %
- **THEN** the load comes from the load curve

### Requirement: Speed measurement
The device SHALL count falling edges on the `Tacho` pin and report the average speed since
the previous report, with two pulses per revolution:
`RPM = edges * 30000 / milliseconds since the previous report`.

#### Scenario: Fan is running
- **GIVEN** the previous report was 2000 ms ago
- **WHEN** the device has counted 40 falling edges since then
- **THEN** it reports 600 RPM

#### Scenario: Fan has stopped
- **WHEN** there were no falling edges since the previous report
- **THEN** it reports 0 RPM
