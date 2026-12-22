# Credits, licences and provenance

This file is the single place for attributions and for what is and is not covered by the project licence.

## Licences at a glance
| What | Licence |
|---|---|
| Original code, tests, tools, CI, documentation text, badges, cards and divider | **MIT** ([LICENSE](LICENSE), copyright 2026 Pritika (Prits3)) |
| **Rizzler artwork and animation** (`assets/rizzler/`, the sprite data in `firmware/oyster-os/src/rizzler_frames.h`) and the screen captures in `docs/media/` | **CC BY 4.0** ([text](assets/rizzler/CC-BY-4.0.txt), [credit wording](assets/rizzler/NOTICE.md)), to the extent the owner holds rights in them |
| The animated product mockup: `docs/assets/rizzler-cardputer.svg`, `.gif`, and `docs/assets/social-preview.png` | **Not covered by the MIT or CC BY grants** (see "Exclusions" below) |
| `docs/assets/rizzler-cardputer-stylised.svg` (the same animation with an original vector device drawing) and `tools/build_mockup_svg.py` | Image: CC BY 4.0. Script: MIT |
| Third-party code and libraries (below) | Their own licences and notices |

## Provenance
**Rizzler** was generated with ChatGPT image generation, supplied by the project owner.

**The animated mockup:** AI-generated device illustration using a supplied Cardputer product image as reference; animated product mockup, not device footage. Not affiliated with or endorsed by M5Stack. Third-party rights are not granted by this project.

The GIF and the social preview are rendered from the mockup by `tools/render_svg_frames.py` and `tools/build_brand_assets.py`. `docs/media/frames/` are framebuffer captures from a real board running this firmware.

## Exclusions, and what is and is not established
**Exclusions this project chose.** The mockup files above are left out of the MIT and CC BY grants, and the project does not grant any third-party rights in them. This is a choice about what the project offers, not a finding about the law. Trademarks (M5Stack, Cardputer) belong to their owners.

**What is established.** The owner supplied these files and describes their origin as above. OpenAI's [Terms of Use](https://openai.com/policies/terms-of-use/) (dated 16 January 2026, read on 21 December 2026) say that, as between the user and OpenAI and to the extent permitted by law, the user owns the Output and OpenAI assigns "all our right, title, and interest, if any" in it. They also say output may not be unique and that the assignment does not cover third-party output. M5Stack's website carries a general "All rights reserved" notice.

**What is not established.** Whether the mockup is legally cleared, whether any restriction applies to it, and whether copyright subsists in AI-generated images (it varies by country). No claim is made either way; no restriction on the mockup is asserted here beyond the exclusion above. This is not legal advice.

To the author's knowledge nothing here is derived from GPL code (a GPL project was only read as a UX reference in an earlier phase of the work), but that has not been audited.

## Code adapted into this project

### Cardputer-Adv-Tracker (MIT)
Used in `src/tracker_logic.*` and `src/app_tracker.cpp`: voice DSP, drum sounds, note table, demo pattern, default patches, screen layouts and key mapping are ported from `CardputerTracker/CardputerTracker.ino`.
The rest (song model, save format, tests) is new. The tracker's screens, controls, first-use walkthrough, starter beats, save slots and draft handling were redesigned for this project (the upstream key mapping and layouts are no longer used as they were).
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
