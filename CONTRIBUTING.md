# Contributing

Thanks for looking. This is a small, friendly project: a pocket CTF for the Cardputer-ADV. You do not need a board to contribute a level, a helper topic or a doc fix.

## Quick start
```bash
git clone https://github.com/Prits3/rizzler-cardputer.git
cd rizzler-cardputer/firmware/oyster-os
python3 -m venv .venv && .venv/bin/pip install platformio
.venv/bin/pio test -e native          # 76 host tests, about 4 seconds, no board needed
.venv/bin/pio run -e cardputer-adv    # builds the firmware (needs internet the first time)
```
Flashing a board is optional: see [docs/INSTALL.md](docs/INSTALL.md).

## Ways to help
- **A new level.** Follow [docs/CREATING_MISSIONS.md](docs/CREATING_MISSIONS.md). Levels are data plus a test.
- **Ask Oyster topics.** One line each in `src/help_logic.cpp`. The tests catch keyword clashes.
- **Rizzler lines**, **docs**, **bug reports**, and **hardware reports** (especially the original Cardputer, microSD, the LED through the case, the speaker).
- Look at the [good first issues list](docs/ROADMAP.md#good-first-issues).

## Before you open a pull request
1. `pio test -e native` passes, and `pio run -e cardputer-adv` builds.
2. New logic goes in a `*_logic.cpp` file (no Arduino headers) with a test. Screens in `app_*.cpp` stay thin.
3. Keep the product offline and standalone. Pull requests that add network features, accounts or cloud services will not be merged. This is a design rule, not a judgement.
4. Do not claim hardware behaviour you did not observe. Say "built", "tested on the host" or "tested on a board" accurately, in code comments and docs alike.
5. No secrets, personal data or Wi-Fi details in code, screenshots or logs. Screenshots from the developer console can contain what is on screen, so check them.
6. **Spoilers:** read [docs/SPOILERS.md](docs/SPOILERS.md). Never put a flag in a title, README or doc, and hide anything spoilery in a collapsed section.
7. Keep the change focused. A small pull request is reviewed faster than a large one.

## Code style
Plain C++17, two-space indent, short comments that say *why*. Match the surrounding code. There is no formatter to run.

## Tests on a real board (optional)
With a board connected, `tools/deck_smoke.py` plays the game through the developer console (it resets the board's progress first and at the end):
```bash
python3 -m venv .venv && .venv/bin/pip install pyserial pillow
.venv/bin/python -I tools/deck_smoke.py --skip-wait
```
Opening the serial port resets the board; the scripts keep one connection open on purpose.

## Licence
Code, tests and documentation text are MIT ([LICENSE](LICENSE)): by contributing them you agree they are released under it, and you confirm they are yours to give (or clearly identify the third-party material and its licence). Artwork for Rizzler is CC BY 4.0 ([CREDITS.md](CREDITS.md)); artwork you contribute is accepted under the same licence unless you say otherwise, and please say how it was made (hand-drawn, AI-generated, and with what). Do not add images or text you did not make or have the right to share, and do not copy manufacturer product photos or other people's artwork.

## Conduct
Be kind and assume good faith. Help newcomers. Harassment and spoiling other people's puzzles on purpose are not welcome.
