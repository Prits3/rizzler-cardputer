#!/usr/bin/env python3
"""Assemble a release folder from the firmware build output (the build that was flashed and tested).

  .venv/bin/python -I tools/make_release.py 0.1.2 [--out dist/v0.1.2]

Writes, next to each other:
  rizzler-cyberdeck-vX.Y.Z-app-only.bin           the application image (.pio/build/cardputer-adv/firmware.bin, unchanged)
  rizzler-cyberdeck-vX.Y.Z-cardputer-adv-merged.bin  bootloader + partition table + boot_app0 + app, written from 0x0
  BUILD_INFO.txt (you write it) and SHA256SUMS covering all three files
Then verifies that the merged image holds the app unchanged at 0x10000. It does not touch the board or the network.
BUILD_INFO.txt is written by hand first, because it states what was and was not checked; it is checksummed too.
"""
import argparse, hashlib, os, shutil, subprocess, sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
BUILD = os.path.join(ROOT, "firmware", "oyster-os", ".pio", "build", "cardputer-adv")
BOOT_APP0 = os.path.expanduser("~/.platformio/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin")
ESPTOOL = os.path.expanduser("~/.platformio/packages/tool-esptoolpy/esptool.py")
PY = "/tmp/pio-venv/bin/python"


def sha(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for c in iter(lambda: f.read(1 << 20), b""):
            h.update(c)
    return h.hexdigest()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("version")
    ap.add_argument("--out")
    a = ap.parse_args()
    out = os.path.join(ROOT, a.out or f"dist/v{a.version}")
    os.makedirs(out, exist_ok=True)
    app = os.path.join(out, f"rizzler-cyberdeck-v{a.version}-app-only.bin")
    merged = os.path.join(out, f"rizzler-cyberdeck-v{a.version}-cardputer-adv-merged.bin")
    shutil.copyfile(os.path.join(BUILD, "firmware.bin"), app)
    subprocess.run([PY, ESPTOOL, "--chip", "esp32s3", "merge_bin", "-o", merged, "--flash_mode", "dio", "--flash_freq", "80m", "--flash_size", "8MB",
                    "0x0", os.path.join(BUILD, "bootloader.bin"), "0x8000", os.path.join(BUILD, "partitions.bin"),
                    "0xe000", BOOT_APP0, "0x10000", app], check=True, capture_output=True)
    m, b = open(merged, "rb").read(), open(app, "rb").read()
    assert m[0x10000:0x10000 + len(b)] == b, "merged image does not contain the app at 0x10000"
    assert sha(app) == sha(os.path.join(BUILD, "firmware.bin")), "app-only differs from the build output"
    info = os.path.join(out, "BUILD_INFO.txt")
    if not os.path.exists(info):
        sys.exit("write BUILD_INFO.txt in " + out + " first (it is checksummed too), then run this again")
    with open(os.path.join(out, "SHA256SUMS"), "w") as f:
        for p in [merged, app, info]:
            f.write(f"{sha(p)}  {os.path.basename(p)}\n")
    print(open(os.path.join(out, "SHA256SUMS")).read())
    print("merged contains the app unchanged at 0x10000: OK")


if __name__ == "__main__":
    sys.exit(main())
