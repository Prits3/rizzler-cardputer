# Spoiler policy

The levels are puzzles. This project wants people to be able to talk about them without ruining them for the next person.

## Where the answers live
Flags have to exist somewhere for the firmware to check them, so they are in the source. If you want to play first, **do not open these**:

- `firmware/oyster-os/src/mission_case.cpp` (all level data and the flags)
- `firmware/oyster-os/test/test_mission/` (the tests play every level)
- `tools/deck_smoke.py` and `tools/capture_demo.py` (they submit the real flags)

Nothing else in the repository (README, docs, issue templates) contains a flag, and the unit tests check that hints and briefings never do either.
Level 1, the tutorial, appears in the demo GIF and screenshots, up to the moment before the flag is typed.

## Rules for issues, pull requests and discussions
1. **Never put a flag, or the exact steps that reveal one, in a title or in plain text.** That includes screenshots of captured flags.
2. Hide anything spoilery behind a collapsed section and label the title `[spoiler]`:
   ```
   <details><summary>Spoiler: level 2</summary>

   your text here

   </details>
   ```
3. Bugs in a level ("objective 2 never completes", "this hint is wrong") are welcome. Describe the symptom first, put the specifics inside a spoiler block.
4. Ask for hints by level name ("level 2 hint please"), not by pasting your progress. Answers should point rather than solve.
5. If you find a way to skip a level or read a flag early, that is a bug. Report it with a spoiler block.

## Writing new levels
Keep the answer out of hints, briefings and the objective texts. The test suite enforces it; see [CREATING_MISSIONS.md](CREATING_MISSIONS.md).
