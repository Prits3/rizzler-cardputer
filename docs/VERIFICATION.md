# Verification

What has been checked, how, and what has not. The words are used strictly:
- **host test**: a unit test running on a laptop (no hardware involved).
- **device run**: a script on a laptop driving a real Cardputer-ADV over its USB developer console (key injection, `state`, framebuffer captures). It proves the firmware's behaviour and what it draws into its framebuffer. It does not prove how anything looks, sounds or feels to a person.
- **physically verified**: a person looked, listened or held the device and recorded what they saw. **Nothing in this file is physically verified yet.**

## At a glance
| Claim | Automated check | Physically verified |
|---|---|---|
| Game logic, scoring, saves, the offline helper, Rizzler, notes, timers, the music tracker's engine and file format | 79 host tests pass | n/a |
| The firmware plays all three levels on a real board, saves survive a reboot, the Wi-Fi radio stays off | 143 of 143 device checks (the published Sound Focus build, see below). A later build with My Beats has **not** passed the complete device test yet | Not physically verified |
| **The redesigned music tracker ("Make a beat")**: first-use walkthrough, play / stop, edit a step, speed, volume, mute, Sound screen, help, New / Open / Save, unsaved-work guards, draft restore | Driven end to end on a real board through the USB console and read from framebuffer captures (the tracker part of the 135 checks) | **Not physically verified**: nobody has listened to the beats or typed on the real keyboard |
| **The physical G0 button on top of the case opens the welcome screen** | The device script sends `key g0`, which runs the same code the button runs. **That does not prove the physical button works** (that it is wired to GPIO0 as assumed and is read correctly) | **Not physically verified** |
| The welcome screen's floating animation and typing look right on the real LCD | Read from framebuffer captures (the layout is right in them) | Not physically verified |
| The victory screen is drawn | Read from framebuffer captures | Not physically verified |
| **The jingle plays through the speaker** | The firmware calls the sound path. **A driver call does not prove a sound was heard** | **Not physically verified** |
| **The RGB LED lights up, in which colours and order** | The firmware's state reports the show "active" and then ended. **That is a status flag and a pin write, not proof that light came out or that it is visible through the case** (GRB order is assumed) | **Not physically verified** |
| The real LCD, keyboard feel, microSD, battery, original Cardputer, prebuilt merged image, factory restore | none | **Not physically verified** |

The jingle, the LED show and the other hardware behaviour below are **not physically verified**, and nothing here depends on that changing. If you try any of it on a board, a [hardware report](../.github/ISSUE_TEMPLATE/hardware_report.md) is welcome; results will be recorded here only as reported.

## Host tests: 79 pass
`pio test -e native` in `firmware/oyster-os` (about 4 seconds): Rizzler 12, focus timer 6, notes 8, mission engine and scoring 16, offline helper 5, music tracker 32 (engine, save format, starter beats are valid and audible in the renderer with a level cap, drum preview, note names).
They include a shared check of every level (screen widths, point totals, hints and briefings never contain the flag, every objective is completable), saved-progress parsing (garbage, truncation, a different number of levels), and the helper (every topic reachable, no answer leaks a flag).

## Device run (`tools/deck_smoke.py`)
| Build | Result |
|---|---|
| **Tracker build with the Sound Focus redesign** (the binary flashed with the approved command) | **143 of 143 checks passed**, including the full beginner flow on the new screens (Sound Focus, Step Grid, sound list, one-screen Save, Tune, help), the 60-second idle and sleepy checks, no unexpected reset, lowest free memory about 85 KB of 320 KB, Wi-Fi radio off at the end |
| Previous tracker layout (v1 of the redesign, firmware commit `5879ab5`) | 135 of 135 |
| The run before that on the v1 tracker | 98 passed, 1 failed, then the board dropped off USB (`Device not configured`) and the run stopped. The failed check (`Space starts playback`, state read `play=0`) did not recur in the next full run. Cause not identified; cause not determined (see the USB section below) |
| Same tracker code, first run of the new script | Stopped early after 2 failed checks, both test-script expectations (Esc in the tracker returns to the Tools list, not the main menu; the script had it wrong). Every tracker check before them passed. The script was fixed and the whole suite then ran clean (135 of 135) |
| **v0.1.2 build** (the one in the release files, flashed with the approved upload command, firmware commit `d0fa133`) | **96 of 96 checks passed**, including the 60-second idle and sleepy checks and the welcome screen, G0 (console-injected), boot LED state, free hints and the shorter levels. No unexpected reset, lowest free memory 98 KB of 320 KB, Wi-Fi radio off at the end |
| v0.1.0 build (earlier release files) | 91 of 91 checks passed, including the 60-second idle and sleepy checks. No unexpected reset, lowest free memory 99 KB of 320 KB, Wi-Fi radio off at the end |
| Same build, one run earlier | 85 of 91. All six failures were one test-script step: right after leaving the Rizzler panel the script read the home screen state too early and pressed the wrong number of keys. The focus timer flow was then driven directly on the board (menu, timer, header chip kept running on another screen, finished on time, Rizzler happy) and worked; the script now waits for a readable home state |
| Earlier offline-only build | 86 of 86 (`--skip-wait`) |

What the device run covers: boot to the welcome screen, any key to the menu, G0 (injected) to the welcome screen, a fresh game, a fresh game, level 2 locked until level 1 is captured, all three levels played to the flag, hints counted, wrong / malformed flags, a flag typed with capital letters,
a victory screen on every capture with the LED show reported active and then ended, results pages, the level 3 debrief (+24 bonus), progress surviving a real reboot, a repeat win paying only the improvement,
the offline Ask Oyster helper (OFFLINE header, answers, game hint, leaving returns to the same level state), Notes, Focus timer, Tools, Settings, the idle dim and Rizzler sleeping.
Screens were also read from framebuffer captures.

### A real bug the tracker run found
While reading the first framebuffer captures of the new tracker, pressing **S** (Save) or **O** (Open) reset the board: the reset reason read `PANIC`. A breadcrumb written to retained memory showed the crash was inside the slot scan, and the loop task had only about 2.4 KB of its 8 KB stack left when it started. The cause was large local buffers (a whole beat plus file buffers) on that small stack. The fix is two-fold: those buffers are now static, and the loop stack is raised to 16 KB. After the fix Save, Open, New and Delete ran through the device script. Worth knowing: the earlier host tests could not have caught this, only a run on the real board.

### A USB drop, seen twice
During two long runs the board disappeared from USB and came back after a replug (the host reported `Device not configured`). No crash or reset was captured, and no measurement identifies the cause (power, cable, port, the board, or the host), so **the cause is undetermined**. The final build then completed two full runs without it.

## Music tracker: what was and was not checked
**Interface review** (framebuffer captures at 240 × 135 of: stopped, playing, editing a step, choosing a sound, changing tempo, saving, the Step Grid, the first-use offer, Tune and Help). Two layouts were designed first (Step Grid and Sound Focus); Sound Focus became the default and the Step Grid an optional overview. The review changed the build in these ways: the bottom of Sound Focus was too crowded and was re-spaced; the Tune screen's hint lines collided and were rewritten; the Help footer was clipped; the compact header's pill was cramped and became plain symbol-and-word text; the Grid's selected-sound label was cramped; the Save flow (a dull list followed by a separate name box) became one screen; and the play-head marker overlapped a label. What the captures show well: the play state, tempo, selected sound and its description, and the difference between a filled, a hollow, a selected and a playing step. Weak spots that remain: the two key-hint lines at the bottom are small (6 × 8 pixel text) and dim, and the Step Grid's row labels are small. Whether they are comfortable to read on the real screen is **not known**.
Checked (host test or device run, see above): the starter beats load, round-trip through the save format and are audible in the software renderer without clipping; the beginner flow on a real board (offer, walkthrough advancing by actually doing each action, Space starts and stops playback and the play head moves, moving between sounds and steps with wrap-around, adding and removing a step, tempo, volume, mute, Sound Focus / Step Grid / sound list / Tune / Help, Save with a typed name and a chosen slot, Open, New with a guard, Esc and G0 leaving with unsaved work kept as a draft and restored, Discard, Delete); and that playback keeps running through the Save screen and dialogs.
Not checked: **how any starter beat sounds** (nobody has listened; "good-sounding" is an intention, not a result), the **polish and feel** of the interface to a person using it, the sound quality and volume range through the real speaker, whether the **physical keyboard** keys map as documented (the console injects keys; the bindings come from the M5Cardputer library's layout, not from typing), the **real LCD** legibility, and audio timing under a human's actual typing (only scripted key bursts were used). Passing the automated suite does not show the interface is good.

## Not physically verified
- **Sound.** The firmware drives the speaker path for the jingle and beeps; not physically verified, so it is not known whether it is audible or sounds right.
- **The G0 button.** The device script injects `key g0` through the USB console, which runs the same handler as the button. Pressing the real button on the case has not been observed, so whether it reaches that handler is not verified.
- **RGB LED (at boot and on a win).** The firmware reports its LED show as active and then ended. That is software state: it does not show that the LED emitted light. Whether any light is visible through the case, in which colours and order (a GRB colour order is assumed), is unknown. There is one LED, so the show is one pixel changing colour.
- **The real LCD and keyboard.** Screenshots are framebuffer captures, not photos. How the colours look on the glass, and how the keys feel, are not physically verified.
- **microSD notes**, **battery behaviour**, hours-long runs.
- **The original Cardputer.**
- **The prebuilt merged image.** It is compared byte for byte with the build outputs and was assembled with the same esptool arguments PlatformIO uses for upload, but flashing that file has not been tested. The source build and upload path has.
- **Restoring the factory backup** (documented in [RECOVERY.md](RECOVERY.md), never run).

## Reproduce
```bash
cd firmware/oyster-os && pio test -e native                       # host tests
python3 -m venv .venv && .venv/bin/pip install pyserial pillow    # at the repository root
.venv/bin/python -I tools/deck_smoke.py --skip-wait               # needs a board; resets its progress at the start and end
python3 tools/check_links.py                                      # documentation links
```
