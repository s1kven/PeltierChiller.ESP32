# Spec Delta

## Purpose

Defines the unit tests that check the firmware logic on a computer, without an ESP32 or a
simulator: what a test run checks, what it needs, and what it must never do. How the firmware
itself behaves is in the other specs.

## ADDED Requirements

### Requirement: Tests run on a computer
One command SHALL build and run all unit tests on the computer. It MUST NOT need an ESP32, the
simulator, a Wokwi account or a network connection after the first run.

#### Scenario: All tests pass
- **GIVEN** no board is connected
- **WHEN** the developer runs the unit tests
- **THEN** the result of every test is shown
- **AND** the command ends successfully

#### Scenario: A test fails
- **WHEN** at least one test fails
- **THEN** the output shows the name of the test, the expected value and the actual value
- **AND** the command ends with an error

### Requirement: Tests never change the board
The test command of the build tool SHALL NOT upload anything to a board, with or without a
selected environment, because the board may be cooling a running PC.

#### Scenario: Board is connected
- **GIVEN** an ESP32 is connected to the computer
- **WHEN** the developer runs the test command without selecting an environment
- **THEN** nothing is uploaded and the firmware on the board keeps running

#### Scenario: Firmware environment is selected by mistake
- **GIVEN** an ESP32 is connected to the computer
- **WHEN** the developer runs the test command for the firmware environment
- **THEN** all tests are skipped and nothing is uploaded

### Requirement: Tests use the firmware code
The tests SHALL run the same source code that is built into the firmware, not a copy of it. The
firmware MUST NOT contain code that exists only for the tests.

#### Scenario: Control formula is changed by mistake
- **WHEN** a developer changes the PID formula or the calculation of the load curve
- **THEN** at least one test fails

#### Scenario: JSON size is forgotten
- **WHEN** a developer adds a configuration key without adding it to the calculated JSON size, and the key is lost
- **THEN** at least one test fails

### Requirement: Tested behaviour
The tests SHALL cover the requirements of `chiller-control`, `pwm-control`,
`temperature-sensing`, `configuration` and `serial-protocol`, except behaviour that depends on
tasks, startup, network, log files or real electrical signals.

#### Scenario: Find the test for a requirement
- **WHEN** a developer looks for the test of a covered requirement
- **THEN** the test names the spec and the requirement it checks

### Requirement: Expected results come from the specs
The expected result of a test SHALL come from the spec, not from what the code returns. A test
MUST NOT expect the wrong result of a known bug.

#### Scenario: Code and spec disagree
- **WHEN** a new test shows that the firmware does not do what the spec says
- **THEN** the difference is reported, and the test is not changed to match the code

### Requirement: Tests do not affect each other
Each test SHALL start like a device that has just been switched on, with its own configuration,
temperatures and time. Time SHALL pass only when the test says so.

#### Scenario: Different order
- **WHEN** the tests of one group run in a different order
- **THEN** every test has the same result

#### Scenario: Long delays
- **WHEN** a test checks behaviour that takes minutes on the device
- **THEN** the test does not wait for that time

### Requirement: Memory errors fail the tests
A test run SHALL fail when the tested code reads or writes memory it does not own, uses memory
after it was freed, or does something else that is undefined in C++.

#### Scenario: Freed memory is used
- **WHEN** the tested code reads an object that was already deleted
- **THEN** the test run ends with an error that shows where it happened

### Requirement: Normal build is not affected
The normal build command SHALL build only the firmware, and SHALL NOT need a C++ compiler for
the computer.

#### Scenario: Build after adding the tests
- **WHEN** a developer runs the normal build command
- **THEN** only the ESP32 firmware is built
- **AND** the firmware contains no test code
