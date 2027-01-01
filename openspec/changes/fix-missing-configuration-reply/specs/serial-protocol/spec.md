# Spec Delta

## MODIFIED Requirements

### Requirement: Read the SD card configuration
On an sdConfiguration request (20) the device SHALL read the configuration file from the
SD card and return its contents in `Data`, without validating or applying it. The returned
data includes the Wi-Fi password in plain text. If no configuration can be read, the device
SHALL reply with `Success` false.

#### Scenario: File differs from the running configuration
- **GIVEN** the file was changed by updateConfiguration and not applied
- **WHEN** the device receives an sdConfiguration request
- **THEN** it returns the configuration stored in the file
- **AND** the running configuration does not change

#### Scenario: No configuration on the card
- **GIVEN** the card cannot be read, or the configuration file is missing, is not valid JSON or has a `RequestType` other than 1
- **WHEN** the device receives an sdConfiguration request
- **THEN** it sends an sdConfiguration response with `Success` false and `Data` null
- **AND** `ErrorMessage` is "Failed to read configuration from SD. The file is missing, is not valid JSON or has a wrong RequestType."
- **AND** the device keeps running without a restart

### Requirement: Read the main configuration
On a currentConfiguration request (21) the device SHALL return in `Data` the main
configuration it last loaded from the SD card. A configuration that fails validation does
not count as loaded. The returned data includes the Wi-Fi password in plain text. If no
main configuration has been loaded since the start, the device SHALL reply with `Success`
false.

#### Scenario: Normal operation
- **WHEN** the device receives a currentConfiguration request after a successful startup
- **THEN** it returns the main configuration held in memory

#### Scenario: Temporary configuration is active
- **GIVEN** a temporary configuration was applied with updateTempConfiguration
- **WHEN** the device receives a currentConfiguration request
- **THEN** it returns the main configuration, not the temporary one

#### Scenario: No main configuration
- **GIVEN** the configuration file was missing, malformed or rejected at startup
- **WHEN** the device receives a currentConfiguration request
- **THEN** it sends a currentConfiguration response with `Success` false and `Data` null
- **AND** `ErrorMessage` is "No main configuration has been loaded from SD."
- **AND** the reply is the same while a temporary configuration is active
- **AND** the device keeps running without a restart
