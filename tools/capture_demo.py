#!/usr/bin/env python3
"""Capture the demo frames from a real Cardputer over the developer console (USB serial, 115200).

These are FRAMEBUFFER captures (what the firmware draws into its screen canvas), not photos of the LCD, and each takes a few seconds
to transfer, so they cannot make a real-time video. tools/build_media.py stitches them into a labelled slideshow GIF.

It plays level 1 (the tutorial level) until the flag is submitted, resets progress at the end, and never prints or saves Wi-Fi details.
Usage: .venv/bin/python -I tools/capture_demo.py [outdir]     (default docs/media/frames)
Opening the serial port resets the board, which is what produces the first-run welcome on frame 01.
"""
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from deck_console import Deck  # noqa: E402

OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "docs", "media", "frames")
os.makedirs(OUT, exist_ok=True)
LEVEL1_FLAG = "FLAG{dotfiles_are_not_secret}"  # level 1 is the tutorial; the typed text is never on a captured frame


def main():
    d = Deck()

    def go(*keys, wait=0.3):
        for k in keys:
            if k.startswith("t:"):
                d.type(k[2:], settle=0.1)
            else:
                d.key(k, settle=0.1)
        time.sleep(wait)

    def run(*cmds, wait=0.3):
        for c in cmds:
            go("t:" + c, "enter", wait=wait)

    def shot(name):
        path = os.path.join(OUT, name + ".png")
        d.shot(path)
        print("captured", name, d.screen())

    def wait_for(screen, timeout=6.0):
        t0 = time.time()
        while time.time() - t0 < timeout:
            if d.screen() == screen:
                return True
            time.sleep(0.2)
        return False

    time.sleep(2.2)  # boot finished: splash, then home with the first-run welcome
    assert wait_for("home", 8), "device did not reach home"
    shot("01_home")
    go("enter", wait=0.5)  # Missions
    shot("02_missions")
    go("enter", wait=0.4)  # level card
    shot("03_level")
    go("enter", wait=0.4)  # Start -> briefing
    shot("04_briefing")
    go("enter", wait=0.5)  # terminal
    assert wait_for("mission-terminal"), "terminal did not open"
    run("ls", "cd home", "cat notes.txt")
    run("ls -a", wait=0.5)
    shot("05_clue")
    run("hint", wait=0.5)
    shot("06_hint")
    run("cd .vault", "cat readme.md", "cat key.txt", wait=0.3)
    run("flag " + LEVEL1_FLAG, wait=0.0)  # the victory screen replaces the terminal immediately
    for i, name in enumerate(["07_victory_a", "07_victory_b", "07_victory_c"]):
        if d.screen() == "victory":
            shot(name)
            time.sleep(0.6)
    go("enter", wait=0.8)  # leave the victory screen
    wait_for("mission-result", 4)
    shot("08_result")
    go("esc", "esc", "esc", wait=0.5)
    for _ in range(3):  # back to home whatever the depth
        if d.screen() == "home":
            break
        d.key("home")
        time.sleep(0.5)
    go("down", "enter", wait=0.5)  # Ask Oyster
    assert wait_for("chat"), "chat did not open"
    go("t:what is phishing", "enter", wait=0.6)
    shot("09_ask_oyster")
    go("home", wait=0.6)
    go("t:r", wait=0.5)
    go("enter", wait=0.4)
    shot("10_rizzler")
    d.key("home")
    time.sleep(0.5)

    # leave the device in a fresh state: Settings > Reset progress
    sel = int(d.state().get("detail", "sel=0").split("=")[1])
    for _ in range((5 - sel) % 6):
        go("down", wait=0.1)
    go("enter", wait=0.4)
    for _ in range(10):
        go("down", wait=0.1)
    go("enter", wait=0.4)
    go("enter", wait=0.6)
    d.key("home")
    print("final", {k: v for k, v in d.state().items() if k in ("screen", "pts", "radio")})
    d.close()


if __name__ == "__main__":
    main()
