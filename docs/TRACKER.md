# Make a beat (the music tracker)

Tools → Music tracker. It opens with a ready-made beat, so you can hear something before you touch anything.

![The tracker's states, captured from the firmware's screen buffer on a real board: stopped, playing, editing a step, choosing a sound, changing tempo, saving, the Step Grid view, and the first-use offer](assets/tracker-states.png)

*Framebuffer captures at 240 × 135 (enlarged here), not photos of the real LCD.*

## The first minute
1. Open **Tools → Music tracker**. The first time, it offers a 30-second walkthrough (`Enter` = show me, `Esc` = skip). It is offered once; **H**, then `Enter` replays it.
2. Press **Space**. The beat plays: the pill at the top changes from outlined `■ STOPPED` to solid mint `▶ PLAYING`, and an amber marker runs along the steps.
3. `;` `.` pick another sound (you hear it, and its name and a line about it show on the big card). `,` `/` move along the 16 steps. The white double frame is the step you are on.
4. Press **Enter** to add or remove that sound on that step. A filled block means it will play; the frame flashes mint for "added" and amber for "removed", and the line under the buttons says what happened.
5. Press **=** for a faster tempo, **-** for slower. The big number at the top-right flashes.
6. Press **S**: type a name, pick a slot with `Tab`, `Enter`. You see "Saved … in My Beats #N".
7. Press **O** (the **MY BEATS** button) any time to find it again.

## The two views
- **Sound Focus (default).** One sound at a time on a big card, with its 16 steps underneath. Best for building a beat sound by sound.
- **Step Grid (`Tab`).** All seven sounds and 16 steps at once, to see the whole beat. The sound you are editing is lavender, the others mint. `Tab` again goes back.

## Reading the screen
- **Colours:** lavender = the sound you are editing, mint = the other sounds, amber = the play head (the music itself). Colour is never the only cue: a filled block is a step that plays, a hollow block is silence, a white double frame is the cursor, an amber triangle above a step is where the music is, and `▶ PLAYING` / `■ STOPPED` has a symbol and a word.
- **Header:** the beat's name (with an amber dot when it has unsaved changes), play state, and the tempo in large type.
- **Buttons:** `C SOUND` (choose from a list), `-/= TEMPO`, `S SAVE`, `O MY BEATS`. A button lights up when you use its key. Volume is on `9` `0` and `M` (a `MUTED` note appears next to the sound's name when muted).
- The Sounds are Kick, Snare, Hi-hat, Clap, Bass, Lead and Bell. The wave picture on the card is only an illustration of how each sound behaves; it is not a live measurement.

## Keys
| Key | What it does |
|---|---|
| `Space` | Play / stop |
| `;` `.` (or `Fn` + up / down) | Pick the sound (it plays so you can hear it) |
| `,` `/` (or `Fn` + left / right) | Move along the steps |
| `Enter` | Turn the selected step on or off |
| `-` `=` | Tempo (BPM) slower / faster, steps of 5 |
| `9` `0` | Volume down / up (0 to 10) |
| `M` | Mute everything (and back) |
| `C` | Choose a sound from a list (moving the highlight plays it; `Enter` uses it) |
| `Tab` | Sound Focus ⇄ Step Grid |
| `T` | Tune: shape, brightness, bite, sweep, ring time, level, mute for Bass / Lead / Bell (advanced; `Enter` previews) |
| `[` `]` | Change the note on a Bass, Lead or Bell step (semitone down / up) |
| `A` `G` `P` | Accent (louder) / glide (slides to the next note) on a melody step / switch Part A to D (four loops) |
| `Backspace` | Clear the selected sound's whole row (asks first) |
| `H` | Controls guide (`, /` flips the two pages) |
| `O` | **My Beats**: find, preview, open, rename and delete saved beats |
| `N` `S` | New (pick a starter beat) / Save |
| `Esc` | Back; on Sound Focus it leaves, and asks first if there are unsaved changes |
| `Opt` or **G0** | Leave straight away; unsaved work is kept as a draft |

Keys were chosen for the Cardputer-ADV keyboard layout; the physical keyboard has not been tested by the project author. Keys only fire when pressed: holding a key does not repeat.

## Starter beats (New)
Empty, **House** (124 BPM, the default), **Hip-hop** (90), **Funk** (108), **Acid** (128). Each one loads into Part A and you can change every step afterwards.

## Saving
- 8 slots on the deck's own internal storage (not the microSD card; no SD card is needed or used), `/trk/slot1.otk` … `slot8.otk` on its LittleFS volume.
- **Save** is one screen: the name, and eight numbered slots (filled = a beat is in it). It starts on the slot the beat came from, or the first empty one. Saving into a filled slot asks first. After saving, the line under the buttons says "Saved … in My Beats #N".
- Saving writes a temporary file, reads it back, and only then replaces the slot, so a power loss part-way leaves the old beat intact.
- If storage is unavailable the beat still plays and edits, and Save and My Beats say why in plain words. Settings → Storage can reset it.
- **Nothing is silently lost.** `New`, My Beats and `Esc` ask before replacing unsaved work ("Save it first / Discard changes / Cancel"). `Opt` or **G0** keeps your unsaved beat as a draft that is restored the next time you open the tracker.

## My Beats
Press **O** or the **MY BEATS** button on the main screen.
- A list of your saved beats: slot number, name and tempo. The selected beat has a lavender frame and is always on screen as the list scrolls; the top-right says where you are ("3 of 8"). It opens on the beat you last saved or opened.
- `;` `.` move, **Space** previews the selected beat (and stops it), **Enter** opens it and returns straight to the editor, `Esc` goes back.
- **Preview never touches your work.** While a beat plays from the list, your own beat in the editor is set aside and put back exactly as it was when you leave the list, even if it has unsaved changes. Moving the selection while previewing plays the next beat.
- **Opening protects your work:** if the beat in the editor has unsaved changes you get Save it first / Discard changes / Cancel (Cancel stays in the list).
- **A** opens a separate actions menu: **Rename** (changes the saved beat's name) and **Delete** (asks first; cannot be undone). Deleting the beat that is open in the editor leaves your copy in the editor, marked unsaved.
- **Nothing saved yet:** the list says so and explains that beats live inside the deck, so no SD card is needed.
- **A file that cannot be read** (damaged) is still listed, marked "Unreadable" in amber. Your other beats open normally. You cannot open or rename it, but you can delete it from the actions menu.

## Sound and timing
The sound is generated on the deck (3 melody voices and 4 drum sounds) in its own task, separate from the screen and keys, so moving around, editing and opening dialogs do not interrupt the beat. The tracker has its own volume (0 to 10, starts at 8) and mute; they apply to the speaker while the tracker is open and are not saved.

## Credits
The sound engine, drum sounds, note table, voices and the Acid starter pattern come from [Cardputer-Adv-Tracker](https://github.com/qwertyuu/Cardputer-Adv-Tracker) (MIT), see [CREDITS.md](../CREDITS.md). The screens, controls, walkthrough, starter beats, saving and drafts are new in this project.

## What has and has not been checked
See [VERIFICATION.md](VERIFICATION.md). My Beats (list, preview, open, rename, delete, save and reopen across a reboot) was driven end to end on a real board: 90 of 90 checks in a focused run. The empty My Beats screen and the first-use walkthrough were not covered in that run. The flow and every screen were driven on a real board through the USB developer console and read from framebuffer captures. **How the beats sound, how the keys feel and how the screen looks on the real LCD have not been checked by a person.**
