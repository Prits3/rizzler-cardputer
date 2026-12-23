#!/usr/bin/env python3
"""Drive and inspect a Cyberdeck over its USB serial developer console (see firmware devconsole.h).

  python3 tools/deck_console.py state
  python3 tools/deck_console.py key enter
  python3 tools/deck_console.py type "cat readme.txt"
  python3 tools/deck_console.py shot /tmp/screen.png

`shot` captures the firmware's screen buffer (what it has drawn), not the physical LCD. Needs pyserial and Pillow.
Close any serial monitor first: two readers on one port garble each other.
"""
import base64
import glob
import sys
import time

import serial
from PIL import Image


def find_port():
    ports = sorted(glob.glob("/dev/cu.usbmodem*"))
    if not ports:
        raise SystemExit("no /dev/cu.usbmodem* port: is the Cardputer plugged in?")
    return ports[0]


class Deck:
    def __init__(self, port=None, baud=115200):
        self.ser = serial.Serial()
        self.ser.port = port or find_port()
        self.ser.baudrate = baud
        self.ser.timeout = 0.2
        self.ser.dtr = False  # asked for idle reset lines, but on macOS opening this port still reboots the board (boot banner, uptime restarts): see docs/VERIFICATION.md
        self.ser.rts = False
        self.ser.open()
        time.sleep(0.1)
        self.ser.reset_input_buffer()

    def close(self):
        self.ser.close()

    def _read_until_quiet(self, quiet=0.25, total=5.0, stop=None, first=1.0):
        lines, buf, last, t0 = [], b"", time.time(), time.time()
        while time.time() - t0 < total:
            chunk = self.ser.read(4096)
            if chunk:
                buf += chunk
                last = time.time()
                while b"\n" in buf:
                    ln, buf = buf.split(b"\n", 1)
                    s = ln.decode("utf-8", "replace").rstrip("\r")
                    lines.append(s)
                    if stop and s.startswith(stop):
                        return lines
            elif time.time() - last > quiet and lines:
                break
            elif time.time() - last > first and not lines:
                break
        return lines

    def cmd(self, line, **kw):
        self.ser.reset_input_buffer()  # drop anything the firmware printed since the last command
        self.ser.write((line + "\n").encode())
        kw.setdefault("first", 2.0)
        return self._read_until_quiet(**kw)

    def key(self, name, n=1, settle=0.15):
        out = self.cmd(f"key {name} {n}" if n != 1 else f"key {name}")
        time.sleep(settle)
        return out

    def type(self, text, settle=0.15):
        out = self.cmd("type " + text)
        time.sleep(settle)
        return out

    def state(self):
        for ln in self.cmd("state"):
            if ln.startswith("DECK state"):
                return dict(kv.split("=", 1) for kv in ln.split()[2:] if "=" in kv)
        return {}

    def screen(self):
        return self.state().get("screen")

    def shot(self, path):
        lines = self.cmd("shot", total=12.0, stop="SHOT END", quiet=2.0)
        if not any(l.startswith("SHOT BEGIN") for l in lines):
            raise RuntimeError("no screenshot: " + " | ".join(lines[:3]))
        hdr = next(l for l in lines if l.startswith("SHOT BEGIN")).split()
        w, h = int(hdr[2]), int(hdr[3])
        data = base64.b64decode("".join(l for l in lines if l and not l.startswith("SHOT") and not l.startswith("DECK")))
        if len(data) != w * h * 2:
            raise RuntimeError(f"short screenshot: {len(data)} of {w * h * 2} bytes")
        img = Image.new("RGB", (w, h))
        px = img.load()
        i = 0
        for y in range(h):
            for x in range(w):
                v = (data[i] << 8) | data[i + 1]  # big-endian RGB565 as stored by the canvas
                i += 2
                r, g, b = (v >> 11) & 31, (v >> 5) & 63, v & 31
                px[x, y] = ((r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2))
        img.save(path)
        return path


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return
    d = Deck()
    a = sys.argv[1]
    if a == "state":
        print(d.state())
    elif a == "key":
        print(d.key(sys.argv[2], int(sys.argv[3]) if len(sys.argv) > 3 else 1))
    elif a == "type":
        print(d.type(" ".join(sys.argv[2:])))
    elif a == "shot":
        print(d.shot(sys.argv[2] if len(sys.argv) > 2 else "/tmp/deck_screen.png"))
    else:
        print("\n".join(d.cmd(" ".join(sys.argv[1:]))))
    d.close()


if __name__ == "__main__":
    main()
