# Rizzler CYBERDECK

**A pocket CTF for the M5Stack Cardputer-ADV: solve three offline hacking puzzles in a tiny fake terminal while Rizzler, a purple ghost-cat, judges you.**

![Rizzler CYBERDECK: home screen, pocket terminal, victory screen and the offline helper](docs/media/hero.png)

<sub>Framebuffer captures from a real Cardputer-ADV, stitched together. Not photos of the LCD. [How they were made](docs/DEMO.md).</sub>

![Platform](https://img.shields.io/badge/ESP32--S3-Cardputer--ADV-5b8def) ![Offline](https://img.shields.io/badge/runs-100%25%20offline-2ea44f) ![Release](https://img.shields.io/badge/release-v0.1.0-orange) [![CI](https://github.com/Prits3/rizzler-cardputer/actions/workflows/ci.yml/badge.svg)](https://github.com/Prits3/rizzler-cardputer/actions/workflows/ci.yml)

**Why you might want it**
- **A real puzzle in your pocket.** Three short levels (about 3, 4 and 6 minutes) teach hidden files, file permissions and log reading by making you do them. No account, no Wi-Fi, no laptop.
- **It has a personality.** Rizzler reacts to what you find, nudges you when you ask, and throws a proper YAYYY! celebration when you capture a flag.
- **It is a whole little device.** Besides the game: notes and checklists, a focus timer, Wi-Fi survey tools and a music tracker, on a 240x135 screen and a tiny QWERTY keyboard.

[Demo](docs/DEMO.md) · [Install](docs/INSTALL.md) · [Controls](docs/CONTROLS.md) · [Documentation](#documentation) · [Contribute](CONTRIBUTING.md)

## What is in it

| | Feature | State |
|---|---|---|
| Game | Three CTF levels: *Lost Password* (hidden files), *Locked Drawer* (permissions, `chmod`), *Night Shift* (logs, mail, a hidden locked file, plus a four-question debrief) | Available |
| Game | Local flag checking, progressive hints (5 points each, three are charged), a score out of 100, ranks S/A/B/C, levels that unlock in order, progress that survives power-off | Available |
| Game | Victory screen with confetti, a jingle and a colour show on the RGB LED | Available. The sound and the LED light through the case are [not yet verified by a human](docs/VERIFICATION.md) |
| Rizzler | Idle, curious, happy and sleepy moods, short reactions, eight milestones, a chatter level you control | Available |
| Ask Oyster | An **offline helper with predefined answers**: 60+ hand-written topics about the game and cyber basics, plus game hints. A fixed list, not an AI chatbot, and it says so on screen | Available |
| Tools | Wi-Fi survey (listens only), connectivity check (optional), device info, music tracker | Available |
| Notes | Notes and checklists on microSD or internal flash | Available. The microSD path is untested: no card was available |
| Focus | Timer and stopwatch that keep running on other screens | Available |
| More levels, mission packs loaded from microSD | | Planned: see the [roadmap](docs/ROADMAP.md) |

Everything in the game is fiction. The terminal is a small simulator: no command can touch the device, a network or a real file.

## Hardware and install

**You need:** an [M5Stack Cardputer-ADV](https://docs.m5stack.com/en/core/Cardputer-Adv) and a USB-C data cable. A microSD card is optional (notes only). The original Cardputer is **untested**.

The path that has been tested end to end (needs Python 3):

```bash
git clone https://github.com/Prits3/rizzler-cardputer.git
cd rizzler-cardputer/firmware/oyster-os
python3 -m venv .venv && .venv/bin/pip install platformio
.venv/bin/pio run -e cardputer-adv -t upload --upload-port <port>
```

`<port>` is `/dev/cu.usbmodem…` on macOS, `/dev/ttyACM0` on Linux, `COM5` or similar on Windows. [docs/INSTALL.md](docs/INSTALL.md) also covers a prebuilt image with checksums, how to
**back up the factory firmware first**, and how to [get back to it](docs/RECOVERY.md). The folder is still called `oyster-os` from an earlier name; the firmware is Rizzler CYBERDECK.

## Play your first mission

1. Power on. Rizzler says hi. Press `Enter` on **Missions**, then on **Lost Password**.
2. Read the briefing. You land at a prompt, `rookie:/home$`. Type `help` to see the commands you have.
3. Look around: `ls` lists, `cd` moves, `cat` reads. Notice what a plain listing does *not* show you.
4. Type `goals` at any time to see what is left. Stuck? `hint` costs 5 points, so look harder first.
5. When you find something that looks like `FLAG{...}`, submit it: `flag FLAG{...}`. Wrong tries cost nothing.

Levels two and three are harder, and their answers are not in this README. Please keep it that way: see the [spoiler policy](docs/SPOILERS.md).

## Controls

The Cardputer has no arrow keys, so `;` `.` `,` `/` act as up, down, left and right.

| Action | Key |
|---|---|
| Move | `;` `.` `,` `/` (or `Fn` + arrows) |
| Select, back, **home** | `Enter`, `Esc`, `Opt` |
| Complete a name in the terminal | `Tab` |
| Recall earlier commands | `Fn` + `;` and `Fn` + `.` |

Every screen shows its own keys in the footer. Full list: [docs/CONTROLS.md](docs/CONTROLS.md).

## How it is built

Firmware for the ESP32-S3 in C++ on Arduino-ESP32, built with PlatformIO, M5Cardputer and M5Unified. About 1.25 MB: 37% of the app partition and 20% of RAM.

```
firmware/oyster-os/src/
  *_logic.cpp        pure logic with no Arduino headers: missions, scoring, Rizzler's moods, help, notes, timers, tracker  (unit tested on a laptop)
  app_*.cpp          screens: missions, Ask Oyster, tools, notes, focus, settings
  ui.*, home.*       one shared canvas, key handling, menus, toasts, sound
  mission_case.cpp   the three levels, as plain data
```

A few decisions worth knowing about ([more](docs/ARCHITECTURE.md)):
- **Logic is split from hardware.** Everything that can be tested without a Cardputer is, and the whole suite runs in about 4 seconds on a laptop.
- **Levels are data, not code.** A level is a table of files, objectives and hints, so [writing a new one](docs/CREATING_MISSIONS.md) needs no engine changes.
- **Nothing blocks input.** The victory animation, jingle and LED show are driven by elapsed time and a service loop, so a key press is never missed.
- **Saved progress survives updates.** The progress record tolerates a different number of levels, so adding a level does not wipe anyone's score.
- **Offline is enforced, not promised.** The firmware contains no network code for the game or the helper, and the debug console reports whether the Wi-Fi radio is on, so the device test can check it stays off.

## Verification, limits and what is next

- **Checked:** 76 host unit tests, and a scripted run on a real Cardputer-ADV that plays all three levels (wrong and malformed flags, victory screens, a reboot, the offline helper) and confirms the Wi-Fi radio never switched on. Method and results: [docs/VERIFICATION.md](docs/VERIFICATION.md).
- **Not checked by a human yet:** the speaker, whether the RGB LED shines through the case and in which colours, the feel of the real keyboard and LCD, microSD, battery behaviour.
- **Limits:** the board has one RGB LED, so the light show is one pixel changing colour, not a light bar. The helper only knows what is in its list. The original Cardputer is untested.
- **Roadmap and good first issues:** [docs/ROADMAP.md](docs/ROADMAP.md).

## Documentation

[Install](docs/INSTALL.md) · [Recovery](docs/RECOVERY.md) · [Controls](docs/CONTROLS.md) · [The game](docs/GAME.md) · [Create a mission](docs/CREATING_MISSIONS.md) · [Ask Oyster](docs/ASK_OYSTER.md) · [Rizzler](docs/RIZZLER.md) · [Architecture](docs/ARCHITECTURE.md) · [Verification](docs/VERIFICATION.md) · [Spoiler policy](docs/SPOILERS.md) · [Roadmap](docs/ROADMAP.md) · [Demo](docs/DEMO.md)

## Contributing

New levels, helper topics, Rizzler lines and hardware reports are all welcome. Start with [CONTRIBUTING.md](CONTRIBUTING.md), and mark anything that gives away a flag as a spoiler.

If you enjoy it, a star helps other Cardputer owners find it. No pressure.

## Credits and licence

Built on [M5Cardputer](https://github.com/m5stack/M5Cardputer), M5Unified and M5GFX (MIT), the Arduino-ESP32 core and PlatformIO. The music tracker is adapted from
[Cardputer-Adv-Tracker](https://github.com/qwertyuu/Cardputer-Adv-Tracker) (MIT). Rizzler's artwork was supplied by the project owner. Full attributions: [CREDITS.md](CREDITS.md).

**Licence: not chosen yet.** Until a licence file is added, all rights are reserved by the author. The owner still has to pick one and confirm the terms for the Rizzler artwork ([CREDITS.md](CREDITS.md)).
