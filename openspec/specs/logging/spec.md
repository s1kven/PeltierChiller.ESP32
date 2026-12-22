# logging Specification

## Purpose

Defines what the device writes to log files on the microSD card, how the files are named,
and when they are created and deleted.

How the device gets the time is in `connectivity`.

## Requirements

### Requirement: Turn logging on and off
The device SHALL write logs only when `Log.IsEnabled` is true.

#### Scenario: Logging is off
- **WHEN** `Log.IsEnabled` is false
- **THEN** the device does not create log files or write to them

### Requirement: Logged content
The device SHALL log each configuration it applies, all text it receives over serial, and all
responses it sends over serial. Entries SHALL contain the complete text, including the Wi-Fi
password when it is part of a configuration.

#### Scenario: Request and response
- **WHEN** the device receives a request and answers it
- **THEN** the log contains one entry with the request and one with the response

#### Scenario: Configuration is applied
- **WHEN** a configuration is applied
- **THEN** the log contains an entry with the complete configuration

#### Scenario: Before the first configuration
- **WHEN** the device sends a response before any configuration was applied
- **THEN** the response is not logged

### Requirement: Entry format
Each entry SHALL start on a new line. When the time is known it SHALL be
`YYYY-mm-ddTHH:MM:SS | <milliseconds since the board started> -> <text>`, with the time in
UTC. Otherwise it SHALL be `<milliseconds since the board started> -> <text>`.

#### Scenario: Time is known
- **GIVEN** the time is 23 February 2025, 05:38:57 UTC, and the board started 5766 ms ago
- **WHEN** the device logs a text
- **THEN** the entry starts with `2025-02-23T05:38:57 | 5766 -> `

#### Scenario: Time is unknown
- **GIVEN** the time is unknown and the board started 5766 ms ago
- **WHEN** the device logs a text
- **THEN** the entry starts with `5766 -> `

### Requirement: Log file at startup
The device SHALL keep log files in the folder `/Logs`, and SHALL create the folder if it does
not exist. It SHALL keep entries in memory for `Wifi.ReconnectionTimeout` milliseconds after
a configuration is applied, so that the time can be received, and then create a file.

#### Scenario: Time is known
- **GIVEN** the time was received within `Wifi.ReconnectionTimeout`
- **WHEN** the device creates the first log file after it started
- **THEN** the name is `YYYYmmdd_HHMMSS.txt`, with the UTC time at which the configuration was applied
- **AND** the creation date of the file is set to the same time

#### Scenario: Time is unknown
- **GIVEN** the time was not received within `Wifi.ReconnectionTimeout`
- **WHEN** the device creates the first log file after it started
- **THEN** the name is `Latest.txt`
- **AND** an existing `Latest.txt` is overwritten

### Requirement: Write interval
Once the log file exists, the device SHALL append waiting entries to it every `Log.Delay`
milliseconds.

#### Scenario: Entries are waiting
- **WHEN** `Log.Delay` milliseconds have passed
- **THEN** all waiting entries are appended to the file in the order they were logged

#### Scenario: Card cannot be written
- **WHEN** the entries cannot be written to the file
- **THEN** they are discarded
- **AND** the device continues to work

#### Scenario: Another configuration is applied
- **GIVEN** the log file exists
- **WHEN** a configuration is applied
- **THEN** waiting entries are written to the current file first

### Requirement: Daily log file
When the time is known at the moment a log file is created, the device SHALL create the next
file at `Log.CreateNewLogTime` UTC.

#### Scenario: New day
- **GIVEN** `Log.CreateNewLogTime` is `00:00:00` and the time is known
- **WHEN** it becomes 00:00:00 UTC
- **THEN** the device creates a new file named after the current time
- **AND** new entries are written to that file

#### Scenario: Time was unknown when the file was created
- **GIVEN** the device is writing to `Latest.txt`
- **WHEN** it becomes `Log.CreateNewLogTime`
- **THEN** the device continues to write to `Latest.txt`

### Requirement: Delete old log files
When the device creates its first log file after it started and the time is known, it SHALL
delete files in `/Logs` that were created more than `Log.LogExpiration` days ago. It SHALL
never delete `Latest.txt`.

#### Scenario: Old file
- **GIVEN** `Log.LogExpiration` is 30
- **WHEN** the device starts and `/Logs` contains a file created 31 days ago
- **THEN** the file is deleted

#### Scenario: Time is unknown
- **WHEN** the time is unknown when the log file is created
- **THEN** no files are deleted
