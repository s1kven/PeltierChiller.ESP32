# Spec Delta

## MODIFIED Requirements

### Requirement: Update the stored configuration
On an updateConfiguration command (51) the device SHALL replace the configuration on the SD card
with the received configuration, SHALL NOT validate it, and SHALL NOT change the running
configuration.

#### Scenario: File is written
- **WHEN** the configuration is written to the SD card in full
- **THEN** the device sends an updateConfiguration response with `Success` true
- **AND** the running configuration does not change

#### Scenario: Write fails
- **WHEN** the configuration cannot be written in full
- **THEN** the device sends an updateConfiguration response with `Success` false
- **AND** `ErrorMessage` is "Failed write configuration to SD." followed by the configuration
- **AND** an sdConfiguration request returns the previous configuration, as long as the card can be read

### Requirement: Update and apply the stored configuration
On an updateAndApplyConfiguration command (52) the device SHALL replace the configuration on the
SD card, read it back, validate it, and apply it only if it is valid.

#### Scenario: Valid configuration
- **WHEN** the file is written and passes validation
- **THEN** the services restart with the new configuration
- **AND** the device sends an updateAndApplyConfiguration response with `Success` true

#### Scenario: Invalid configuration
- **WHEN** the file is written but fails validation
- **THEN** the services keep running with their previous settings
- **AND** the device sends an updateAndApplyConfiguration response with `Success` false
- **AND** the file on the SD card keeps the invalid configuration

#### Scenario: Write fails
- **WHEN** the configuration cannot be written in full
- **THEN** the services keep running with their previous settings
- **AND** the device sends an updateAndApplyConfiguration response with `Success` false
- **AND** `ErrorMessage` is "Failed write configuration to SD." followed by the configuration
- **AND** an sdConfiguration request returns the previous configuration, as long as the card can be read
