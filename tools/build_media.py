#!/usr/bin/env python3
"""Build docs/media/hero.png and docs/media/demo.gif from the raw framebuffer captures made by tools/capture_demo.py.

Everything here is a real capture from the device's screen canvas, scaled up with nearest-neighbour (no smoothing, no retouching).
They are NOT photos of the LCD and NOT real-time video (each capture takes a few seconds to transfer), so every output carries a caption saying so.
Usage: .venv/bin/python -I tools/build_media.py [framesdir] [outdir]
"""
import os
import sys

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
FRAMES = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "..", "docs", "media", "frames")
OUT = sys.argv[2] if len(sys.argv) > 2 else os.path.join(HERE, "..", "docs", "media")
BG = (8, 8, 28)
FG = (190, 190, 230)
ACC = (120, 255, 200)
NOTE = "Framebuffer captures from a real Cardputer-ADV, stitched. Not photos of the LCD, not real time."


def font(size):
    try:
        return ImageFont.load_default(size=size)
    except TypeError:  # very old Pillow
        return ImageFont.load_default()


def load(name, scale):
    im = Image.open(os.path.join(FRAMES, name + ".png")).convert("RGB")
    return im.resize((im.width * scale, im.height * scale), Image.NEAREST)


def with_caption(im, text, small=False):
    strip = 26 if not small else 22
    out = Image.new("RGB", (im.width, im.height + strip), BG)
    out.paste(im, (0, 0))
    d = ImageDraw.Draw(out)
    d.text((8, im.height + 4), text, fill=ACC if not small else FG, font=font(14 if not small else 12))
    return out


def hero():
    names = [("01_home", "Meet Rizzler"), ("05_clue", "Investigate in a pocket terminal"), ("07_victory_a", "Capture the flag"), ("09_ask_oyster", "Ask the offline helper")]
    s = 2
    tiles = [load(n, s) for n, _ in names]
    pad = 10
    w, h = tiles[0].size
    top = 38
    cap = 28
    sheet = Image.new("RGB", (2 * w + 3 * pad, top + 2 * (h + 24) + (pad) + cap), BG)
    d = ImageDraw.Draw(sheet)
    d.text((pad, 8), "RIZZLER CYBERDECK  -  a pocket CTF for the M5Stack Cardputer-ADV", fill=ACC, font=font(18))
    for i, (tile, (_, label)) in enumerate(zip(tiles, names)):
        x = pad + (i % 2) * (w + pad)
        y = top + (i // 2) * (h + 24 + pad // 2)
        sheet.paste(tile, (x, y))
        d.rectangle([x - 1, y - 1, x + w, y + h], outline=(70, 70, 130))
        d.text((x, y + h + 3), label, fill=FG, font=font(13))
    d.text((pad, sheet.height - cap + 6), NOTE, fill=(130, 130, 180), font=font(12))
    path = os.path.join(OUT, "hero.png")
    sheet.save(path, optimize=True)
    return path


def gif():
    seq = [
        ("01_home", "1. Power on: Rizzler says hi", 2200),
        ("02_missions", "2. Pick a mission", 1200),
        ("03_level", "3. Level 1: Lost Password", 1000),
        ("04_briefing", "4. Read the briefing", 1800),
        ("05_clue", "5. Investigate: ls -a reveals a clue", 2400),
        ("06_hint", "6. Stuck? A hint costs 5 points", 2200),
        ("07_victory_a", "7. Flag captured: YAYYY!", 700),
        ("07_victory_b", "7. Flag captured: YAYYY!", 700),
        ("07_victory_c", "7. Flag captured: YAYYY!", 700),
        ("08_result", "8. Score and rank", 2200),
        ("09_ask_oyster", "9. Ask Oyster: offline helper, not AI", 2600),
        ("10_rizzler", "10. Rizzler keeps your stats", 1800),
    ]
    frames, durs = [], []
    for name, caption, ms in seq:
        f = with_caption(load(name, 2), caption)
        # a second line with the honesty note, small, on every frame
        out = Image.new("RGB", (f.width, f.height + 20), BG)
        out.paste(f, (0, 0))
        ImageDraw.Draw(out).text((8, f.height + 3), NOTE, fill=(130, 130, 180), font=font(11))
        frames.append(out.quantize(colors=64, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE))
        durs.append(ms)
    path = os.path.join(OUT, "demo.gif")
    frames[0].save(path, save_all=True, append_images=frames[1:], duration=durs, loop=0, optimize=True, disposal=1)
    return path


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    for p in (hero(), gif()):
        print(p, os.path.getsize(p) // 1024, "KB")
