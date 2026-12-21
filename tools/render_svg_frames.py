#!/usr/bin/env python3
"""Render frames of the animated README SVG with headless Chrome, at chosen times.

Why: a browser is the only honest way to check that the SMIL animation in
docs/assets/rizzler-cardputer.svg plays, and to cut a GIF fallback and a static
preview from it. The SVG is inlined into a throw-away HTML page, animations are
paused and seeked with setCurrentTime(), and Chrome takes a screenshot with a
transparent page background.

Usage:
  python3 tools/render_svg_frames.py OUT_DIR [--step 0.5] [--length 10] [--width 960]
Needs Google Chrome (macOS path below, or set CHROME=/path/to/chrome).
"""
import argparse, os, subprocess, sys, tempfile

CHROME = os.environ.get("CHROME", "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome")
SVG = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "docs", "assets", "rizzler-cardputer.svg")

PAGE = """<!doctype html><html><head><meta charset="utf-8"><style>
html,body{{margin:0;padding:0;background:transparent}}svg{{display:block;width:{w}px;height:auto}}
</style></head><body>{svg}<script>
const s=document.querySelector('svg');s.pauseAnimations();
s.setCurrentTime(parseFloat(location.hash.slice(1))||0);
</script></body></html>"""


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("out")
    ap.add_argument("--step", type=float, default=0.5)
    ap.add_argument("--length", type=float, default=10.0)
    ap.add_argument("--width", type=int, default=960)
    ap.add_argument("--svg", default=SVG, help="SVG to render (default: the README mockup)")
    ap.add_argument("--times", help="comma separated seconds, overrides step/length")
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    svg = open(a.svg, encoding="utf-8").read()
    height = round(a.width * 632 / 960)
    times = ([float(t) for t in a.times.split(",")] if a.times
             else [i * a.step for i in range(int(a.length / a.step))])
    with tempfile.TemporaryDirectory() as td:
        page = os.path.join(td, "page.html")
        with open(page, "w", encoding="utf-8") as f:
            f.write(PAGE.format(svg=svg, w=a.width))
        for t in times:
            out = os.path.join(a.out, f"f_{t:05.2f}.png")
            subprocess.run([CHROME, "--headless=new", "--disable-gpu", "--hide-scrollbars",
                            "--default-background-color=00000000",
                            f"--window-size={a.width},{height}", f"--screenshot={out}",
                            "--virtual-time-budget=1500", f"file://{page}#{t}"],
                           check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            print(out)


if __name__ == "__main__":
    sys.exit(main())
