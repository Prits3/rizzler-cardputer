# Security policy

Rizzler CYBERDECK is a small hobby project: firmware for the M5Stack Cardputer-ADV that runs offline. Reports are welcome and will be taken seriously, handled on a best-effort basis with no guaranteed timeline.

## Supported versions

Only the [latest release](https://github.com/Prits3/rizzler-cardputer/releases/latest) (currently v0.1.2) receives fixes. Older releases do not.

## How to report a vulnerability

Please **do not open a public issue** for a security problem. Use GitHub's private reporting instead:

**[Report a vulnerability](https://github.com/Prits3/rizzler-cardputer/security/advisories/new)** (or the Security tab, then "Report a vulnerability").

Include what you found, the firmware version (Settings > About), steps to reproduce, and what an attacker could do with it. Please keep it private until a fix is released, and do not include real Wi-Fi names or passwords in a report. Anything that is not a security problem (bugs, ideas, missing hardware reports) belongs in a normal [issue](https://github.com/Prits3/rizzler-cardputer/issues/new/choose).

## What the design does and does not protect

Knowing these limits will save you time:

- **No network surface for the game.** The missions, Rizzler and Ask Oyster contain no network code. The optional Wi-Fi tools (survey, connectivity check) switch the radio on only while open. The fake terminal in the game is a simulator: no command can touch the device, a network or a real file.
- **The USB developer console has no authentication, by design.** Anyone with physical USB access can inject key presses, read the screen and trigger the celebration through the serial port. It is a development tool, and physical access to the device already allows reflashing it, so this is not treated as a vulnerability. A way to reach the console *without* physical access would be one.
- **Wi-Fi details are stored unencrypted.** If you enter a Wi-Fi name and password for the optional tools, they are saved in the device's flash. Flash encryption and secure boot are not enabled, so someone who has the device can read them. Use a guest network, or leave Wi-Fi unconfigured (nothing needs it).
- **Notes are stored unencrypted** on the internal flash or the microSD card.
- **Level flags are not secrets.** They live in the source. Spoilers are handled by the [spoiler policy](docs/SPOILERS.md), not by this one.

## In scope

Memory-safety bugs or crashes reachable from the keyboard, the serial console, saved data or a Wi-Fi scan result; a way to make the firmware leak or overwrite stored data unexpectedly; secrets, tokens or personal data committed to this repository; the release files not matching the checksums published with them.

## Out of scope

Attacks that need physical access plus reflashing; the unauthenticated console as described above; the limits of third-party libraries (report those upstream: [M5Cardputer](https://github.com/m5stack/M5Cardputer), [M5Unified](https://github.com/m5stack/M5Unified), [Arduino-ESP32](https://github.com/espressif/arduino-esp32)); the Ask Oyster helper giving a wrong or incomplete answer (it is a fixed list and says so).

## Verifying a download

Each release includes `SHA256SUMS`. Check it before flashing: `shasum -a 256 -c SHA256SUMS`. The details of how each release was checked are in [docs/VERIFICATION.md](docs/VERIFICATION.md).
