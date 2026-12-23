# Controls

The Cardputer has no arrow keys, so the four keys next to the right shift double as arrows. Every screen shows its keys in the footer,
in the same order: **move, select, back, home**.

| Action | Key |
|---|---|
| Up / Down | `;` and `.` |
| Left / Right | `,` and `/` |
| Same, as arrows | `Fn` + the arrow keys |
| Select | `Enter` |
| Back | `Esc` (the key printed ESC, which types `` ` ``) |
| **Menu from anywhere** | `Opt` |
| **Welcome screen from anywhere** | the **G0** button on top of the case |
| Erase | `Del` (`Fn` + backspace) |

While you type (notes, terminal), `;` `.` `,` `/` are normal characters. Use `Fn` + them to move the cursor.

## Welcome screen
Boot lands here: Rizzler floats, "Welcome to Rizzler" types itself out, and the RGB LED plays its colour show. Any key goes on to the menu. The **G0** button on top of the case brings you back here from any screen (a note you are typing is saved first). `Opt` goes to the menu instead.

## Home screen
`;` `.` choose Missions / Ask Oyster / Tools / Notes / Focus / Settings, `Enter` opens.
`O` opens Ask Oyster, `R` or `Tab` opens the Rizzler panel, `H` opens the controls guide, `S` opens Settings.

## Missions
- Level list: `;` `.` choose, `Enter` opens. Levels unlock in order (capturing level 1's flag unlocks level 2, and so on). The title shows your points.
- Level card: Start / Continue / Play again / Review result, Briefing, Debrief (bonus, level 3), Restart level (asks first; points and unlocks you earned stay).
- Terminal: type commands and press `Enter`. `Tab` completes names. `Fn+;` `Fn+.` recall earlier commands, `Fn+,` `Fn+/` scroll the output.
  `help` lists what exists: `ls [-a] [-l]  cd  cat  grep  chmod  msgs  msg  goals  hint  flag  clear  pwd  whoami  echo  exit`.
  Objectives found are counted in the header (`3/4`). Dangerous commands (`rm`, `sudo`, `ssh`...) are refused inside the story.
- `flag FLAG{...}` submits a flag (just typing the `FLAG{...}` text also works). Wrong tries cost nothing; the screen tells you.
- `hint` gives the next nudge for the objective you are on (three steps, then the same for the flag). Hints are free.
- `ask` (or `oyster`) opens the offline Ask Oyster helper and brings you straight back to the same spot.
- Victory screen: any key after a moment continues to the results. Level 3 then offers a four-question debrief for bonus points.
- Your progress is saved automatically as you play and survives a power-off.

Scoring per level is out of 100 (flag + objectives + speed, level 3 also the debrief) minus hints. Ranks: S 90+, A 75+, B 55+, otherwise C.
Replaying a level celebrates again but only pays the improvement over your best score.

## Ask Oyster
Type a question, `Enter` sends. `;` `.` (or `Fn` arrows) scroll, `Tab` clears the conversation, `Esc` clears what you typed (then leaves), `Opt` home.
Say "hint" or "I'm stuck" for a game hint from the level you are playing, or "topics" for what it knows.
The header always says OFFLINE; answers are labelled "Oyster (offline, not AI)".

## Tools
Wi-Fi survey: `Enter` details, `R` rescan, `Tab` channel chart. Connectivity check: `R` run again, `W` change Wi-Fi (it reports a wrong password). While typing a password, `Tab` shows or hides it. Device info: `,` `/` pages.
The survey never joins a network. The connectivity check joins only the network you saved in Settings, and asks for one only when you open it.

## Music tracker ("Make a beat")
Tools, Music tracker. It opens on Sound Focus with a House starter beat loaded. `Space` plays and stops, `;` `.` pick the sound, `,` `/` move along the steps, `Enter` turns a step on or off, `-` `=` change the tempo, `9` `0` the volume, `M` mutes, `C` chooses a sound from a list, `Tab` switches to the Step Grid overview, `T` tunes a sound (advanced), `H` the guide, `O` My Beats (find, preview, open, rename, delete), `N` `S` New / Save, `Esc` leaves (asking about unsaved edits), `Opt` or G0 leaves and keeps a draft.
Every key, the screens and how saving works are in [TRACKER.md](TRACKER.md).

## Notes
`New note` opens the editor: type, `Esc` for Save / Discard / Keep editing. `Opt` saves and goes home.
Viewer: `E` edit, `D` delete. Checklists: `Enter` tick, `A` add, `X` remove. Limits: 99 notes, 2000 characters each.
If there is no microSD card the notes go to internal flash and the Notes menu says so. Insert a card and use Settings, Storage, Retry card.

## Focus
Timer: `1` 5 min, `2` 15 min, `3` 25 min, `4` 50 min, or `,` `/` for 1 minute and `;` `.` for 5 minutes. `Enter` start or pause, `R` reset.
It keeps running on every other screen (the header shows the time left) and Rizzler announces the end.
Stopwatch: `Enter` go or stop, `L` lap, `R` reset.

## Rizzler panel
`Enter` makes her say something, `T` cycles how chatty she is (Chatty, Quiet, Silent). Silent still lets her announce a finished focus block.
