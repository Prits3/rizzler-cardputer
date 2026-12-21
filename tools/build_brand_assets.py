#!/usr/bin/env python3
"""Generate the README's brand assets in docs/assets/ (lavender, mint, midnight navy).

Writes: divider.svg, badge-*.svg, card-*.svg, rizzler-cardputer.gif (fallback for the
animated SVG), social-preview.png (1280x640, for GitHub's Settings > Social preview).

Every SVG has its own navy backing so it reads the same on GitHub's light and dark themes.
The GIF and the preview are cut from frames of docs/assets/rizzler-cardputer.svg rendered by
tools/render_svg_frames.py (run that first into /tmp/rzframes, 0.25 s apart).

  .venv/bin/python -I tools/build_brand_assets.py [--frames /tmp/rzframes]
"""
import argparse, glob, html, os
from PIL import Image, ImageDraw, ImageFont, ImageFilter

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
OUT = os.path.join(ROOT, "docs", "assets")
NAVY, NAVY2, PANEL = "#0b1020", "#141a33", "#10172e"
LAV, MINT, INK, MUTED = "#c4a5ff", "#8cf5c8", "#e9edff", "#9aa6d6"
MONO = "ui-monospace,SFMono-Regular,Menlo,Consolas,'Liberation Mono',monospace"
SANS = "-apple-system,'Segoe UI',Helvetica,Arial,sans-serif"


def w(name, text):
    with open(os.path.join(OUT, name), "w", encoding="utf-8") as f:
        f.write(text)


def esc(s):
    return html.escape(s, quote=True)


# ---------- divider ----------
def divider():
    w("divider.svg", f'''<svg xmlns="http://www.w3.org/2000/svg" width="880" height="16" viewBox="0 0 880 16" role="img" aria-label="divider">
<defs><linearGradient id="g" x1="0" x2="1"><stop offset="0" stop-color="{LAV}" stop-opacity="0"/><stop offset=".25" stop-color="{LAV}"/><stop offset=".75" stop-color="{MINT}"/><stop offset="1" stop-color="{MINT}" stop-opacity="0"/></linearGradient></defs>
<rect x="0" y="6" width="880" height="4" rx="2" fill="url(#g)"/>
<path d="M440 0l8 8-8 8-8-8z" fill="{NAVY}" stroke="{LAV}" stroke-width="2"/>
<rect x="437" y="5" width="6" height="6" fill="{MINT}"/>
</svg>
''')


# ---------- badges ----------
def badge(name, label, value, accent):
    cw = 6.6  # monospace 11px
    lw, vw = round(len(label) * cw + 16), round(len(value) * cw + 16)
    tw = lw + vw
    w(f"badge-{name}.svg", f'''<svg xmlns="http://www.w3.org/2000/svg" width="{tw}" height="22" viewBox="0 0 {tw} 22" role="img" aria-label="{esc(label)}: {esc(value)}">
<title>{esc(label)}: {esc(value)}</title>
<clipPath id="r"><rect width="{tw}" height="22" rx="6"/></clipPath>
<g clip-path="url(#r)"><rect width="{lw}" height="22" fill="{NAVY2}"/><rect x="{lw}" width="{vw}" height="22" fill="{accent}"/></g>
<rect x=".75" y=".75" width="{tw-1.5}" height="20.5" rx="5.5" fill="none" stroke="{accent}" stroke-opacity=".6" stroke-width="1.5"/>
<g font-family="{MONO}" font-size="11" font-weight="600">
<text x="{lw/2}" y="15" text-anchor="middle" fill="{INK}">{esc(label)}</text>
<text x="{lw+vw/2}" y="15" text-anchor="middle" fill="{NAVY}">{esc(value)}</text></g>
</svg>
''')


# ---------- feature cards ----------
def card(name, tag, title, l1, l2, accent):
    w(f"card-{name}.svg", f'''<svg xmlns="http://www.w3.org/2000/svg" width="320" height="124" viewBox="0 0 320 124" role="img" aria-label="{esc(title)}: {esc(l1)} {esc(l2)}">
<title>{esc(title)}: {esc(l1)} {esc(l2)}</title>
<defs><linearGradient id="b" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="{NAVY2}"/><stop offset="1" stop-color="{NAVY}"/></linearGradient></defs>
<rect x="1" y="1" width="318" height="122" rx="14" fill="url(#b)" stroke="{accent}" stroke-opacity=".7" stroke-width="2"/>
<rect x="1" y="1" width="8" height="122" rx="4" fill="{accent}"/>
<rect x="24" y="16" width="{len(tag)*7.2+16:.0f}" height="18" rx="9" fill="{accent}"/>
<text x="32" y="29" font-family="{MONO}" font-size="10" font-weight="700" fill="{NAVY}">{esc(tag)}</text>
<text x="24" y="62" font-family="{SANS}" font-size="20" font-weight="800" fill="{accent}">{esc(title)}</text>
<text x="24" y="85" font-family="{MONO}" font-size="12" fill="{INK}">{esc(l1)}</text>
<text x="24" y="104" font-family="{MONO}" font-size="11" fill="{MUTED}">{esc(l2)}</text>
</svg>
''')


# ---------- GIF fallback + social preview ----------
def load_frames(d):
    fr = sorted(glob.glob(os.path.join(d, "f_*.png")))
    if not fr:
        raise SystemExit(f"no frames in {d}; run tools/render_svg_frames.py {d} --step 0.25 first")
    return fr


def make_gif(frames):
    ims = []
    for p in frames:
        im = Image.open(p).convert("RGBA")
        im = im.resize((480, round(480 * im.height / im.width)), Image.LANCZOS)
        ims.append(im)
    out = []
    for im in ims:
        a = im.getchannel("A").point(lambda v: 255 if v > 127 else 0)
        # composite onto navy so antialiased edges do not leave a white halo, then re-apply the mask
        base = Image.new("RGBA", im.size, (11, 16, 32, 255))
        base.alpha_composite(im)
        p = base.convert("RGB").quantize(colors=255, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
        pal = p.getpalette()
        p.paste(255, mask=a.point(lambda v: 255 if v == 0 else 0))  # index 255 = transparent
        out.append(p)
    out[0].save(os.path.join(OUT, "rizzler-cardputer.gif"), save_all=True, append_images=out[1:],
                duration=250, loop=0, transparency=255, disposal=2, optimize=False)


def font(paths, size):
    for p in paths:
        if os.path.exists(p):
            try:
                return ImageFont.truetype(p, size)
            except OSError:
                pass
    return ImageFont.load_default()


def make_social(frame_path):
    W, H = 1280, 640
    bg = Image.new("RGB", (W, H), (11, 16, 32))
    # soft lavender / mint glows
    glow = Image.new("RGB", (W, H), (0, 0, 0))
    d = ImageDraw.Draw(glow)
    d.ellipse((720, 40, 1240, 560), fill=(70, 50, 120))
    d.ellipse((-160, 380, 360, 820), fill=(20, 80, 70))
    glow = glow.filter(ImageFilter.GaussianBlur(120))
    bg = Image.blend(bg, Image.eval(glow, lambda v: min(255, v)), 0.0)
    from PIL import ImageChops
    bg = ImageChops.add(bg, glow)
    dev = Image.open(frame_path).convert("RGBA")
    dev = dev.crop(dev.getchannel("A").getbbox())
    tw = 560
    dev = dev.resize((tw, round(tw * dev.height / dev.width)), Image.LANCZOS)
    shadow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    sx, sy = 680, (H - dev.height) // 2 + 6
    ImageDraw.Draw(shadow).rounded_rectangle((sx + 10, sy + 20, sx + tw - 10, sy + dev.height), 30, fill=(0, 0, 0, 170))
    shadow = shadow.filter(ImageFilter.GaussianBlur(24))
    bg = bg.convert("RGBA")
    bg.alpha_composite(shadow)
    bg.alpha_composite(dev, (sx, sy))
    dr = ImageDraw.Draw(bg)
    heavy = ["/System/Library/Fonts/Avenir Next.ttc", "/System/Library/Fonts/HelveticaNeue.ttc", "/Library/Fonts/Arial Bold.ttf"]
    reg = heavy
    mono = ["/System/Library/Fonts/Menlo.ttc", "/System/Library/Fonts/Courier.ttc"]
    f_title = font(heavy, 118)
    try:
        f_title.set_variation_by_name("Heavy")
    except Exception:
        pass
    f_sub = font(reg, 34)
    f_small = font(mono, 24)
    dr.text((64, 110), "RIZZLER", font=f_title, fill=(196, 165, 255))
    dr.text((68, 270), "Tiny keyboard. Big attitude.", font=f_sub, fill=(233, 237, 255))
    dr.text((68, 316), "Flags to capture.", font=f_sub, fill=(140, 245, 200))
    dr.text((68, 396), "An offline pocket CTF for the", font=f_small, fill=(154, 166, 214))
    dr.text((68, 428), "M5Stack Cardputer-ADV", font=f_small, fill=(154, 166, 214))
    x = 68
    for t, c in (("100% offline", (140, 245, 200)), ("3 missions", (196, 165, 255)), ("no cloud", (140, 245, 200))):
        tw_ = dr.textlength(t, font=f_small)
        dr.rounded_rectangle((x, 500, x + tw_ + 28, 544), 22, outline=c, width=2)
        dr.text((x + 14, 508), t, font=f_small, fill=c)
        x += tw_ + 44
    dr.text((sx, H - 40), "product mockup", font=font(mono, 16), fill=(120, 130, 175))
    bg.convert("RGB").save(os.path.join(OUT, "social-preview.png"), optimize=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--frames", default="/tmp/rzframes")
    ap.add_argument("--social-frame", default="f_02.00.png", help="frame file name used in the preview")
    a = ap.parse_args()
    os.makedirs(OUT, exist_ok=True)
    divider()
    badge("offline", "runs", "100% offline", MINT)
    badge("board", "board", "Cardputer-ADV", LAV)
    badge("release", "release", "v0.1.2", LAV)
    badge("tests", "tests", "76 host + 91/91 device", MINT)
    card("ctf", "GAME", "CTF missions", "3 offline levels, fake terminal", "Hidden files. chmod. Logs.", LAV)
    card("rizzler", "PET", "Rizzler", "Ghost-cat with moods and opinions", "No feeding schedule. Priorities.", MINT)
    card("oyster", "HELPER", "Ask Oyster", "68 predefined offline answers", "Not an AI. Says so on screen.", LAV)
    card("tools", "TOOLS", "Pocket tools", "Wi-Fi survey, tracker, device info", "Radio on only while a tool is open.", MINT)
    card("notes", "NOTES", "Notes + checklists", "Saved on the deck itself", "microSD path: untested.", LAV)
    card("focus", "FOCUS", "Focus timer", "Timer + stopwatch, keep running", "Chip stays up on other screens.", MINT)
    frames = load_frames(a.frames)
    make_gif(frames)
    make_social(os.path.join(a.frames, a.social_frame))
    print("wrote", sorted(os.listdir(OUT)))


if __name__ == "__main__":
    main()
