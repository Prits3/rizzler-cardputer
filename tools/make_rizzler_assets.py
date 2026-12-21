#!/usr/bin/env python3
"""Convert the Rizzler sprite sheet into firmware-ready frames.

Input : assets/rizzler/Rizzler_Sprite_Sheet.png (4x4 cells of 314 px) + animation.json
Output: firmware/oyster-os/src/rizzler_frames.h  (palette-indexed, 4 bits per pixel, in flash)
        optional preview PNGs (--preview DIR) for eyeballing the result

What it does, and why:
  * The sheet has an opaque, flat navy background with +-0.5 level noise. It is flood-filled from the cell border
    (so dark details INSIDE the character, like outlines and pupils, can never be removed) and replaced by the exact
    UI background colour. The UI uses that same navy, so no transparency mask is needed on home/panel screens.
  * Frames drift against each other (the generator re-drew the cat each time). Each frame is shifted so the head
    (ears and face) sits in the same place; body hop / tilt that is part of a pose is kept.
  * One shared crop and a high quality area downscale to 64x64 (and 32x32 for toasts).
  * A single 16-colour palette (index 0 == background) is shared by all frames: 4 bpp, 2 KB per 64x64 frame.

Run: python3 tools/make_rizzler_assets.py [--preview /tmp/rz-preview]
Needs Pillow and numpy (development machine only; nothing here runs on the device).
"""
import argparse
import collections
import json
import pathlib
import sys

import numpy as np
from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parent.parent
SRC = ROOT / "assets" / "rizzler"
OUT = ROOT / "firmware" / "oyster-os" / "src" / "rizzler_frames.h"

CELL = 314
BG_SRC = None  # measured from the sheet
BG_TOL = 40  # L1 distance still counted as background by the flood fill
CROP = 250  # square crop of the (head-aligned) cell, covers the whole character with margin
PALETTE_COLORS = 16


def measure_bg(sheet):
    corner = np.concatenate([sheet[r * CELL:r * CELL + 8, c * CELL:c * CELL + 8].reshape(-1, 3)
                             for r in range(4) for c in range(4)])
    return tuple(int(v) for v in np.median(corner, axis=0))


def background_region(cell, bg):
    """True where the pixel is background-coloured AND connected to the cell border."""
    h, w, _ = cell.shape
    cand = np.abs(cell.astype(int) - np.array(bg)).sum(2) <= BG_TOL
    seen = np.zeros((h, w), bool)
    dq = collections.deque()
    for x in range(w):
        for y in (0, h - 1):
            if cand[y, x] and not seen[y, x]:
                seen[y, x] = True
                dq.append((y, x))
    for y in range(h):
        for x in (0, w - 1):
            if cand[y, x] and not seen[y, x]:
                seen[y, x] = True
                dq.append((y, x))
    while dq:
        y, x = dq.popleft()
        for ny, nx in ((y - 1, x), (y + 1, x), (y, x - 1), (y, x + 1)):
            if 0 <= ny < h and 0 <= nx < w and cand[ny, nx] and not seen[ny, nx]:
                seen[ny, nx] = True
                dq.append((ny, nx))
    return seen


def head_anchor(fg):
    """(cx, top): horizontal centre of the upper half of the character and the topmost row (ear tips)."""
    ys, xs = np.where(fg)
    top, bot = ys.min(), ys.max()
    upper = ys < top + (bot - top) * 0.5
    return xs[upper].mean(), float(top)


def shift(img, dx, dy, fill):
    out = np.empty_like(img)
    out[:] = fill
    h, w, _ = img.shape
    ys0, ys1 = max(0, dy), min(h, h + dy)
    xs0, xs1 = max(0, dx), min(w, w + dx)
    out[ys0:ys1, xs0:xs1] = img[ys0 - dy:ys1 - dy, xs0 - dx:xs1 - dx]
    return out


def kmeans_palette(pixel_sets, bg, k, iters=40, seed=7):
    px = np.concatenate(pixel_sets).astype(np.int32)
    px = px[np.abs(px - np.array(bg)).sum(1) > 24]  # character pixels only
    cols, counts = np.unique(px, axis=0, return_counts=True)
    w = np.sqrt(counts.astype(float))
    scale = np.array([2.0, 4.0, 3.0])  # roughly perceptual channel weighting (redmean-like)
    x = cols * scale
    rng = np.random.default_rng(seed)
    cent = [x[rng.choice(len(x), p=w / w.sum())]]
    for _ in range(k - 1):  # weighted k-means++ seeding
        d = np.min([((x - c) ** 2).sum(1) for c in cent], axis=0) * w
        cent.append(x[rng.choice(len(x), p=d / d.sum())])
    cent = np.array(cent)
    for _ in range(iters):
        d = ((x[:, None, :] - cent[None, :, :]) ** 2).sum(2)
        lab = d.argmin(1)
        for j in range(k):
            m = lab == j
            if m.any():
                cent[j] = (x[m] * w[m, None]).sum(0) / w[m].sum()
    out = np.rint(cent / scale).clip(0, 255).astype(int)
    out = out[np.lexsort((out[:, 2], out[:, 1], out[:, 0]))]
    return np.vstack([np.array(bg)[None, :], out])


def to565(rgb):
    r, g, b = (int(v) for v in rgb)
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--preview", help="write preview PNGs here")
    args = ap.parse_args()

    anim = json.loads((SRC / "animation.json").read_text())
    sheet = np.asarray(Image.open(SRC / "Rizzler_Sprite_Sheet.png").convert("RGB"))
    bg = measure_bg(sheet)
    print("background", bg, file=sys.stderr)

    cells, anchors = [], []
    for i in range(16):
        r, c = divmod(i, 4)
        cell = sheet[r * CELL:(r + 1) * CELL, c * CELL:(c + 1) * CELL].copy()
        bgr = background_region(cell, bg)
        cell[bgr] = bg  # exact flat background
        cells.append(cell)
        anchors.append(head_anchor(~bgr))
    # target anchor = median over all frames (so most frames do not move at all)
    tx = float(np.median([a[0] for a in anchors]))
    ty = float(np.median([a[1] for a in anchors]))
    print("head anchor target", round(tx, 1), round(ty, 1), file=sys.stderr)

    aligned = []
    for i, cell in enumerate(cells):
        dx, dy = int(round(tx - anchors[i][0])), int(round(ty - anchors[i][1]))
        aligned.append(shift(cell, dx, dy, bg))
        print(f"frame {i:2d} shift dx={dx:+d} dy={dy:+d}", file=sys.stderr)

    # shared crop: centred on the character, slightly low because the tail hangs below the head
    cx = int(round(tx))
    x0 = max(0, cx - CROP // 2)
    y0 = max(0, int(round(ty)) - 14)
    x0 = min(x0, CELL - CROP)
    y0 = min(y0, CELL - CROP)

    sizes = anim.get("frame_sizes", [32, 64])
    frames = {s: [] for s in sizes}
    for img in aligned:
        crop = Image.fromarray(img[y0:y0 + CROP, x0:x0 + CROP])
        for s in sizes:
            frames[s].append(np.asarray(crop.resize((s, s), Image.LANCZOS)))

    # One shared palette. Background pixels dominate the image, so they are excluded and pinned to index 0; the other
    # 15 colours come from a weighted k-means over the distinct colours of the character (weight = sqrt(count) so
    # small but important colours such as the mint eyes, cream ears and pink mouth are not averaged away).
    pal = kmeans_palette([f.reshape(-1, 3) for s in sizes for f in frames[s]], bg, PALETTE_COLORS - 1)

    def index_frame(f):
        d = np.abs(f.astype(int)[:, :, None, :] - pal[None, None, :, :]).sum(3)
        return d.argmin(2).astype(np.uint8)

    idx = {s: [index_frame(f) for f in frames[s]] for s in sizes}

    # preview
    if args.preview:
        p = pathlib.Path(args.preview)
        p.mkdir(parents=True, exist_ok=True)
        for s in sizes:
            sheet_img = Image.new("RGB", (4 * s, 4 * s), bg)
            for i, f in enumerate(idx[s]):
                sheet_img.paste(Image.fromarray(pal[f].astype(np.uint8)), ((i % 4) * s, (i // 4) * s))
            sheet_img.resize((4 * s * (4 if s == 64 else 8),) * 2, Image.NEAREST).save(p / f"preview_{s}.png")

    def pack4(f):
        flat = f.reshape(-1)
        out = []
        for i in range(0, len(flat), 2):
            out.append(int(flat[i]) << 4 | int(flat[i + 1]))
        return out

    lines = ["// GENERATED by tools/make_rizzler_assets.py from assets/rizzler/. Do not edit by hand.",
             "// Palette-indexed Rizzler frames, 4 bits per pixel (high nibble = left pixel), index 0 = UI background.",
             "#pragma once", "#include <cstdint>", "#include <pgmspace.h>", "",
             f"constexpr int RZ_FRAMES = 16;",
             f"constexpr uint16_t RZ_BG565 = 0x{to565(bg):04X};",
             "constexpr uint16_t RZ_PALETTE[16] = {" + ", ".join(f"0x{to565(c):04X}" for c in pal) + "};", ""]
    for s in sizes:
        lines.append(f"constexpr int RZ_SIZE_{s} = {s};")
        lines.append(f"static const uint8_t RZ_FRAMES_{s}[RZ_FRAMES][{s * s // 2}] PROGMEM = {{")
        for f in idx[s]:
            lines.append("  {" + ",".join(str(v) for v in pack4(f)) + "},")
        lines.append("};")
        lines.append("")
    # timing straight from animation.json (state order is the firmware's enum order)
    lines.append("struct RzClip { uint8_t first; uint8_t count; uint16_t ms[4]; };")
    lines.append("// idle, curious, happy, sleepy")
    lines.append("static const RzClip RZ_CLIPS[4] = {")
    for name in ("idle", "curious", "happy", "sleepy"):
        st = anim["states"][name]
        assert st["frames"] == list(range(st["frames"][0], st["frames"][0] + 4)), name
        ms = st["durations_ms"]
        lines.append(f"  {{{st['frames'][0]}, 4, {{{', '.join(str(m) for m in ms)}}}}},  // {name}")
    lines.append("};")
    OUT.write_text("\n".join(lines) + "\n")
    print("wrote", OUT, OUT.stat().st_size, "bytes of source;", len(pal), "colours:", file=sys.stderr)
    for i, c in enumerate(pal):
        print(f"  {i:2d} #{c[0]:02x}{c[1]:02x}{c[2]:02x}", file=sys.stderr)


if __name__ == "__main__":
    main()
