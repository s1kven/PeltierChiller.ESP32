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
