# Rizzler

Rizzler is the purple ghost-cat who lives on the home screen. Fully offline, no GIF decoder, no network.

## Asset decisions
- **Size: 64x64.** On the 240x135 panel it is large enough to keep the mint eyes, cream ears and pink mouth readable. 32x32 frames are also generated and used
  where space is tight (the help screen and toast corners). Both come from the same 16 source frames and the same 16-colour palette.
- **Source:** `assets/rizzler/Rizzler_Sprite_Sheet.png` (4x4 cells) and `animation.json`. `tools/make_rizzler_assets.py` converts them to `src/rizzler_frames.h`.
- **No transparency is assumed.** The sheet has a flat navy background with slight noise. The pipeline flood-fills the background *from the cell border inward*, so dark
  details that are enclosed by the character (eye outlines, mouth) stay intact. Background pixels become palette index 0, which equals the UI background colour
  (`ui::BG`, compile-time checked), so no mask is needed and frames blit cleanly onto the dark theme.
- **Alignment:** frames are aligned by head position (median over the cell) and cropped with one shared window, so the cat does not jitter between frames.
- **Storage:** 4 bits per pixel, 2 KB per 64x64 frame, in flash. The palette is byte-swapped once at start-up for the display.
- No GIFs are decoded. `animation.json` supplies the clip order and per-frame timing, compiled into the table.

## Behaviour
| Moment | Mood |
|---|---|
| Home screen, nothing happening | **Idle**: a 1-2 px bob and an occasional, randomly spaced blink |
| Controls guide opened (also a failed case attempt) | **Curious** |
| Objective found (briefly), flag captured (15 s), focus block finished, note saved, milestone | **Happy** |
| 60 seconds without a key press | **Sleepy**. Any key wakes her. |

- Animation is driven by elapsed time (`millis`), never by delays, and redraws only the pet's own rectangle, so input and tools are never blocked by it.
- Dialogue is short and local. Lines are picked from per-situation banks and never repeat twice in a row. She does not pop up on a timer while you are working;
  idle chatter is limited to the home screen. `T` in the panel (or Settings) selects Chatty, Quiet or Silent. Silent keeps only the focus-complete alert.
- Mission hints appear **only when you ask** (`hint` in the terminal, or "hint" in Ask Oyster). She comments briefly on discoveries and wrong flags, and celebrates every captured flag.
- She remembers preferences (chatter level) and milestones: first flag, S rank, a level without hints, all three levels, first question to the offline helper, first focus block, five focus blocks, five notes saved.
  There are no feeding chores and nothing happens to her while you are away.
- Settings, Reset progress clears the counters and milestones.

## Artwork
The firmware uses the original 16-frame sprite sheet (`assets/rizzler/`). The newer moods (discovery, win) reuse the existing happy frames. A smoother animation set would be a welcome contribution:
drop the new sheet in, adjust `animation.json`, and run `tools/make_rizzler_assets.py`. The artwork was generated with ChatGPT and is licensed CC BY 4.0 (to the extent the owner holds rights), not MIT; see [CREDITS.md](../CREDITS.md) and [assets/rizzler/NOTICE.md](../assets/rizzler/NOTICE.md).
