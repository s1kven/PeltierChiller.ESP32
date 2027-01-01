# Spec Delta

## MODIFIED Requirements

### Requirement: Chiller load
Each time the device sets the potentiometer value, it SHALL set the chiller load to
`potentiometer value / MaxPotentiometerValue * 100`, without the fraction. When a configuration is
applied, the load SHALL be 0 until then. `pwm-control` uses this value.

#### Scenario: Half load
- **GIVEN** `MaxPotentiometerValue` is 130
- **WHEN** the potentiometer value is 65
- **THEN** the chiller load is 50 %

#### Scenario: Configuration is applied at the target temperature
- **GIVEN** the PC is on, the cold circuit is at the target temperature and the potentiometer value is 45 of 130
- **AND** `SetToMaxWhenChillerLoad` of a fan is 60
- **WHEN** a configuration is applied
- **THEN** the fan does not go to 100 %

#### Scenario: Cooling before the PC start
- **GIVEN** `StartupPcAfterFeatTargetTemperature` is true and the cold circuit is warmer than the target temperature
- **AND** `SetToMaxWhenChillerLoad` of a fan is 60
- **WHEN** a press is registered in the off state, at any time after the device was switched on
- **THEN** the chiller load is 100 % from the moment the potentiometer is set to `MaxPotentiometerValue`
- **AND** the fan runs at 100 % at the latest `ComputePidDelay` + `Timers.UpdatePwmDelay` milliseconds after the press, until the press has been passed on

#### Scenario: Press has been passed on after cooling
- **GIVEN** the potentiometer was set to `MaxPotentiometerValue` before the PC start, and no measurement is missing
- **WHEN** the press has been passed on to the PC
- **THEN** the potentiometer value and the chiller load are calculated at once, without waiting for `ComputePidDelay`
