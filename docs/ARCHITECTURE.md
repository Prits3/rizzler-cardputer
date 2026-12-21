# Architecture

One firmware image, no network code, no background services. It is built so that the interesting parts can be tested without a board.

## Layers
```
hardware      M5Cardputer / M5Unified (display, keyboard, speaker, RGB LED pin, power)
    |
ui.*          one 240x135 canvas, key polling, menus, toasts, beeps, the jingle, the idle/dim service loop
    |
app_*.cpp     screens: missions, chat, tools, notes, focus, settings; home.cpp is the home screen and the Rizzler panel
    |
*_logic.cpp   pure C++ with no Arduino headers: mission engine, game state, Rizzler's moods and speech, help table,
              notes, focus timer, tracker DSP and song model
```
Anything in the bottom layer builds with a normal compiler. That is what `pio test -e native` does (76 tests, about 4 seconds).
`platformio.ini` lists exactly which `*_logic.cpp` files the native environment compiles.

## Engineering decisions

**Levels are data.** `mission_case.cpp` is a table of files, objectives, hints and points. The engine interprets it: `ls`, `cd`, `cat`, `grep`, `chmod`, `msgs`, `hint`, `flag`, tab completion.
A shared test checks every level for line widths, point totals, flag leaks and completability, so a new level inherits those guarantees ([guide](CREATING_MISSIONS.md)).

**The shell is a simulator.** It is a command interpreter over an in-memory file table. Dangerous commands are refused inside the story, and nothing reaches the device, a file or a network.

**No blocking waits in the UI.** Animation is driven by elapsed time (`millis()`), key polling happens every frame, and the jingle and LED show are advanced from `ui::service()`. A key press during the victory screen is never lost.
The LED show restores the previous LED state when it ends.

**Small, versioned saves.** Settings and progress live in NVS as short text records with tolerant parsers: garbage yields defaults, and a record from a build with a different number of levels keeps what it can.
Notes are written atomically (temp file, verify, rename) so a power cut keeps the old copy, and the internal filesystem is never formatted automatically.

**Offline by construction.** There is no Wi-Fi client, HTTP stack or pairing in the game or in Ask Oyster. The optional Wi-Fi survey and connectivity tool turn the radio on only while open and off when you leave.
The debug console reports the radio mode (`radio=0` means off) so the device test can assert it.

**An honest helper.** Ask Oyster is a keyword-matched table of hand-written answers (`help_logic.cpp`), labelled "offline, not AI" on screen. A test checks that every topic is reachable by its main keyword, that answers fit the screen,
and that no answer can reveal a flag. See [ASK_OYSTER.md](ASK_OYSTER.md).

**A library gap worked around, openly.** M5Unified 0.2.29 defines its RGB LED set-up but never calls it, so `M5.Led` stays disabled. `lights.cpp` drives the LED pin directly with the Arduino core's `neopixelWrite`,
and only on the Cardputer board types.

## Developer console
Always compiled in, harmless when nothing reads it. Over USB serial at 115200:
`help`, `state` (screen, detail, heap, radio, points, ...), `key <name> [n]`, `type <text>`, `shot` (framebuffer as base64), `led r g b`, `win` (sound and lights only).
Injected keys behave like real ones. `tools/deck_smoke.py` is a scripted playthrough with more than 80 checks built on it; `tools/capture_demo.py` and `tools/build_media.py` make the README media.

## Repository layout
```
firmware/oyster-os/   the firmware (PlatformIO project) and its host tests
assets/rizzler/       Rizzler's sprite sheet and clip timing; tools/make_rizzler_assets.py turns them into src/rizzler_frames.h
tools/                device console client, smoke test, media tools
docs/                 everything else
```
