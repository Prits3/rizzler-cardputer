<p align="center">
  <img src="docs/assets/rizzler-cardputer.svg" width="720" alt="Animated product mockup: a Cardputer-ADV where Rizzler the ghost-cat blinks, fades out, and the screen types 'Welcome to my project.'">
</p>
<p align="center"><sub><b>Animated product mockup</b> (an illustration, not a photo and not a real screen recording; the screen text is made up). Real screens are <a href="#capture">further down</a>. No animation in your viewer? <a href="docs/assets/rizzler-cardputer.gif">GIF version</a>.</sub></p>

<h1 align="center">RIZZLER 💜⚡</h1>
<h3 align="center">Tiny keyboard. Big attitude. Flags to capture.</h3>

<p align="center">
An offline pocket cyberdeck with playable CTF missions, useful tools, and a ghost-cat who absolutely thinks she's in charge.<br>
Standalone firmware for the <a href="https://docs.m5stack.com/en/core/Cardputer-Adv">M5Stack Cardputer-ADV</a>. No Wi-Fi, no cloud, no laptop. <b>Your next rabbit hole fits in your pocket.</b>
</p>

<p align="center">
  <a href="#install"><b>▶ Install</b></a> ·
  <a href="#capture"><b>🎮 Explore missions</b></a> ·
  <a href="#rizzler"><b>🐾 Meet Rizzler</b></a> ·
  <a href="#contribute"><b>🛠 Contribute</b></a>
</p>

<p align="center">
  <img src="docs/assets/badge-offline.svg" alt="runs 100% offline"> <img src="docs/assets/badge-board.svg" alt="board Cardputer-ADV"> <a href="https://github.com/Prits3/rizzler-cardputer/releases/latest"><img src="docs/assets/badge-release.svg" alt="release v0.1.1"></a> <img src="docs/assets/badge-tests.svg" alt="tests: 76 host unit tests and 91 of 91 device checks"> <a href="https://github.com/Prits3/rizzler-cardputer/actions/workflows/ci.yml"><img src="https://github.com/Prits3/rizzler-cardputer/actions/workflows/ci.yml/badge.svg" alt="CI status"></a>
</p>

<img src="docs/assets/divider.svg" width="100%" alt="">

<a id="capture"></a>
## 🎮 Capture flags. Collect bragging rights.

Three short missions run inside a tiny fake terminal on the deck. You look around, read what you find, and submit a `FLAG{...}`. Hints are there if you ask, and they cost points.

<table>
<tr>
<td><img src="docs/assets/card-ctf.svg" width="270" alt="CTF missions: 3 offline levels in a fake terminal. Hidden files, chmod, logs."></td>
<td><img src="docs/assets/card-rizzler.svg" width="270" alt="Rizzler: a ghost-cat with moods and opinions. No feeding schedule."></td>
<td><img src="docs/assets/card-oyster.svg" width="270" alt="Ask Oyster: 68 predefined offline answers. Not an AI, and it says so on screen."></td>
</tr>
<tr>
<td><img src="docs/assets/card-tools.svg" width="270" alt="Pocket tools: Wi-Fi survey, music tracker, device info. The radio is on only while a tool is open."></td>
<td><img src="docs/assets/card-notes.svg" width="270" alt="Notes and checklists saved on the deck. The microSD path is untested."></td>
<td><img src="docs/assets/card-focus.svg" width="270" alt="Focus timer and stopwatch that keep running on other screens."></td>
</tr>
</table>

**What a run looks like** (spoiler-free; levels two and three keep their secrets, see the [spoiler policy](docs/SPOILERS.md)):

1. Power on. Rizzler says hi. Press `Enter` on **Missions**, then on **Lost Password**.
2. Read the briefing. You land at a prompt, `rookie:/home$`. Type `help` to see what you can use.
3. Look around: `ls` lists, `cd` moves, `cat` reads. Notice what a plain listing does *not* show you.
4. `goals` shows what is left. `hint` helps, for 5 points a nudge (three are charged), so look harder first.
5. Found something shaped like `FLAG{...}`? Submit it with `flag FLAG{...}`. Wrong tries are free.

**Flag accepted. Ego upgraded.** A captured flag gets a full-screen YAYYY!, confetti, a bouncing happy Rizzler and a points count-up. Each level scores out of 100 and earns a rank (S, A, B or C), levels unlock in order, and replays only pay the improvement. Progress survives power-off.

<details>
<summary><b>Real screens</b> (framebuffer captures from a real Cardputer-ADV, not photos of the LCD)</summary>
<br>
<table>
<tr>
<td align="center"><img src="docs/media/frames/01_home.png" width="230" alt="Home screen with the menu and Rizzler saying hi"><br><sub>Home</sub></td>
<td align="center"><img src="docs/media/frames/07_victory_b.png" width="230" alt="The YAYYY! victory screen: level 1 cleared, +95 points, rank S"><br><sub>Flag captured</sub></td>
<td align="center"><img src="docs/media/frames/09_ask_oyster.png" width="230" alt="Ask Oyster answering a question about phishing, labelled offline, not AI"><br><sub>Ask Oyster</sub></td>
<td align="center"><img src="docs/media/frames/10_rizzler.png" width="230" alt="Rizzler's panel with mood, counters and milestones"><br><sub>Rizzler's panel</sub></td>
</tr>
</table>
More: <a href="docs/media/demo.gif">demo slideshow</a> · <a href="docs/DEMO.md">how these were captured</a>
</details>

**The lights and the jingle, honestly.** The victory screen is verified in framebuffer captures. The short melody and a colour show on the board's single RGB LED are implemented, and the firmware reports them running, but the sound and the light are **not physically verified**: nobody has recorded hearing the jingle or seeing the LED through the case (the pixel is inside it). Details in [Tested, with receipts](#tested).

<img src="docs/assets/divider.svg" width="100%" alt="">

<a id="rizzler"></a>
## 🐾 Meet your pocket menace

Rizzler is a purple ghost-cat who lives on the home screen. She blinks, gets curious when you open the controls guide, cheers when you find something, and falls asleep after a minute of silence. Any key wakes her.

- **Reactions, not nagging.** She comments on discoveries and wrong flags, and celebrates every captured flag. Mission hints only appear when *you* ask.
- **Chatty, Quiet or Silent.** Press `T` in her panel, or use Settings.
- **Milestones.** Eight of them: first flag, an S rank, a level without hints, all three levels, and a few more.
- **No feeding schedule. She has other priorities.** Nothing happens to her while you are away.

<a id="oyster"></a>
## 🦪 Ask Oyster. Keep exploring.

Ask Oyster is a **helper that works entirely on the deck, using predefined answers**. It matches your question against 68 short, hand-written topics (the game, hidden files, permissions, phishing, passwords, DNS, SQL injection and so on) and replies with the closest one. Say "hint" or "I'm stuck" and you get the next hint for the level you are playing.

It is **not an AI chatbot**. It cannot answer what is not in its list; it says so, and offers `topics`. The header reads OFFLINE and every answer is labelled "Oyster (offline, not AI)". The firmware contains no network code for it. See [docs/ASK_OYSTER.md](docs/ASK_OYSTER.md).

<img src="docs/assets/divider.svg" width="100%" alt="">

<a id="install"></a>
## ⚡ Flash it. Wake the cat.

**You need:** an [M5Stack Cardputer-ADV](https://docs.m5stack.com/en/core/Cardputer-Adv), a USB-C *data* cable, and Python 3. A microSD card is optional (notes only). The original Cardputer is **untested**.

**The path that has been tested end to end:** build from source and upload.

```bash
git clone https://github.com/Prits3/rizzler-cardputer.git
cd rizzler-cardputer/firmware/oyster-os
python3 -m venv .venv && .venv/bin/pip install platformio
.venv/bin/pio run -e cardputer-adv -t upload --upload-port <port>
```

`<port>` is `/dev/cu.usbmodem…` on macOS, `/dev/ttyACM0` on Linux, `COM5` or similar on Windows. The first build downloads the toolchain, so it needs internet once.
The folder is still named `oyster-os` from an earlier name; the firmware is Rizzler CYBERDECK.

**Prebuilt image:** the [latest release](https://github.com/Prits3/rizzler-cardputer/releases/latest) (v0.1.1) has a merged image and checksums. The firmware is unchanged since v0.1.0, which is why the file names still say v0.1.0. It is checked byte for byte against the build outputs, but **flashing that file to a board has not been tested yet**. Steps are in [docs/INSTALL.md](docs/INSTALL.md#option-b-prebuilt-image-not-yet-flash-tested-by-the-maintainer).

<details>
<summary><b>Back up the factory firmware first (one minute, recommended)</b></summary>

```bash
pip install esptool
esptool.py --chip esp32s3 --port <port> --baud 921600 read_flash 0 0x800000 cardputer-factory-backup.bin
shasum -a 256 cardputer-factory-backup.bin
```

Restore steps (documented, not yet exercised) are in [docs/RECOVERY.md](docs/RECOVERY.md). Keep the backup private; it can hold settings the demo saved.
</details>

<a id="controls"></a>
## ⌨️ Small keyboard. Here's the cheat sheet.

The Cardputer has no arrow keys, so the four keys by the right shift act as arrows.

| Action | Key |
|---|---|
| Up / Down | `;` `.` |
| Left / Right | `,` `/` |
| Select | `Enter` |
| Back | `Esc` (the key that types `` ` ``) |
| **Home from anywhere** | `Opt` |
| Complete a name in the terminal | `Tab` |
| Recall earlier commands | `Fn` + `;` and `Fn` + `.` |

Every screen shows its own keys in the footer. Full list: [docs/CONTROLS.md](docs/CONTROLS.md).

<img src="docs/assets/divider.svg" width="100%" alt="">

<a id="hood"></a>
## 🧠 Under the tiny hood

C++ on Arduino-ESP32 (ESP32-S3), built with PlatformIO on M5Cardputer and M5Unified. About 1.25 MB: 37% of the app partition and 20% of RAM.

```
 keys ─► ui.* / home.* ─► app_*.cpp (screens) ─► *_logic.cpp   pure C++, no Arduino headers,
              │                    │                           unit-tested on a laptop
              │                    └─► mission_case.cpp        the 3 levels, as plain data
              ▼
     M5Cardputer / M5Unified ─► 240x135 LCD · keyboard · speaker · 1 RGB LED · flash
```

- **Logic is split from hardware.** Everything testable without a Cardputer is, and the suite runs in about 4 seconds on a laptop.
- **Levels are data, not code.** A level is a table of files, objectives and hints, so [writing a new one](docs/CREATING_MISSIONS.md) needs no engine changes.
- **Nothing blocks input.** The victory animation, jingle and LED show are driven by elapsed time, so a key press is never missed.
- **Progress survives updates.** The save format tolerates a different number of levels, so adding a level does not wipe anyone's score.
- **Offline is enforced, not promised.** There is no network code for the game or the helper, and the debug console reports whether the Wi-Fi radio is on, so the device test can assert it stays off.
- **A library gap, worked around openly.** M5Unified 0.2.29 never initialises the board's RGB LED, so the firmware drives that pin directly. [Details](docs/ARCHITECTURE.md).

<a id="tested"></a>
## 🧪 Tested, with receipts

| What | Result | Kind of evidence |
|---|---|---|
| 76 unit tests (missions, scoring, Rizzler, helper, notes, timer, tracker) | Pass | Automated, on a laptop |
| Scripted run on a real Cardputer-ADV: all three levels played, wrong and malformed flags, victory screens, a reboot, the offline helper, 60 s idle and sleepy checks | **91 of 91** checks pass; Wi-Fi radio stayed off; lowest free memory 99 KB of 320 KB | Automated, driving the real board over USB; reads firmware state and framebuffer captures |
| Build and unit tests on GitHub Actions | Pass | Automated |
| **Jingle through the speaker** | **Not physically verified** | Implemented. A driver call does not prove a sound was heard |
| **RGB LED colours, order, visibility through the case** | **Not physically verified** | Implemented. The driver call and the firmware's "show running" report do not prove any light appeared |
| Real LCD look, keyboard feel, microSD, battery, the original Cardputer, the prebuilt merged image, restoring the factory backup | **Not physically verified** | Not done |

The scripted run proves the firmware behaves as intended. It cannot prove how the device looks, sounds or feels. Method, the earlier 85/91 run (a test-script timing bug, explained) and a USB drop seen twice: [docs/VERIFICATION.md](docs/VERIFICATION.md).

**Got a Cardputer-ADV?** If you try the victory celebration (Settings > Test celebration) or anything else in the last two rows, a [hardware report](https://github.com/Prits3/rizzler-cardputer/issues/new?template=hardware_report.md) is welcome.

<img src="docs/assets/divider.svg" width="100%" alt="">

<a id="contribute"></a>
## 🛠 Build something Rizzler would approve of

- **A new mission.** Levels are data plus a test: [docs/CREATING_MISSIONS.md](docs/CREATING_MISSIONS.md).
- **Ask Oyster topics.** One line each in `src/help_logic.cpp`.
- **Rizzler lines, docs, hardware reports.** The original Cardputer, microSD and the LED through the case are especially wanted.
- **Found a bug? Rizzler is blaming you.** [Open an issue](https://github.com/Prits3/rizzler-cardputer/issues/new/choose) anyway. Please mark anything that gives away a flag as a spoiler.

Start with [CONTRIBUTING.md](CONTRIBUTING.md) and the [roadmap](docs/ROADMAP.md) (it has good first issues). The product stays offline and standalone, so network features will not be merged.

<details>
<summary><b>All the docs</b></summary>

[Install](docs/INSTALL.md) · [Recovery](docs/RECOVERY.md) · [Controls](docs/CONTROLS.md) · [The game](docs/GAME.md) · [Create a mission](docs/CREATING_MISSIONS.md) · [Ask Oyster](docs/ASK_OYSTER.md) · [Rizzler](docs/RIZZLER.md) · [Architecture](docs/ARCHITECTURE.md) · [Verification](docs/VERIFICATION.md) · [Spoiler policy](docs/SPOILERS.md) · [Security](SECURITY.md) · [Roadmap](docs/ROADMAP.md) · [Demo](docs/DEMO.md)
</details>

## Credits and licence

**Code: [MIT](LICENSE)**, covering the original code, tests, tools and documentation text. **Rizzler's artwork and animation (`assets/rizzler/`) and the screen captures in `docs/media/`: [CC BY 4.0](assets/rizzler/CC-BY-4.0.txt)**, to the extent the owner holds rights in them. They were generated with ChatGPT image generation, so the owner makes no claim that copyright subsists in them or that nobody else has rights in them. Credit wording: [assets/rizzler/NOTICE.md](assets/rizzler/NOTICE.md).

**The animated mockup at the top** (and its GIF and the social preview) contains a device picture that was generated with ChatGPT using an M5Stack product image as a visual reference. It is **not cleared for redistribution**, so those three files are not licensed under MIT or CC BY; please do not reuse them. An original stylised drawing is available as [docs/assets/rizzler-cardputer-stylised.svg](docs/assets/rizzler-cardputer-stylised.svg). Third-party code and trademarks keep their own terms. Provenance and the full scope: [CREDITS.md](CREDITS.md).

Built on [M5Cardputer](https://github.com/m5stack/M5Cardputer), M5Unified and M5GFX (MIT), the Arduino-ESP32 core (LGPL-2.1) and PlatformIO. The music tracker is adapted from [Cardputer-Adv-Tracker](https://github.com/qwertyuu/Cardputer-Adv-Tracker) (MIT). Not affiliated with or endorsed by M5Stack.

<p align="center"><b>If this little menace earned a place in your pocket, give the repo a star.</b></p>
