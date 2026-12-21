# Install

Supported hardware: **M5Stack Cardputer-ADV** (ESP32-S3, 8 MB flash, no PSRAM). The firmware sets itself up for the ADV; the original Cardputer is **untested**, so treat it as unsupported until someone reports back
(there is a [hardware report template](../.github/ISSUE_TEMPLATE/hardware_report.md)).

You need a USB-C **data** cable (charge-only cables are the most common reason a board never shows up) and Python 3.

## 0. Back up the factory firmware (do this once, takes a minute)

Flashing replaces whatever is on the board, including M5Stack's demo. A backup lets you [go back](RECOVERY.md).

```bash
pip install esptool
esptool.py --chip esp32s3 --port <port> --baud 921600 read_flash 0 0x800000 cardputer-factory-backup.bin
shasum -a 256 cardputer-factory-backup.bin     # note the hash somewhere
```

Find `<port>`: `ls /dev/cu.usbmodem*` on macOS, `/dev/ttyACM0` on Linux, the new `COM` port in Device Manager on Windows.
Keep the backup private: it can contain settings the demo saved, such as Wi-Fi details.

## Option A: build and flash from source (tested)

```bash
git clone https://github.com/Prits3/rizzler-cardputer.git
cd rizzler-cardputer/firmware/oyster-os
python3 -m venv .venv && .venv/bin/pip install platformio
.venv/bin/pio run -e cardputer-adv -t upload --upload-port <port>
```

The first build downloads the toolchain and the pinned libraries (a few minutes, needs internet once). The board definition requires the port to be given explicitly.
The folder is called `oyster-os` for historical reasons; the firmware is Rizzler CYBERDECK.

Pinned versions: espressif32 6.12.0 (Arduino-ESP32 2.0.17), M5Cardputer commit `3723771`, M5Unified 0.2.29, M5GFX 0.2.36.

## Option B: prebuilt image (not yet flash-tested by the maintainer)

Each [release](https://github.com/Prits3/rizzler-cardputer/releases) carries a single image and a checksum file. The v0.1.2 files are named for v0.1.2. (v0.1.0 and v0.1.1 carry the same older firmware, and keep their v0.1.0 file names.)

```bash
shasum -a 256 -c SHA256SUMS                      # must say OK
esptool.py --chip esp32s3 --port <port> --baud 921600 write_flash 0x0 rizzler-cyberdeck-v0.1.2-cardputer-adv-merged.bin
```

The image is bootloader, partition table, boot data and application merged at the offsets PlatformIO uses (`0x0`, `0x8000`, `0xe000`, `0x10000`). It is checked byte for byte against the build outputs,
but **writing that merged file to a board has not been tested**; option A is the path that has been. If something looks wrong, use option A or the [recovery steps](RECOVERY.md).

## First boot

The RGB LED plays a colour show and the welcome screen appears: Rizzler floats and says "Welcome to Rizzler". Press any key for the menu (the G0 button on top brings the welcome screen back from anywhere). On a fresh install she says hi and points you at **Missions**. Nothing asks for Wi-Fi, an account or a laptop.
Updating later keeps your settings, notes and progress (they live in separate flash areas that an upload does not touch).

## Troubleshooting

| Symptom | Try |
|---|---|
| No port appears | A different cable (data, not charge-only), another USB port. Press the reset button once. |
| Upload says it cannot connect | Hold **G0**, tap reset (or plug USB in while holding G0), then run the command again. |
| Linux: permission denied on the port | Add yourself to the `dialout` group and log in again. |
| The screen is blank after flashing | Press reset. If it stays blank, re-flash; if that fails, follow [RECOVERY.md](RECOVERY.md). |
| Build fails fetching a library | The build needs internet the first time. Check the pinned versions above are reachable. |

## Developer console

Over the USB serial port (115200 baud) the firmware accepts `help`, `state`, `key`, `type`, `shot` (a framebuffer capture), `led r g b` and `win`. **Opening the serial port resets the board**, so keep one connection open.
`tools/deck_smoke.py` and `tools/capture_demo.py` use it. See [ARCHITECTURE.md](ARCHITECTURE.md).
