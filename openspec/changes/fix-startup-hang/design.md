# Design

## Context

See `proposal.md` for the problem. These facts explain it:

- `setup()` and `loop()` run in one task with priority 1, always on core 1.
- `setup()` first creates `readCommunicationDataTask` (priority 3) and then `trySetupConfigTask`
  (priority 4), which reads the configuration. Both can run on either core.
- `readCommunicationDataTask` never waits. It ends each round with `taskYIELD()`, which only gives
  way to tasks of the same or a higher priority. On core 1 it therefore stops `setup()` for good,
  before `trySetupConfigTask` exists.
- The watchdog that restarts the device after 5 seconds only checks core 0, so it does not help.

All other tasks already have a pause in their loop.

## Goals / Non-Goals

**Goals:**

- `setup()` always finishes, on any core and at any processor speed.
- Requests are handled as before.

**Non-Goals:**

- A new way to receive requests.
- Changes to the priorities, cores or stack sizes of the tasks.

## Decisions

### Pause for one tick in each round

`readCommunicationDataTask` starts each round with `vTaskDelay(1)`, before it takes the first
mutex. The other tasks also pause at the start of the round, and no mutex is held during the pause.

A tick is 1 ms in this framework. The value is written in ticks and not as
`1 / portTICK_PERIOD_MS`: with a longer tick, that would become 0, which is no pause, and the hang
would return.

The pause also lets `loop()` run, which would otherwise be stopped in the same way after startup.
`loop()` starts the timer for the daily log file. This effect was found by reading the code and has
not been observed.

Alternatives:

- **Create `trySetupConfigTask` first.** This would fix the start, but `loop()` could still be
  stopped. With the pause it adds nothing.
- **Give the task priority 1.** It would share the core with `setup()`, but would still use all free
  processor time, and requests would wait for every other task.
- **Run the task only on core 0.** The watchdog checks that core, so the task could cause restarts.
- **Wake the task only when data arrives.** This is the cleanest solution, but it is a larger change
  to code that the unit tests do not cover. The pause is enough for this problem.

## Risks / Trade-offs

- **Requests are read up to about 1 ms later.** → The receive buffer holds 4096 bytes and about 46
  bytes arrive per millisecond, so nothing is lost.
- **Two requests sent within about 1 ms are more likely to be read as one.** → The spec already
  says that the sender must send one request at a time.
- **Long requests can arrive in several parts.** The framework passes on received data in blocks of
  120 bytes, about 2.6 ms apart. The pause is shorter than that, so it should make no difference. →
  Check a complete configuration on the board, because this comes from reading the code only.
- **The timing of the other tasks changes slightly.** Today this task holds all mutexes almost all
  the time. With the pause, the others wait less. → Check the status messages, chiller and fans on
  the board.
- **The hang depends on timing.** A few successful starts on a board do not prove much. → The proof
  is the simulator at 4 and 6 MHz, where the old firmware hung every time.
