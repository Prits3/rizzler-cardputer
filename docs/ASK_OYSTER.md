# Ask Oyster (offline helper)

The deck is its own device. Ask Oyster runs **entirely on the deck**: no Wi-Fi, mobile data, laptop, pairing or account, and the firmware contains no network path for it at all.
Open it from the home screen (**O**), the Oyster row, or the `ask` command inside a level. Entering and leaving never changes your level position.

## What it is, honestly
- A **fixed table of short, hand-written answers** matched by keywords. It is **not an AI**; every answer is labelled "Oyster (offline, not AI)". It never guesses: if nothing fits it says so and points to `topics`.
- **Game hints** ("hint", "I'm stuck", "what do I do") come from the level's own hint ladder, are labelled "Game hint (from the level)", and cost points exactly like the `hint` command.
- The conversation lives in memory only and is gone at power off. `Tab` clears it.

## What it knows (60+ topics)
- **The game:** flags, hidden files, permissions, chmod, terminal commands, cd/pwd, Tab and history, goals, score and ranks, unlocks, the debrief, restarting, saving, controls, Rizzler, lights, sound, storage, focus, tools, battery, screen dim.
- **Cyber basics:** passwords and passphrases, password managers, 2-step login, passkeys, phishing, social engineering, typosquatting, malware, ransomware, keyloggers, botnets/DDoS, firewalls, VPNs and hotspots, man-in-the-middle, encryption, hashing, base64 vs encryption, HTTPS/TLS, DNS, IP and MAC addresses, ports, SQL injection, XSS, zero-days, updates, backups, least privilege, SSH keys, credential stuffing, USB baiting, shoulder surfing, QR scams, default passwords, incident response, logs, cookies, privacy, honeypots, Linux, OSINT, CTFs and ethics.
- Say **topics** for the list. Greetings, "who are you" and "are you an AI?" get honest answers.

## Keys
Type, `Enter` asks. `;` `.` (or `Fn` arrows) scroll, `Tab` clears, `Esc` clears what you typed (then leaves), `Opt` home.

## Verification
Host tests cover every topic (length, no flag ever revealed, each topic reachable by its main keyword, small talk, no claim of a live link). On the device the smoke script checks the OFFLINE header, that the Wi-Fi radio stays off (`radio=0` in the console state), answers and hints, and that leaving returns to the same level state.

## History
An earlier build could link to a laptop companion for live answers. That code, its pairing screens and stored secrets were removed; the boot code also erases any link data an older build left in the device's storage. The laptop companion no longer exists in the repository (it survives only in the maintainer's local history).
