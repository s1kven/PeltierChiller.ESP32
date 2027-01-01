# Spec Delta

## MODIFIED Requirements

### Requirement: Speed measurement
The device SHALL count falling edges on the `Tacho` pin and report the average speed since
the previous report, with two pulses per revolution:
`RPM = edges * 30000 / milliseconds since the previous report`.
The first report after a configuration is applied, also at startup, SHALL use the edges and
the time since the configuration was applied. If that time is 0 ms, it SHALL report 0 RPM.

#### Scenario: Fan is running
- **GIVEN** the previous report was 2000 ms ago
- **WHEN** the device has counted 40 falling edges since then
- **THEN** it reports 600 RPM

#### Scenario: Fan has stopped
- **WHEN** there were no falling edges since the previous report
- **THEN** it reports 0 RPM

#### Scenario: First report after startup
- **GIVEN** the configuration was applied at startup 2000 ms ago, and there was no report yet
- **WHEN** the device has counted 40 falling edges since then
- **THEN** it reports 600 RPM

#### Scenario: First report after a new configuration
- **GIVEN** a running device got a new configuration 2000 ms ago, and there was no report since
- **WHEN** the device has counted 40 falling edges since then
- **THEN** it reports 600 RPM, whatever it counted before the new configuration

#### Scenario: Report immediately after a configuration is applied
- **WHEN** the device sends a report 0 ms after a configuration was applied
- **THEN** it reports 0 RPM
