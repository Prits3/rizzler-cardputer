# Credits, licences and provenance

This file is the single place for attributions and for what is and is not covered by the project licence.

## Licences at a glance
| What | Licence |
|---|---|
| Original code, tests, tools, CI, documentation text, badges, cards and divider | **MIT** ([LICENSE](LICENSE), copyright 2026 Pritika (Prits3)) |
| **Rizzler artwork and animation**: `assets/rizzler/`, the sprite data in `firmware/oyster-os/src/rizzler_frames.h`, and the framebuffer screen captures in `docs/media/` | **CC BY 4.0** ([text](assets/rizzler/CC-BY-4.0.txt), [attribution wording](assets/rizzler/NOTICE.md)), **to the extent the owner holds rights in them** |
| **The animated mockup and its derivatives**: `docs/assets/rizzler-cardputer.svg`, `docs/assets/rizzler-cardputer.gif`, `docs/assets/social-preview.png` | **No licence granted.** They contain a device picture that is not cleared for redistribution (see below). The Rizzler sprites inside them are CC BY 4.0 through `assets/rizzler/`, but the files as a whole are not offered for reuse |
| The stylised alternative: `docs/assets/rizzler-cardputer-stylised.svg` (an original vector device drawing plus the same Rizzler sprites and animation) and the script that builds it | **CC BY 4.0** for the image; **MIT** for `tools/build_mockup_svg.py` |
| Third-party code and libraries (below) | Their own licences and notices, unchanged by this project's licences |
| Trademarks (M5Stack, Cardputer) | Belong to their owners. Not affiliated with or endorsed by M5Stack |

Why the split: code and art have different needs, and the art's provenance is unusual (below). CC BY 4.0 lets anyone reuse the Rizzler art, including commercially, as long as they credit the owner, link the licence and say what they changed. The owner grants it only to the extent they hold rights: they make no claim that copyright subsists in AI-generated material or that no third party has rights in it.

To the author's knowledge nothing here is derived from GPL code (a GPL project was only read as a UX reference in an earlier phase of the work), but that has not been audited.

## Rizzler artwork and the animated mockup: provenance
**Device artwork and Rizzler assets generated with ChatGPT image generation. Device artwork used a user-supplied M5Stack Cardputer product image as a visual reference. Animation and composition assembled programmatically. Not affiliated with or endorsed by M5Stack.** (Provenance as stated by the project owner.)

What that means for the files:
- **Rizzler** (`assets/rizzler/Rizzler_Sprite_Sheet.png`, `animation.json`, and the frames derived from them by `tools/make_rizzler_assets.py`): generated in ChatGPT (OpenAI). The animation in the README mockup reuses these sprites.
- **The device picture in the README mockup** was generated using a manufacturer product image as a reference. M5Stack's site carries "All rights reserved" and no licence for reusing its product imagery was found, so this picture is **not treated as cleared for redistribution**, and this project does not claim that its rights are cleared. It is shown in the README at the owner's decision, and it is why the mockup files are excluded from the licences above. It appears as a photographic-looking Cardputer-ADV; it is not a photograph taken for this project. Its screen text ("YOUR POCKET COMPANION") is not the firmware's.
- **A safe alternative:** `docs/assets/rizzler-cardputer-stylised.svg` swaps that picture for an original stylised vector drawing made for this project from plain SVG shapes (`tools/build_mockup_svg.py`). Rizzler and the welcome animation are identical. Using it is a one-line change in the README. For a realistic hero with clear rights, a photograph of the owner's own device would work.
- `docs/assets/rizzler-cardputer.gif` and `social-preview.png` are rendered from the mockup SVG by `tools/render_svg_frames.py` and `tools/build_brand_assets.py`.
- `docs/media/frames/` are framebuffer captures from a real board running this firmware.
- Before this version, the README briefly showed the stylised drawing (commits `cd7df2b` to `28ffe37`, and release v0.1.1's snapshot).

### What OpenAI's terms say about the Rizzler art
OpenAI's [Terms of Use](https://openai.com/policies/terms-of-use/) (page dated 16 January 2026, read on 21 December 2026): "As between you and OpenAI, and to the extent permitted by applicable law, you ... own the Output", and OpenAI assigns "all our right, title, and interest, if any, in and to Output". They also say output "may not be unique and other users may receive similar output", that the user is "responsible for Content", and that the assignment does not cover third-party output.
What that does **not** settle: whether any copyright exists in a purely AI-generated image at all (in the US, copyright needs human authorship, and other countries differ), or whether prompts or reference images brought in someone else's rights. This is not legal advice, and the terms can change; re-read them before relying on this.

This does not change the CC BY 4.0 grant above: it applies only to the extent the owner holds rights.

If the character has to be removed, the firmware still builds once `rizzler_frames.h` is replaced with other 16-frame art.

## Code adapted into this project

### Cardputer-Adv-Tracker (MIT)
Used in `src/tracker_logic.*` and `src/app_tracker.cpp`: voice DSP, drum sounds, note table, demo pattern, default patches, screen layouts and key mapping are ported from `CardputerTracker/CardputerTracker.ino`.
The rest (song model, save format, tests) is new.
- Upstream: <https://github.com/qwertyuu/Cardputer-Adv-Tracker>, commit `5c7e4f7afb910c714b0dc0e0dd0186603d127bc7`

```
MIT License

Copyright (c) 2026 Cardputer-Adv-Tracker Contributors

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## Libraries linked into the firmware (fetched by PlatformIO at build time, not copied into this repository)
| Component | Licence | Notes |
|---|---|---|
| [M5Cardputer](https://github.com/m5stack/M5Cardputer) (commit `3723771`) | MIT | keyboard and device support |
| [M5Unified](https://github.com/m5stack/M5Unified) 0.2.29 | MIT | hardware abstraction |
| [M5GFX](https://github.com/m5stack/M5GFX) 0.2.36 | MIT | display and fonts |
| [Arduino-ESP32](https://github.com/espressif/arduino-esp32) 2.0.17 | LGPL-2.1 | the Arduino core. **If you redistribute firmware binaries, check the LGPL obligations for your case** (offering the means to relink, notices). |
| [ESP-IDF](https://github.com/espressif/esp-idf) (via the core) | Apache-2.0 | |
| [PlatformIO](https://platformio.org) and the espressif32 platform | Apache-2.0 | build tooling, not shipped |

Check the licence field of each upstream repository before relying on this table; it was compiled from upstream project information and has not been reviewed by a lawyer.

## Other
- Hardware: M5Stack Cardputer-ADV. M5Stack is a trademark of its owner; this project is unaffiliated.
- Tools for development only (not in the firmware): Python, Pillow, pyserial, NumPy.
