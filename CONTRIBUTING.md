# Contributing

This file is for people changing the firmware. To install and use it, see
[README.md](README.md).

## Workflow

1. Pick a task from the project board. It needs a number, so convert a draft to an issue first.
2. Create a branch from `develop`.
3. If the change affects behaviour, propose it as a spec change and get it reviewed before
   writing code. See [Specs](#specs).
4. Implement it, build it with `pio run`, and check it on the board.
5. Archive the spec change, if there is one.
6. Open a pull request into `develop`.

`main` is for releases and is updated from `develop`.

## Branches

Always branch from an up-to-date `develop`. Use the task number in the name:

```
<type>/<task number>-<short-description>
```

Examples: `feat/12-fan-status-request`, `fix/15-crash-without-sd-card`.

`<type>` is one of the commit types below.

## Commits

Follow [Conventional Commits 1.0.0](https://www.conventionalcommits.org/en/v1.0.0/), and put
the task number in a `Refs` footer:

```
<type>[optional scope][!]: <description>

[optional body]

Refs: #<task number>
```

Example:

```
feat(serial-protocol): add fan status request

Refs: #12
```

| Type | Use for |
|---|---|
| `feat` | a new feature |
| `fix` | a bug fix |
| `refactor` | a code change that does not change behaviour |
| `perf` | a performance improvement |
| `docs` | documentation and specs only |
| `test` | tests only |
| `build` | PlatformIO settings and library versions |
| `chore` | anything else, such as tooling |

- The scope is optional. Use a feature name from `openspec/specs`, for example
  `serial-protocol`.
- Mark a breaking change with `!` or a `BREAKING CHANGE:` footer. Here that means an existing
  `Configuration.json` or a PC application using the serial protocol would stop working.
- Make one commit per logical change. If two types fit, split it.

## Simulation

You can run the firmware on your computer in the [Wokwi](https://wokwi.com) simulator, without
an ESP32 or the chiller. The simulated device has all parts from the example
`Configuration.json`, but uses its own configuration, `simulation/sdcard/Configuration.json`.

The simulation cannot prove everything. These still need a real board:

- Cooling and PID tuning: simulated temperatures change only when you change them.
- Electrical limits, such as the 3.6 V limit of the PC voltage pin, relays and noise.
- The accuracy of analog values. Set to 25 °C, the NTC shows about 22 °C, because the firmware
  corrects its value for the ADC of a real ESP32. The PC voltage is read about 1 V too high.
- Problems that appear only after hours or days.
- Saving a configuration, and the beginning of a log file. See
  [Limits of the simulated card](#limits-of-the-simulated-card).

### Setup

You need a Wokwi account and one of these tools. Both use the same files.

- **Wokwi for VS Code.** Install the extension, press F1 and select
  "Wokwi: Request a new License". Best for testing by hand, because you can change the inputs
  while the simulation runs.
- **[wokwi-cli](https://github.com/wokwi/wokwi-cli).** Create a token on the Wokwi website and
  put it in the environment variable `WOKWI_CLI_TOKEN`. Never write the token to a file in this
  repository. This tool uploads the compiled firmware to Wokwi. The firmware contains the paths
  of your PlatformIO folder, which include your user name.

### Start

```bash
pio run
```

Then press F1 in VS Code and select "Wokwi: Start Simulator", or run:

```bash
wokwi-cli . --timeout 20000
```

The simulation is much slower than real time. With `wokwi-cli`, 20 simulated seconds took about
5 minutes. The free plan stops a run after 5 minutes and includes 50 minutes per 30 days.

Wait about 5 simulated seconds after the start, because the firmware does not react to inputs
before that. The chiller turns on at about 27 % of the PC voltage slider.

Click a sensor, the BME280 or the PC voltage slider to change its value. The key `P` presses the
power button. The value of the digital potentiometer is shown in the chip console, or in the
output of `wokwi-cli`.

### Send requests

In VS Code, connect to the simulated serial port while the simulation runs:

```bash
pio device monitor -p rfc2217://localhost:4000 -b 460800 -f send_on_enter
```

Paste a request as one line and press Enter. The firmware treats everything it receives at once
as one request, so a request with line breaks does not work here.

Long requests, such as a complete configuration, arrive in several parts this way and are
rejected with `ResponseType` 101. A `write-serial` step in a
[wokwi-cli scenario](https://docs.wokwi.com/wokwi-ci/automation-scenarios) usually works, but not
right after the start.

### Change the card

Every start uses the same files, and nothing the device writes is kept.

| | VS Code: change `[[sdcard]]` in `wokwi.toml` | `wokwi-cli` option |
|---|---|---|
| Empty card | `folder` of an empty folder | `--no-sdcard` |
| Broken configuration | `folder = 'simulation/sdcard-broken'` | `--sdcard simulation/sdcard-broken` |
| Keep the written files, such as logs | copy `simulation/sdcard` to `simulation/sdcard-out`, and set `folder = 'simulation/sdcard-out'` and `writeback = true` | `--sdcard-out simulation/sdcard-out` |

Do not commit these changes to `wokwi.toml`. Git ignores `simulation/sdcard-out`.

The firmware creates the log file only after `Wifi.ReconnectionTimeout`, which is 30 simulated
seconds. That is too long for the free plan of `wokwi-cli`, so use a copy of the card folder with
a lower value.

### Limits of the simulated card

Two things fail in the simulator but work on a real board:

- Saving a configuration. The device returns `Success` false with "Failed write configuration to SD."
- The beginning of a log file. The first 512 bytes are empty.

In both cases the firmware writes more than 1024 bytes at once, and the SdFat library then uses the
SD command for several blocks (CMD25). We assume that the simulated card does not accept it. This was
not checked in Wokwi, but a card emulated without this command showed the same two failures.

Check changes to saving configurations or writing logs on a real board.

### Test scenarios

[simulation/scenarios.md](simulation/scenarios.md) lists what to test and what to expect.

### Custom parts

Wokwi has no digital potentiometer, BME280 or PWM fan, so they are in `simulation/chips`. After
changing a `.c` file, compile it and commit the `.wasm` file together with it:

```bash
wokwi-cli chip compile simulation/chips/bme280.chip.c -o simulation/chips/bme280.chip.wasm
```

## Specs

This project uses spec-driven development with [OpenSpec](https://github.com/Fission-AI/OpenSpec).
`openspec/specs` describes how each feature works now, and `openspec/changes` contains planned
changes. Small fixes that don't change behaviour don't need a proposal.

Install OpenSpec (requires Node.js 22.20 or newer):

```bash
npm install -g @fission-ai/openspec
```

Check the specs with `openspec validate --all`.

Project rules for Claude Code are in [CLAUDE.md](CLAUDE.md), and its skills are in
`.claude/skills`.
