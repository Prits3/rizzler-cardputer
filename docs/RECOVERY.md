# Recovery: get back to the factory firmware

Nothing in this repository writes to your board by itself. Flashing is something you run, so make the backup first ([INSTALL.md](INSTALL.md), step 0).

## Restore the backup

```bash
esptool.py --chip esp32s3 --port <port> --baud 921600 write_flash 0x0 cardputer-factory-backup.bin
```

Press reset afterwards; the M5Stack demo menu should come back. The file is the whole 8 MB flash, including the partition table, so it overwrites everything.

**Honest status:** this restore procedure follows esptool's documented behaviour, but the maintainer has **not** run a restore on real hardware. Until someone has, treat it as likely, not proven.
If you do try it, please say how it went in an issue.

## If the board stops showing up on USB

A broken application cannot lock the ROM bootloader, so the board can always be recovered:

1. Unplug USB. Hold the **G0** button while plugging USB back in (or hold G0 and tap reset).
2. The board appears as a serial port again, with a blank screen. That is normal in download mode.
3. Run the flash command again (option A in [INSTALL.md](INSTALL.md), or the restore above).

## No backup and you want M5Stack's firmware back

M5Stack publishes factory firmware and a web-based burning tool on the [Cardputer-ADV documentation page](https://docs.m5stack.com/en/core/Cardputer-Adv). Use their instructions; this project does not redistribute their firmware.

## Clear this firmware's saved data

- Progress only: **Settings > Reset progress**.
- Notes on internal flash: **Settings > Storage > Reset internal storage** (asks twice, never touches a microSD card).
- Everything, including settings: erase the flash (`esptool.py --chip esp32s3 --port <port> erase_flash`) and flash again.
