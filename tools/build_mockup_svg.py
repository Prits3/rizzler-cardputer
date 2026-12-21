#!/usr/bin/env python3
"""Draw an original, stylised vector device into a copy of the animated mockup.

The animated README mockup had a photographic device picture that was generated using a
manufacturer product image as a visual reference. That is not cleared for redistribution, so this
script replaces it with a stylised drawing made from plain SVG shapes. It touches only the device
layer (between the `device:start` / `device:end` markers, or the original embedded raster the first
time it runs) and the <desc>. Rizzler's sprites, the screen layout and the typing animation are
left exactly as they were.

  python3 tools/build_mockup_svg.py     # reads rizzler-cardputer.svg, writes rizzler-cardputer-stylised.svg

Idempotent: running it again regenerates the same device layer.
"""
import os, re

ASSETS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "docs", "assets")
SVG = os.path.join(ASSETS, "rizzler-cardputer.svg")
OUT = os.path.join(ASSETS, "rizzler-cardputer-stylised.svg")
NAVY, LAV, MINT, INK = "#0b1020", "#c4a5ff", "#8cf5c8", "#e9edff"
KEY, KEY_EDGE = "#2b2547", "#4a4278"
MONO = "ui-monospace,SFMono-Regular,Menlo,Consolas,monospace"

ROWS = [
    ["esc", "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "-", "=", "del"],
    ["tab", "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "[", "]", "\\"],
    ["fn", "Aa", "A", "S", "D", "F", "G", "H", "J", "K", "L", ";", "'", "ok"],
    ["ctrl", "opt", "alt", "Z", "X", "C", "V", "B", "N", "M", ",", ".", "/", "space"],
]
ACCENT = {"fn": (LAV, NAVY), "opt": (MINT, NAVY), "del": (LAV, NAVY), "ok": (MINT, NAVY), "esc": (LAV, NAVY)}


def esc(t):
    return t.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


def device():
    o = []
    o.append("<!-- device:start (original vector drawing made for this project; not a photo and not a manufacturer image) -->")
    o.append(f'<defs><linearGradient id="body" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#efeafc"/><stop offset="1" stop-color="#cdc4ec"/></linearGradient></defs>')
    o.append(f'<rect x="90" y="165" width="1200" height="770" rx="46" fill="url(#body)" stroke="#6f5fae" stroke-width="5"/>')
    o.append(f'<rect x="104" y="179" width="1172" height="742" rx="36" fill="none" stroke="#ffffff" stroke-opacity=".7" stroke-width="3"/>')
    # label
    o.append(f'<text x="136" y="246" font-family="{MONO}" font-size="44" font-weight="800" fill="{NAVY}">CYBER</text>')
    o.append(f'<text x="136" y="296" font-family="{MONO}" font-size="44" font-weight="800" fill="#7a5fd0">DECK</text>')
    o.append(f'<rect x="136" y="318" width="150" height="8" rx="4" fill="{MINT}"/>')
    # screen bezel (the screen itself is drawn by the group that follows)
    o.append(f'<rect x="366" y="198" width="386" height="238" rx="18" fill="#0a0a14" stroke="#3b3560" stroke-width="6"/>')
    # speaker slots
    for i in range(6):
        o.append(f'<rect x="{800 + i * 26}" y="215" width="12" height="150" rx="6" fill="#a79cd2"/>')
    # module block with a chip, pin dots and a port
    o.append(f'<rect x="1000" y="198" width="250" height="215" rx="22" fill="#231c3d" stroke="#6d5ba8" stroke-width="5"/>')
    o.append(f'<rect x="1034" y="226" width="130" height="80" rx="12" fill="{MINT}"/>')
    o.append(f'<rect x="1046" y="238" width="106" height="56" rx="8" fill="none" stroke="{NAVY}" stroke-opacity=".5" stroke-width="3"/>')
    for r in range(2):
        for c in range(9):
            o.append(f'<circle cx="{1042 + c * 22}" cy="{342 + r * 36}" r="7" fill="{LAV}" fill-opacity="{0.9 if (r + c) % 2 == 0 else 0.45}"/>')
    o.append(f'<rect x="1228" y="262" width="52" height="86" rx="16" fill="#8d82bd" stroke="#6d5ba8" stroke-width="4"/>')
    o.append(f'<rect x="1240" y="280" width="28" height="50" rx="10" fill="#0a0a14"/>')
    # keyboard
    pitch, kw, kh, x0, y0, rp = 80, 68, 88, 136, 470, 112
    for ri, row in enumerate(ROWS):
        for ci, label in enumerate(row):
            x, y = x0 + ci * pitch, y0 + ri * rp
            fill, ink = ACCENT.get(label, (KEY, INK))
            o.append(f'<rect x="{x}" y="{y}" width="{kw}" height="{kh}" rx="14" fill="{fill}" stroke="{KEY_EDGE}" stroke-width="3"/>')
            if label == "space":
                o.append(f'<rect x="{x + 17}" y="{y + 52}" width="34" height="7" rx="3.5" fill="{ink}"/>')
            else:
                size = 32 if len(label) == 1 else (22 if len(label) <= 3 else 19)
                o.append(f'<text x="{x + kw / 2}" y="{y + 56}" text-anchor="middle" font-family="{MONO}" font-size="{size}" font-weight="700" fill="{ink}">{esc(label)}</text>')
    o.append("<!-- device:end -->")
    return "\n".join(o)


def main():
    s = open(SVG, encoding="utf-8").read()
    new = device()
    if "<!-- device:start" in s:
        s = re.sub(r"<!-- device:start.*?<!-- device:end -->", lambda m: new, s, flags=re.S)
    else:
        # first run: swap the embedded device raster (the <image> that sits before the screen group)
        s, n = re.subn(r'<image width="1383" height="1137" href="data:image/png;base64,[A-Za-z0-9+/=]+"/>', lambda m: new, s, count=1)
        assert n == 1, "device raster not found"
    s = re.sub(r'<desc id="description">.*?</desc>',
               '<desc id="description">An original, stylised vector illustration of a pocket keyboard deck on a transparent background. Rizzler the ghost-cat blinks and floats, fades away, and the screen types "Welcome to my project." The device stays still. Ten-second looping product mockup; drawn with SVG shapes plus embedded Rizzler sprites, SVG text and animation. No scripts or external dependencies.</desc>',
               s, flags=re.S)
    open(OUT, "w", encoding="utf-8").write(s)
    print("wrote", OUT, len(s), "bytes")


if __name__ == "__main__":
    main()
