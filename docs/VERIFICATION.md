# Verification

What has been checked, how, and what has not. The words are used strictly:
- **host test**: a unit test running on a laptop (no hardware involved).
- **device run**: a script on a laptop driving a real Cardputer-ADV over its USB developer console (key injection, `state`, framebuffer captures). It proves the firmware's behaviour and what it draws into its framebuffer. It does not prove how anything looks, sounds or feels to a person.
- **physically verified**: a person looked, listened or held the device and recorded what they saw. **Nothing in this file is physically verified yet.**

## At a glance
| Claim | Automated check | Physically verified |
|---|---|---|
| Game logic, scoring, saves, the offline helper, Rizzler, notes, timers | 76 host tests pass | n/a |
| The firmware plays all three levels on a real board, saves survive a reboot, the Wi-Fi radio stays off | 91 of 91 device checks | Not physically verified |
| The victory screen is drawn | Read from framebuffer captures | Not physically verified |
| **The jingle plays through the speaker** | The firmware calls the sound path. **A driver call does not prove a sound was heard** | **Not physically verified** |
| **The RGB LED lights up, in which colours and order** | The firmware's state reports the show "active" and then ended. **That is a status flag and a pin write, not proof that light came out or that it is visible through the case** (GRB order is assumed) | **Not physically verified** |
| The real LCD, keyboard feel, microSD, battery, original Cardputer, prebuilt merged image, factory restore | none | **Not physically verified** |

The jingle, the LED show and the other hardware behaviour below are **not physically verified**, and nothing here depends on that changing. If you try any of it on a board, a [hardware report](../.github/ISSUE_TEMPLATE/hardware_report.md) is welcome; results will be recorded here only as reported.

## Host tests: 76 pass
`pio test -e native` in `firmware/oyster-os` (about 4 seconds): Rizzler 12, focus timer 6, notes 8, mission engine and scoring 16, offline helper 5, music tracker 29.
They include a shared check of every level (screen widths, point totals, hints and briefings never contain the flag, every objective is completable), saved-progress parsing (garbage, truncation, a different number of levels), and the helper (every topic reachable, no answer leaks a flag).

## Device run (`tools/deck_smoke.py`)
| Build | Result |
|---|---|
| **Final build, v0.1.0** (the one in the release files) | **91 of 91 checks passed**, including the 60-second idle and sleepy checks. No unexpected reset, lowest free memory 99 KB of 320 KB, Wi-Fi radio off at the end |
| Same build, one run earlier | 85 of 91. All six failures were one test-script step: right after leaving the Rizzler panel the script read the home screen state too early and pressed the wrong number of keys. The focus timer flow was then driven directly on the board (menu, timer, header chip kept running on another screen, finished on time, Rizzler happy) and worked; the script now waits for a readable home state |
| Earlier offline-only build | 86 of 86 (`--skip-wait`) |

What the run covers: boot to home, a fresh game, level 2 locked until level 1 is captured, all three levels played to the flag, hints counted, wrong / malformed / wrong-case flags,
a victory screen on every capture with the LED show reported active and then ended, results pages, the level 3 debrief (+24 bonus), progress surviving a real reboot, a repeat win paying only the improvement,
the offline Ask Oyster helper (OFFLINE header, answers, game hint, leaving returns to the same level state), Notes, Focus timer, Tools, Settings, the idle dim and Rizzler sleeping.
Screens were also read from framebuffer captures.

### A USB drop, seen twice
During two long runs the board disappeared from USB and came back after a replug (the host reported `Device not configured`). A crash loop would still show up on USB, so it looks like a physical or host-side USB event rather than a firmware fault,
but that is an inference, not a measurement. The final build then completed two full runs without it.

## Not physically verified
- **Sound.** The firmware drives the speaker path for the jingle and beeps; not physically verified, so it is not known whether it is audible or sounds right.
- **RGB LED.** The firmware reports its LED show as active and then ended. That is software state: it does not show that the LED emitted light. Whether any light is visible through the case, in which colours and order (a GRB colour order is assumed), is unknown. There is one LED, so the show is one pixel changing colour.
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
