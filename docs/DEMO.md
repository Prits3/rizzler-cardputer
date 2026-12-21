# Demo

![Slideshow of a real play session: boot, mission list, terminal clue, hint, victory, score, offline helper, Rizzler's stats](media/demo.gif)

**What this is:** twelve **framebuffer captures** from a real Cardputer-ADV, taken over the USB developer console and stitched into a slideshow with captions. Each capture takes a few seconds to transfer, so this is **not real-time video**,
and a framebuffer capture is what the firmware draws, **not a photo of the LCD**. Nothing is retouched; the images are only enlarged with nearest-neighbour scaling.
The full-size frames are in [`media/frames/`](media/frames/). The still above the README is [`media/hero.png`](media/hero.png).

It plays level 1, the tutorial, up to the moment the flag is submitted; the flag text is never on screen.

Regenerate with a board plugged in (this resets the board's progress at the end):
```bash
.venv/bin/python -I tools/capture_demo.py        # frames
.venv/bin/python -I tools/build_media.py         # hero.png and demo.gif
```

## Still needed: real footage (marked as missing)
A phone video of the actual device is the best possible demo and **has not been made yet**. A 25-second shot list, in the order the README promises:

| # | Seconds | Shot | Notes |
|---|---|---|---|
| 1 | 0-3 | Close-up, hand presses the power switch; splash then home screen; Rizzler's welcome bubble | Screen at normal brightness, room lights on, no glare |
| 2 | 3-6 | `Enter` on Missions, then Lost Password; briefing | Keep the keyboard in frame |
| 3 | 6-12 | Typing `ls`, `cd home`, `ls -a`; the clue toast and Rizzler's line | Do not show the flag text |
| 4 | 12-15 | `hint`: the hint toast | |
| 5 | 15-22 | Submitting the flag **off camera or with the screen angled** so the text is not readable; then the YAYYY! screen | Film the case from the right side at the same time if possible, to see whether the LED shows |
| 6 | 22-25 | Back to the level list showing score and rank | |

Record sound on: the jingle is part of the demo, and it is not physically verified. If the LED does not show through the case, say so in the caption rather than editing it in.
Put the finished clip at `docs/media/demo.mp4` (keep it under 10 MB) and link it from the README. Until then, this slideshow is the honest placeholder.
