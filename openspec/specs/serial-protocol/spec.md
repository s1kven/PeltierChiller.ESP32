# serial-protocol Specification

## Purpose

Defines the JSON messages exchanged between the chiller firmware and a PC over the
ESP32 serial port: message format, message types, periodic status messages, and the
behaviour of each request and command.

The contents of the configuration object, how services use it, and logging to the SD
card are outside this spec.

### Request types

| Value | Name | Kind | `Data` | Works before configuration is ready |
|---|---|---|---|---|
| 1 | configuration | SD card file only | configuration | yes (ignored over serial) |
| 20 | sdConfiguration | request | none | yes |
| 21 | currentConfiguration | request | none | yes |
| 50 | softReset | command | none | yes |
| 51 | updateConfiguration | command | configuration | no |
| 52 | updateAndApplyConfiguration | command | configuration | no |
| 53 | updateTempConfiguration | command | configuration | yes |
| 54 | resetTempConfiguration | command | none | no |

### Response types

| Value | Name | Sent when |
|---|---|---|
| 1 | temperatureSensors | periodically |
| 2 | pwms | periodically |
| 20, 21, 51-54 | same as the request | in reply to that request |
| 100 | errorConfiguration | configuration was read at startup, whether it succeeded or failed |
| 101 | errorRequest | a request could not be parsed, recognised or accepted |

Values 50, 102 and 103 are reserved and are not sent.

## Requirements

### Requirement: Serial transport
The device SHALL communicate at 460800 baud, and SHALL send each response as a single
line of JSON followed by a line break.

#### Scenario: Response is written
- **WHEN** the device sends any response
- **THEN** the whole response is one JSON object on one line, ending with a line break

### Requirement: Request framing
The device SHALL treat all bytes available when it reads the serial port as exactly one
request. Requests have no delimiter, so the sender MUST send one complete request at a
time.

#### Scenario: Single request
- **WHEN** one complete JSON request is available on the serial port
- **THEN** the device processes it as one request

### Requirement: Request envelope
A request SHALL be a JSON object with a numeric `RequestType`, and with a `Data` object
when the request type needs one.

#### Scenario: Request without data
- **WHEN** the device receives `{ "RequestType": 20 }`
- **THEN** the device processes it as an sdConfiguration request

### Requirement: Response envelope
Every response SHALL contain `ResponseType` (number), `Success` (boolean), `Data` (object
or null) and `ErrorMessage` (string or null).

#### Scenario: Successful command without data
- **WHEN** a command succeeds and has no data to return
- **THEN** `Success` is true, `Data` is null and `ErrorMessage` is null

#### Scenario: Failure
- **WHEN** a request fails
- **THEN** `Success` is false, `Data` is null and `ErrorMessage` describes the failure

### Requirement: Invalid requests
The device SHALL answer a request it cannot parse or recognise with an errorRequest
response (101), and SHALL NOT change its state.

#### Scenario: Malformed JSON
- **WHEN** the device receives text that is not valid JSON
- **THEN** it sends an errorRequest response with `Success` false
- **AND** `ErrorMessage` is the parser error followed by the received text

#### Scenario: Unknown request type
- **WHEN** the device receives valid JSON whose `RequestType` is missing or not supported
- **THEN** it sends an errorRequest response with `Success` false
- **AND** `ErrorMessage` contains the received text

### Requirement: Requests before configuration is ready
Until the main configuration from the SD card has been applied, the device SHALL reject
updateConfiguration, updateAndApplyConfiguration and resetTempConfiguration, and SHALL
accept all other supported request types.

#### Scenario: Configuration-dependent command arrives too early
- **GIVEN** the main configuration has not been applied
- **WHEN** the device receives an updateConfiguration command
- **THEN** it sends an errorRequest response with `Success` false
- **AND** `ErrorMessage` is "The request could not be applied due to a failure during initialization of the main configuration."
- **AND** the configuration file is not changed

#### Scenario: Independent request arrives early
- **GIVEN** the main configuration has not been applied
- **WHEN** the device receives a softReset command
- **THEN** the device restarts

### Requirement: Startup configuration report
At startup the device SHALL read the configuration from the SD card and report the result
in an errorConfiguration response (100). While no configuration has been applied, it SHALL
keep retrying and send one response per attempt.

#### Scenario: Valid configuration
- **WHEN** the configuration file is read and passes validation
- **THEN** the device sends a response with `ResponseType` 100 and `Success` true

#### Scenario: Missing or invalid configuration
- **WHEN** the configuration file is missing, malformed or fails validation
- **THEN** the device sends a response with `ResponseType` 100, `Success` false and the reason in `ErrorMessage`
- **AND** it tries again after at least 100 ms

### Requirement: Periodic status
Once a configuration has been applied, the device SHALL send a temperatureSensors response
(1) followed by a pwms response (2), with a pause of `Timers.CommunicationDelay`
milliseconds between rounds.

#### Scenario: Temperature sensors
- **WHEN** a status round is due
- **THEN** the device sends `Data.TemperatureSensors`, an array with `Type`, `Target`, `Temperature` and `Name` for each configured sensor
- **AND** BME280 sensors also have `Pressure` and `Humidity`

#### Scenario: PWM devices
- **WHEN** the temperatureSensors response of a round has been sent
- **THEN** the device sends `Data.Pwms`, an array with `ControlType`, `Name` and `RPM` for each configured PWM device

### Requirement: Read the SD card configuration
On an sdConfiguration request (20) the device SHALL read the configuration file from the
SD card and return its contents in `Data`, without applying it. The returned data includes
the Wi-Fi password in plain text.

#### Scenario: File differs from the running configuration
- **GIVEN** the file was changed by updateConfiguration and not applied
- **WHEN** the device receives an sdConfiguration request
- **THEN** it returns the configuration stored in the file
- **AND** the running configuration does not change

### Requirement: Read the main configuration
On a currentConfiguration request (21) the device SHALL return in `Data` the main
configuration it last loaded from the SD card. The returned data includes the Wi-Fi
password in plain text.

#### Scenario: Normal operation
- **WHEN** the device receives a currentConfiguration request after a successful startup
- **THEN** it returns the main configuration held in memory

#### Scenario: Temporary configuration is active
- **GIVEN** a temporary configuration was applied with updateTempConfiguration
- **WHEN** the device receives a currentConfiguration request
- **THEN** it returns the main configuration, not the temporary one

### Requirement: Soft reset
On a softReset command (50) the device SHALL restart without sending a response.

#### Scenario: Restart
- **WHEN** the device receives a softReset command
- **THEN** it restarts and sends no reply to the command

### Requirement: Update the stored configuration
On an updateConfiguration command (51) the device SHALL overwrite the configuration file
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

### Requirement: Update and apply the stored configuration
On an updateAndApplyConfiguration command (52) the device SHALL overwrite the configuration
file, read it back, validate it, and apply it only if it is valid.

#### Scenario: Valid configuration
- **WHEN** the file is written and passes validation
- **THEN** the services restart with the new configuration
- **AND** the device sends an updateAndApplyConfiguration response with `Success` true

#### Scenario: Invalid configuration
- **WHEN** the file is written but fails validation
- **THEN** the services keep running with their previous settings
- **AND** the device sends an updateAndApplyConfiguration response with `Success` false
- **AND** the file on the SD card keeps the invalid configuration

### Requirement: Apply a temporary configuration
On an updateTempConfiguration command (53) the device SHALL apply the received
configuration without validating it and without writing it to the SD card.

#### Scenario: Temporary configuration is applied
- **WHEN** the device receives an updateTempConfiguration command
- **THEN** the services restart with the received configuration
- **AND** the device sends an updateTempConfiguration response with `Success` true

#### Scenario: Restart discards it
- **GIVEN** a temporary configuration is active
- **WHEN** the device restarts
- **THEN** it uses the configuration from the SD card

### Requirement: Return to the main configuration
On a resetTempConfiguration command (54) the device SHALL apply the main configuration it
holds in memory again, without reading the SD card.

#### Scenario: Temporary configuration is active
- **GIVEN** a temporary configuration is active
- **WHEN** the device receives a resetTempConfiguration command
- **THEN** the services restart with the main configuration
- **AND** the device sends a resetTempConfiguration response with `Success` true

#### Scenario: Stored file changed but not applied
- **GIVEN** updateConfiguration changed the file and it has not been applied
- **WHEN** the device receives a resetTempConfiguration command
- **THEN** the services use the configuration loaded earlier, not the changed file

### Requirement: Configuration type is reserved for the SD card file
`RequestType` 1 SHALL mark the configuration file on the SD card. If it arrives over
serial, the device SHALL ignore it and send no response.

#### Scenario: Sent over serial
- **WHEN** the device receives a request with `RequestType` 1 over serial
- **THEN** the configuration does not change and no response is sent
