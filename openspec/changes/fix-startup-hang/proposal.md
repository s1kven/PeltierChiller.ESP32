# Proposal

## Why

The device can hang right after power-on (GitHub issue #9). It then sends nothing over serial,
never reads its configuration, ignores the power button and does not restart by itself. This
happened in the simulator every time with the processor limited to 4 or 6 MHz. It has not been
seen on a real board, and it is not known how likely it is there.

## What Changes

- The task that reads requests from the serial port pauses for 1 ms in each round, so it can no
  longer keep the rest of the startup from running.
- The `serial-protocol` spec says that the device reports its configuration after every start,
  whatever the timing of that start.

Requests, responses and the configuration format do not change. A request can be answered up to
about 1 ms later than before.

Out of scope:

- Other causes of a failed start, such as a card that cannot be read.
- The way long requests are received.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `serial-protocol`: "Startup configuration report" now applies to every power-on and restart,
  whatever the timing of the start.

## Impact

- **Changed files:** `src/main.cpp`, one line in `readCommunicationDataTask`.
- **Not changed:** the order of the mutexes, task priorities and stack sizes, `README.md`,
  `Configuration.json`.
- **Tests:** the unit tests do not cover `main.cpp`. The fix can only be checked in the simulator
  and on a board.
