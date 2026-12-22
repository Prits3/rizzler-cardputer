# Make a beat (the music tracker)

Tools → Music tracker. It opens with a ready-made beat, so you can hear something before you touch anything.

## The first minute
1. Open **Tools → Music tracker**. The first time, it offers a 30-second walkthrough (`Enter` = show me, `Esc` = skip). It is offered once; **H**, then `Enter` replays it.
2. Press **Space**. The beat plays and the badge at the top-left changes from `■ STOPPED` (red) to `▶ PLAYING` (green). Space again stops it.
3. Move with the four keys printed with arrows (`;` up, `.` down, `,` left, `/` right). The white frame is the step you are on.
4. Press **Enter** to add or remove a sound on that step. The line under the grid says what you did ("Hi-hat added to step 4").
5. Press **=** to make it faster, **-** to make it slower (Speed, in BPM).
6. Press **S**, pick a slot, type a name, `Enter`. You see "Saved … to slot N".

## Reading the screen
- **Rows** are sounds: Kick, Snare, Hi-hat, Clap, Bass, Lead, Bell. **Columns** are 16 steps, counted from 1; the beat loops.
- A **filled square with a dot** is a sound that will play on that step. An **empty square** is silence. (The dot and fill mean "on" even without colour.)
- The **white double frame** and the highlighted row name and step number show your cursor. The **green triangle and green column** show where the music is while it plays.
- Header: play state, `Speed N BPM`, `Vol N` (a red `MUTED` box when muted), the beat's name, and `*` if it has unsaved changes.
- The two small lines of keys under the grid are always the keys that work right now.

## Keys
| Key | What it does |
|---|---|
| `Space` | Play / stop |
| `;` `.` `,` `/` (or `Fn` + arrows) | Move: up / down = sound, left / right = step |
| `Enter` | Turn the selected step on or off |
| `-` `=` | Speed (BPM) slower / faster, steps of 5 |
| `9` `0` | Volume down / up (0 to 10) |
| `M` | Mute everything (and back) |
| `[` `]` | Change the note on a Bass, Lead or Bell step (semitone down / up) |
| `A` `G` | Accent (louder) / glide (slides to the next note) on a melody step |
| `P` | Switch Part A / B / C / D (four loops) |
| `Backspace` | Clear the selected sound's whole row (asks first) |
| `Tab` | Sound screen: shape, brightness, bite, sweep, ring time, level, mute for Bass / Lead / Bell (advanced; `Enter` previews) |
| `H` | Controls guide (`, /` flips the two pages) |
| `N` `O` `S` | New (pick a starter beat) / Open / Save |
| `Esc` | Back; on the beat screen it leaves, and asks first if there are unsaved changes |
| `Opt` or **G0** | Leave straight away; unsaved work is kept as a draft |

Keys were chosen for the Cardputer-ADV keyboard layout (upstream key mapping adapted); the physical keyboard has not been tested by the project author. Keys only fire when pressed: holding a key does not repeat.

## Starter beats (New)
Empty, **House** (124 BPM, the default), **Hip-hop** (90), **Funk** (108), **Acid** (128). Each one loads into Part A and you can change every step afterwards.

## Saving
- 8 slots on the deck's internal storage (not the microSD card), `/trk/slot1.otk` … `slot8.otk` on its LittleFS volume. The Save and Open screens say so.
- Saving writes a temporary file, reads it back, and only then replaces the slot, so a power loss part-way leaves the old beat intact.
- **Open** lists the names; `Backspace` on a slot deletes it (after a confirmation).
- If storage is unavailable the beat still plays and edits, and Save says why it cannot save in plain words. Settings → Storage can reset it.
- **Nothing is silently lost.** `New`, `Open` and `Esc` ask before replacing unsaved work ("Save it first / Do not save / Cancel"). `Opt` or **G0** keeps your unsaved beat as a draft that is restored the next time you open the tracker ("Welcome back: unsaved beat restored").

## Sound and timing
The sound is generated on the deck (3 melody voices and 4 drum sounds) in its own task, separate from the screen and keys, so moving around, editing and opening dialogs do not interrupt the beat. The tracker has its own volume (0 to 10, starts at 8) and mute; they apply to the speaker while the tracker is open and are not saved.

## Credits
The sound engine, drum sounds, note table, voices and the Acid starter pattern come from [Cardputer-Adv-Tracker](https://github.com/qwertyuu/Cardputer-Adv-Tracker) (MIT), see [CREDITS.md](../CREDITS.md). The screens, controls, walkthrough, starter beats, saving and drafts are new in this project.

## What has and has not been checked
See [VERIFICATION.md](VERIFICATION.md). The flow and every screen were driven on a real board through the USB developer console and read from framebuffer captures. **How the beats sound, how the keys feel and how the screen looks on the real LCD have not been checked by a person.**
