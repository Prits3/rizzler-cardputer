# Roadmap and good first issues

Honest status first: this is a first release (v0.1.0). The list below is intent, not a promise or a schedule.

## Ideas for later (not built)
- **More levels.** Likely themes: reading a web log, spotting a lookalike domain, a small crypto/encoding puzzle. The engine already supports it ([guide](CREATING_MISSIONS.md)).
- **Mission packs from microSD.** Load extra levels from a text file instead of rebuilding the firmware. Needs a safe, size-limited format and a validator. This is the biggest open design question.
- **A prebuilt web flasher.** One-click install from a browser. Needs a hosted page and a tested merged image.
- **A better light show** if someone confirms what the board's LED looks like through the case.
- **Original Cardputer support**, once someone with that board reports what works.

## Good first issues
Small, self-contained, and each has a test or a clear way to check it.

| Task | Where | Check |
|---|---|---|
| Add three more Ask Oyster topics (one line each) | `src/help_logic.cpp` | `pio test -e native -f test_help` (the reachability test fails if keywords collide) |
| Write new Rizzler lines for a situation | `src/rizzler_logic.cpp` | `pio test -e native -f test_rizzler` |
| Add a colour pattern to the victory light show | `src/lights.cpp` | Settings > Test celebration (needs a board) |
| Test on an original Cardputer and file a hardware report | [template](../.github/ISSUE_TEMPLATE/hardware_report.md) | Your report |
| Take a real photo or short video of the device for the README | [shot list](DEMO.md) | A clear, well lit image |
| Add a level-4 idea as an issue with a spoiler-safe outline | [mission idea template](../.github/ISSUE_TEMPLATE/mission_idea.md) | Discussion |
| Proofread docs for first-time readers | `docs/` | Pull request |

## Known gaps
- The speaker and the RGB LED through the case have not been checked by a human. See [VERIFICATION.md](VERIFICATION.md).
- The factory restore procedure has not been run on hardware.
- microSD notes, battery behaviour and long runs (hours) are untested.
