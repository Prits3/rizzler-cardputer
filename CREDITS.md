# Credits, licences and provenance

This file is the single place for attributions and for what is and is not covered by the project licence.

## Licences at a glance
| What | Licence |
|---|---|
| Original code, tests, tools, CI, documentation text, badges, cards and divider | **MIT** ([LICENSE](LICENSE), copyright 2026 Pritika (Prits3)) |
| **Rizzler artwork and animation**: `assets/rizzler/`, the sprite data in `firmware/oyster-os/src/rizzler_frames.h`, and the image files that show Rizzler (`docs/assets/rizzler-cardputer.svg` and `.gif`, `docs/assets/social-preview.png`, `docs/media/`) | **CC BY 4.0** ([text](assets/rizzler/CC-BY-4.0.txt), [attribution wording](assets/rizzler/NOTICE.md)), **to the extent the owner holds rights in them** |
| Third-party code and libraries (below) | Their own licences and notices, unchanged by this project's licences |
| The earlier reference-based device picture (the first version of `rizzler-cardputer.svg`, commit `7787d40`, still in git history) | **No licence granted.** Not cleared for redistribution; do not reuse it |
| Trademarks (M5Stack, Cardputer) | Belong to their owners. Not affiliated with or endorsed by M5Stack |

Why the split: code and art have different needs, and the art's provenance is unusual (below). CC BY 4.0 lets anyone reuse the Rizzler art, including commercially, as long as they credit the owner, link the licence and say what they changed. The owner grants it only to the extent they hold rights: they make no claim that copyright subsists in AI-generated material or that no third party has rights in it. The device drawing in the README mockup and the scripts that build the images are original to this project.

To the author's knowledge nothing here is derived from GPL code (a GPL project was only read as a UX reference in an earlier phase of the work), but that has not been audited.

## Rizzler artwork and the animated mockup: provenance
**Device artwork and Rizzler assets generated with ChatGPT image generation. Device artwork used a user-supplied M5Stack Cardputer product image as a visual reference. Animation and composition assembled programmatically. Not affiliated with or endorsed by M5Stack.** (Provenance as stated by the project owner.)

What that means for the files:
- **Rizzler** (`assets/rizzler/Rizzler_Sprite_Sheet.png`, `animation.json`, and the frames derived from them by `tools/make_rizzler_assets.py`): generated in ChatGPT (OpenAI). The animation in the README mockup reuses these sprites.
- **The earlier device picture** (a photographic-looking Cardputer-ADV used in the first version of the README mockup, commit `7787d40`) was generated using a manufacturer product image as a reference. M5Stack's site carries "All rights reserved" and I found no licence for reusing its product imagery, so that artwork is **not treated as cleared for redistribution**. It has been **replaced** (below). Copies remain in git history and in anything downloaded before the change; this project does not claim the rights to that picture are cleared.
- **The current device** in `docs/assets/rizzler-cardputer.svg` is an original stylised vector drawing made for this project from plain SVG shapes (`tools/build_mockup_svg.py`). It is an illustration of a generic pocket keyboard deck, not a photograph and not a manufacturer image. Its screen text ("YOUR POCKET COMPANION") is not the firmware's.
- `docs/assets/rizzler-cardputer.gif` and `social-preview.png` are rendered from that SVG by `tools/render_svg_frames.py` and `tools/build_brand_assets.py`.
- `docs/media/frames/` are framebuffer captures from a real board running this firmware.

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
