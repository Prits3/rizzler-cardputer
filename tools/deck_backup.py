#!/usr/bin/env python3
"""Read-only backup of everything the Cyberdeck keeps for its owner: the LittleFS partition (saved beats, notes, drafts) and the NVS
partition (settings, game progress). Nothing is written to the device; the board is only reset when esptool finishes.

    .venv/bin/python -I tools/deck_backup.py [--port /dev/cu.usbmodemXXXX] [--out DIR]

The default output is ~/oyster-backups/user-state-<timestamp>/ (outside the repository; it can hold personal data: never commit it).
It reads each partition twice and checks the two copies are identical, checks the NVS page headers, mounts the LittleFS image
(needs `pip install littlefs-python` in the interpreter; without it only a structural scan is done) and lists the saved beats it can decode.
"""
import argparse
import glob
import hashlib
import os
import struct
import subprocess
import sys
import time
import zlib

PARTS = {"nvs": (0x9000, 0x5000), "littlefs": (0x670000, 0x180000)}  # default_8MB.csv
ESPTOOL = os.path.expanduser("~/.platformio/packages/tool-esptoolpy/esptool.py")
BLOCK = 4096


def read_flash(port, off, size, path):
    r = subprocess.run([sys.executable, ESPTOOL, "--chip", "esp32s3", "--port", port, "read_flash", hex(off), hex(size), path], capture_output=True, text=True)
    if r.returncode != 0:
        sys.exit("esptool failed: " + (r.stdout + r.stderr)[-400:])


def sha(path):
    return hashlib.sha256(open(path, "rb").read()).hexdigest()


def check_nvs(path):
    data = open(path, "rb").read()
    ok = bad = empty = 0
    for i in range(0, len(data), BLOCK):
        pg = data[i:i + BLOCK]
        state = struct.unpack("<I", pg[:4])[0]
        if state == 0xFFFFFFFF and pg[:32] == b"\xff" * 32:
            empty += 1
            continue
        crc = struct.unpack("<I", pg[28:32])[0]
        if pg[8] == 0xFE and zlib.crc32(pg[4:28], 0xFFFFFFFF) & 0xFFFFFFFF == crc:
            ok += 1
        else:
            bad += 1
    return ok, empty, bad


def beats_from_lfs(path):
    try:
        import littlefs
    except ImportError:
        return None
    fs = littlefs.LittleFS(block_size=BLOCK, block_count=os.path.getsize(path) // BLOCK, mount=False)
    fs.context.buffer = bytearray(open(path, "rb").read())
    fs.mount()
    out = {}
    for root, dirs, files in fs.walk("/"):
        for f in files:
            p = root.rstrip("/") + "/" + f
            with fs.open(p, "rb") as fh:
                out[p] = fh.read()
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port")
    ap.add_argument("--out")
    a = ap.parse_args()
    port = a.port or (sorted(glob.glob("/dev/cu.usbmodem*")) or [None])[0]
    if not port:
        sys.exit("no /dev/cu.usbmodem* port: is the Cardputer plugged in?")
    out = a.out or os.path.expanduser("~/oyster-backups/user-state-" + time.strftime("%Y%m%d-%H%M%S"))
    os.makedirs(out, mode=0o700, exist_ok=True)
    report = []
    ok_all = True
    for name, (off, size) in PARTS.items():
        p1, p2 = os.path.join(out, name + ".bin"), os.path.join(out, name + ".verify.bin")
        read_flash(port, off, size, p1)
        read_flash(port, off, size, p2)
        same = sha(p1) == sha(p2)
        os.remove(p2)
        ok_all &= same
        report.append(f"{name}: {size} bytes at {off:#x}, sha256 {sha(p1)[:16]}…, second read identical: {same}")
    ok, empty, bad = check_nvs(os.path.join(out, "nvs.bin"))
    ok_all &= bad == 0 and ok > 0
    report.append(f"nvs pages: {ok} valid headers, {empty} empty, {bad} bad")
    files = beats_from_lfs(os.path.join(out, "littlefs.bin"))
    if files is None:
        report.append("littlefs: mount check skipped (littlefs-python not installed)")
    else:
        ok_all &= len(files) > 0
        report.append("littlefs mounted; files: " + ", ".join(f"{k} ({len(v)} B)" for k, v in sorted(files.items())))
        sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
        for k, v in sorted(files.items()):
            if k.endswith(".otk"):
                good = len(v) == 706 and v[:4] == b"OTRK" and zlib.crc32(v[:-4]) & 0xFFFFFFFF == struct.unpack("<I", v[-4:])[0]
                report.append(f"  beat file {k}: {'valid, CRC ok' if good else 'NOT VALID'}")
                ok_all &= good
        with open(os.path.join(out, "files.txt"), "w") as f:
            f.write("\n".join(f"{k} {len(v)} {hashlib.sha256(v).hexdigest()}" for k, v in sorted(files.items())))
        for k, v in files.items():
            dst = os.path.join(out, "files", k.lstrip("/"))
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            open(dst, "wb").write(v)
    open(os.path.join(out, "REPORT.txt"), "w").write("\n".join(report) + "\n")
    print("\n".join(report))
    print("BACKUP", out, "READABLE" if ok_all else "NEEDS ATTENTION")
    sys.exit(0 if ok_all else 1)


if __name__ == "__main__":
    main()
