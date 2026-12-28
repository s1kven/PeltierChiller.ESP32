# Spec Delta

## ADDED Requirements

### Requirement: Saving keeps the previous configuration
While the device replaces the configuration on the microSD card, it SHALL keep the previous one in
the file `/CONFIG.BAK`. If the save fails or the power is lost at any moment, the card SHALL still
contain either the complete previous or the complete new configuration.

#### Scenario: Successful save
- **WHEN** a command saves a configuration successfully
- **THEN** `/Configuration.json` contains the new configuration
- **AND** `/CONFIG.BAK` contains no configuration

#### Scenario: Save fails
- **WHEN** the card is full, rejects data or cannot be read during a save
- **THEN** the save counts as failed
- **AND** after a restart the device starts with the previous configuration

#### Scenario: Card loses data without an error
- **WHEN** the card accepts the data, but contains something else when it is read back
- **THEN** the save counts as failed
- **AND** after a restart the device starts with the previous configuration

#### Scenario: Power is lost during a save
- **WHEN** the power is lost at any moment of a save and comes back
- **THEN** the device starts with either the previous or the new configuration

#### Scenario: Save after an unfinished one
- **GIVEN** the last save failed or was interrupted
- **WHEN** a command saves a configuration successfully
- **THEN** `/Configuration.json` contains that configuration

### Requirement: Reading after an unfinished save
A save SHALL be treated as unfinished when `/Configuration.json` has a length of 1 byte or cannot be
read to its end, and `/CONFIG.BAK` contains a complete copy. Only then SHALL the device read the
configuration from `/CONFIG.BAK`. Reading the configuration SHALL NOT write to the card.

#### Scenario: Device starts after an unfinished save
- **GIVEN** a save was interrupted after it had started to change `/Configuration.json`
- **WHEN** the device starts
- **THEN** it applies the configuration from `/CONFIG.BAK`
- **AND** commands that need the main configuration are accepted

#### Scenario: File was broken by hand
- **GIVEN** `/CONFIG.BAK` contains a configuration
- **WHEN** `/Configuration.json` was replaced by a text that is not valid JSON
- **THEN** the device reports the failure as described in `serial-protocol`
- **AND** `/CONFIG.BAK` is not used

#### Scenario: File was deleted by hand
- **GIVEN** `/CONFIG.BAK` contains a configuration
- **WHEN** `/Configuration.json` was deleted
- **THEN** the configuration file counts as missing

#### Scenario: Card stops answering
- **WHEN** the card stops answering while the configuration is read, and no save is unfinished
- **THEN** reading ends and counts as failed
- **AND** no older configuration is used
- **AND** the configuration can be read without a restart when the card answers again
