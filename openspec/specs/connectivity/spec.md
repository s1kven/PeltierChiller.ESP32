# connectivity Specification

## Purpose

Defines how the device connects to Wi-Fi and gets the current time from an NTP server.

Wi-Fi is used only to get the time. The device offers no network services. The time is used
only for log files, see `logging`.

## Requirements

### Requirement: Optional Wi-Fi
The device SHALL use Wi-Fi only when `Wifi.SSID` is not empty and
`Wifi.ReconnectionTimeout` is greater than 100.

#### Scenario: No Wi-Fi section
- **WHEN** the configuration has no `Wifi` object
- **THEN** the device does not try to connect
- **AND** all other features work

#### Scenario: Wi-Fi is turned off
- **WHEN** `Wifi.SSID` is an empty string
- **THEN** the device does not try to connect

### Requirement: Connect to Wi-Fi
After a configuration is applied, the device SHALL connect as a client to the network
`Wifi.SSID` with `Wifi.Password`. If a connection was open, it SHALL close it first.

#### Scenario: Network is available
- **WHEN** the network is available and the password is correct
- **THEN** the device connects to it

#### Scenario: Another network is configured
- **GIVEN** the device is connected to a network
- **WHEN** a configuration with another `Wifi.SSID` is applied
- **THEN** the device disconnects and connects to the new network

### Requirement: Reconnect
While it is not connected, the device SHALL keep trying to connect. During the first
`Wifi.ReconnectionTimeout` milliseconds after a configuration is applied it SHALL try again
at once, and after that it SHALL wait `Wifi.ReconnectionTimeout` milliseconds between
attempts.

#### Scenario: Network is not available at startup
- **GIVEN** `Wifi.ReconnectionTimeout` is 30000
- **WHEN** the network is not available
- **THEN** the device tries repeatedly for the first 30 seconds
- **AND** then waits 30 seconds between attempts

#### Scenario: Connection is lost
- **GIVEN** the device was connected
- **WHEN** the network disappears and comes back
- **THEN** the device connects again without a restart

### Requirement: Time from NTP
When it is connected to Wi-Fi, the device SHALL get the time from `Wifi.NtpServer`, and SHALL
use UTC without daylight saving time.

#### Scenario: Time is received
- **WHEN** the device is connected and the NTP server answers
- **THEN** the current UTC time is known

### Requirement: Unknown time
The device SHALL treat the time as unknown until it has connected to Wi-Fi with the applied
configuration and received the time.

#### Scenario: No Wi-Fi
- **WHEN** the device has not connected to Wi-Fi since it started
- **THEN** the time is unknown

#### Scenario: Configuration has just been applied
- **GIVEN** the time was known
- **WHEN** a configuration is applied
- **THEN** the time is unknown until the device is connected to Wi-Fi again
