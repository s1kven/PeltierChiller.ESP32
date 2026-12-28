# Design

## Context

See `proposal.md` for the problem. These facts about the SD card library (SdFat 2.3) shape the fix:

- There is no atomic replace, and `rename` fails if the target exists.
- On the ESP32 the library has one sector cache. When it deletes or empties a file, it marks the
  space as free on the card *before* it changes the directory entry. If the power fails in between,
  the file looks intact, but its space is free, and the next log file overwrites it.
- After a failed write the library keeps the unwritten sector and tries it again before every other
  access. While the card rejects writes, even reading fails.
- After a failed read the library cannot read the same sector again until it has read another one. If
  this is the sector of the directory, every access fails until a restart.
- `FileService::readFile` never ends when the card stops answering in the middle of a file.

All five mutexes are held during requests 51 and 52, and the task stack has 4096 bytes.

## Goals / Non-Goals

**Goals:**

- One moment decides between the previous and the new configuration: writing one directory sector.
- No writing at startup, because `trySetupConfigTask` can read the file every 100 ms.

**Non-Goals:**

- Protection from a card that damages other sectors when it loses power.
- Changes to `main.cpp`, the log code, or `ErrorRequest`. Other open pull requests change them.

## Decisions

### Keep the previous configuration in a second file and write in place

A file is written in this order: set its length to 1 byte, write the content, read it back and
compare, then set the full length. Until the last step the directory says 1 byte, so an unfinished
file can always be recognised. A file keeps its space on the card, so the free-space problem above
does not occur.

A save uses this twice. The table shows what is left if it stops during a step:

| Step | `/Configuration.json` | `/CONFIG.BAK` | The device starts with |
|---|---|---|---|
| 1. Copy the current file to `/CONFIG.BAK` | previous | unfinished | previous |
| 2. Write the new content to `/Configuration.json` | unfinished | previous | previous, from `/CONFIG.BAK` |
| 3. Set the length of `/CONFIG.BAK` to 1 byte | new | previous or unfinished | new |

If `/Configuration.json` is already unfinished, step 1 is skipped, because `/CONFIG.BAK` has the last
good configuration. If neither file can be read completely, the save fails and changes nothing. If
only step 3 fails, the save is successful, because the copy is not used while
`/Configuration.json` is complete.

Alternatives, measured by cutting the power after every sector write of a save on an emulated card
with 4 layouts and different file sizes. The first two rows are from a prototype, the last one from
the real code:

| Order | Sector writes | Configuration lost |
|---|---|---|
| Today | 6 | at 3-5 of 7 moments |
| New content in a second file, delete the old file, rename (as in the issue) | 13-15 | at 2-3 of 14-16 moments |
| This design | 10-34 | never, 854 moments |

With this design, a second power cut during the next save was also tested: 5110 combinations,
nothing lost.

### Read the content back

Comparing only the length does not notice a card that accepts data and loses it. The emulated card
did this, and today's code reported success. The library has only one sector cache, so the content is
really read from the card.

### Use `/CONFIG.BAK` only after an unfinished save

It is used only when `/Configuration.json` has 1 byte or cannot be read to its end, and
`/CONFIG.BAK` is complete.

- A file edited, broken or deleted by hand is never hidden by an old copy.
- `/CONFIG.BAK` is emptied after each successful save. Otherwise one read error could start the
  device with an old configuration. Now it is reported, and the device tries again as today.
- Requests 20 and 52 and the startup use the same function, so they always agree. Request 20
  returns the previous configuration with `Success` true.
- The startup only reads. The next successful save repairs `/Configuration.json`.

### The name `/CONFIG.BAK`

A name with up to 8+3 characters needs one directory entry. `/Configuration.bak` needs three. In one
layout a power cut between them made the file impossible to find later.

### Load the file system again after an error

This drops the unwritten sector and ends the failed read, so request 20 works at once. It reads a few
sectors and does not start the card again. If it fails, the next access tries it again, also when a
log is written. Otherwise a short fault during a save would stop the logs until a restart. No other
file is open at that moment, because the log mutex is held.

If the card did not work when the device started, this is not done, as today.

### Where the code goes

`FileService` writes one file safely and says whether a file is complete. The order of the steps and
the choice of the file are in `ConfigurationService`, so the unit tests can stop a save after each
step. `FileService` is not part of the unit tests. It is checked with the emulated card.

## Risks / Trade-offs

- **A save takes longer.** With FAT32 and files of 1.5-9 KB it needs 10-30 sector writes and 34-78
  sector reads. Today a file of 1.5 KB needs 6 of each. This was counted on the emulated card. About
  0.1 s more is an estimate, because it depends on the card. → Measure the time until the reply on
  the board.
- **Stack and memory.** Saving and reading need 80 bytes more stack, and the previous file as text on
  the heap (1.5-4 KB) for a moment. → No new buffers on the stack.
- **While the file is missing, each attempt at startup reads about 10 sectors**, because a missing
  file and a card error look the same to the library. → It only reads, and the attempts stay 100 ms
  apart.
- **The card is completely full.** The first save needs space for `/CONFIG.BAK` and fails, but the
  previous configuration stays. Later saves need new space only if a file is larger than one cluster.
  → `Success` is false, and deleting a log file solves it.
- **The user deletes `/CONFIG.BAK` after an unfinished save.** The configuration is lost. → A note in
  `README.md`.
- **exFAT cards are not tested**, only FAT16 and FAT32. `README.md` asks for FAT32.
- **The emulated card follows the SD protocol, not a real product.** → A real card has to be checked
  on the board.
