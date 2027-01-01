# Spec Delta

## MODIFIED Requirements

### Requirement: Startup configuration report
At startup the device SHALL read the configuration from the SD card and report the result
in an errorConfiguration response (100). It SHALL do so after every power-on and restart,
whatever the timing of the start. While no configuration has been applied, it SHALL
keep retrying and send one response per attempt.

#### Scenario: Valid configuration
- **WHEN** the configuration file is read and passes validation
- **THEN** the device sends a response with `ResponseType` 100 and `Success` true

#### Scenario: Missing or invalid configuration
- **WHEN** the configuration file is missing, malformed or fails validation
- **THEN** the device sends a response with `ResponseType` 100, `Success` false and the reason in `ErrorMessage`
- **AND** it tries again after at least 100 ms

#### Scenario: Slow start
- **GIVEN** the card contains a valid configuration
- **WHEN** the device starts with its processor running much slower than normal, for example at 4 MHz in the simulator
- **THEN** it sends a response with `ResponseType` 100 and `Success` true without another restart
- **AND** then sends status messages periodically
