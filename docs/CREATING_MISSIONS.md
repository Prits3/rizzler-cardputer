# Creating a mission (a new level)

A level is **data**: a table in [`mission_case.cpp`](../firmware/oyster-os/src/mission_case.cpp) describing a fictional file system, what counts as progress, the hints and the points. The engine in `mission_logic.cpp` needs no changes for a normal level.
You can write and test one on a laptop in minutes, with no board attached.

> Level files contain flags, so reading them is a spoiler for the existing three levels. Use your own level as the example while you learn. See the [spoiler policy](SPOILERS.md).

## The shape of a level

`CaseData` (see `mission_logic.h`) has these parts:

| Part | What it is | Limit |
|---|---|---|
| `id`, `title`, `place`, `tagline`, `skill`, `minutes` | Names shown in the level list and card | tagline and skill: 30 characters |
| `briefing` | What the player reads first | 38 columns per line |
| `user` | The prompt name, like `rookie` in `rookie:/home$` | |
| `files` | `{path, text, mode}`: absolute lower-case paths. A name starting with `.` is hidden from plain `ls` | at most 32 files |
| `msgs` | Optional mail, read with `msgs` / `msg N` | |
| `clues` | The **objectives** (see below) | 1 to 8 |
| `flag` | `FLAG{...}`, appears in exactly one file | |
| `flagHint[3]` | Hints for the final step. Never the flag | 76 characters each |
| `qs` | 0 or exactly 4 debrief questions (optional bonus) | |
| points and times | `flagPts + objPts + speedPts + 4*qPts == 100`; `fastMs`, `slowMs` for the speed score | |

File modes: `FM_OPEN` (readable), `FM_LOCKED` (yours: `chmod +r` makes it readable), `FM_ROOT` (owned by root: `chmod` is refused, it can never be read).

## Objectives (`CaseClue`)
Each one has a `goal` (what to do, no spoilers, 36 characters), a `summary` (what was found, 36 characters) and three progressive `hint`s: a nudge, where to look, what to type.
An objective is completed by one of:
- **Reading something:** `phrase` is matched (case-insensitively) against lines the player actually sees from a given file or message.
- **An event** (`file = kEvent`): `"ls-a"` (listed a folder with hidden entries using `-a`), `"ls-l"`, `"denied"` (hit permission denied), `"chmod:<absolute path>"`.

## Add a level, step by step
1. Write your level's files, objectives and `CaseData` entry in `mission_case.cpp`, and append it to `LEVELS`.
2. Raise `kLevelCount` in `mission_logic.h`. Up to ten levels are supported today (progress is saved under `ms0`..`ms9`).
3. Add a playthrough test in `firmware/oyster-os/test/test_mission/test_main.cpp`, next to the existing ones: run the commands a player would, assert each objective completes and the flag is accepted.
4. Run the tests:
   ```bash
   cd firmware/oyster-os
   pio test -e native
   ```
   The shared content test checks every level automatically: line widths, point totals, that hints and briefings never contain the flag, that the flag appears in exactly one file, that every objective can really be completed, and that only documentation IP ranges (`10.x`, `192.0.2.x`, `198.51.100.x`, `203.0.113.x`) are used.
5. Build and, if you have a board, play it: `pio run -e cardputer-adv -t upload --upload-port <port>`.

Saved progress is safe when you add a level: an older save with fewer levels keeps everything it had, and a new level starts locked until the previous one is captured.

## Design tips
- One idea per level. Level 1 teaches that listings hide things; level 2 that permissions are a rule, not a wall; level 3 that evidence needs reading.
- Stay in the fiction. Everything is fictional and no command reaches a real system; keep company names, hosts and addresses invented.
- Hints should get cheaper to follow, never to read. The first hint points, the last one tells the command.
- Aim for 3 to 6 minutes. The speed score is generous on purpose.
- Do not make the player type something the keyboard makes miserable (long paths, many symbols). Tab completion helps, but not with arguments.

When you open a pull request, say which skill the level teaches, how long it took you, and put anything that reveals the flag inside a spoiler block.
