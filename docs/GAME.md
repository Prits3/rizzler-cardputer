# The game: three levels, one terminal

Everything here is fiction. The terminal is a tiny shell over an in-memory level: no command can touch the device, the network or a real file.
Flags are checked on the device against the level data; nothing is sent anywhere.

| Level | Name | Skill | What you do |
|---|---|---|---|
| 1 | Lost Password | hidden files (`ls -a`) | Find the vault key an intern hid on a laptop. |
| 2 | Locked Drawer | file permissions (`ls -l`, `chmod`) | A report is locked. Work out which file is yours to unlock and which is not. |
| 3 | Night Shift | reading logs and mail | Investigate a data leak at a freight company, find a hidden and locked flag file, then take an optional four-question debrief. |

Each level has 3-8 objectives, shown as `n/total` in the header and listed by `goals`. A flag has the form `FLAG{...}`. Submit with `flag FLAG{...}`.
Wrong flags are explained and cost nothing; malformed ones are not counted as tries. Submission is case sensitive for the text inside the braces.

## Hints
`hint` (or "hint" / "I'm stuck" in the offline Ask Oyster helper) gives progressive help for the next undone objective: a nudge, then where to look, then what to type; once every objective
is done it does the same for the flag step. A hint never contains a flag. The first three hints in a level cost 5 points each; later ones are free.

## Points
Per level (out of 100): flag, objectives, speed (the clock stops when the flag is accepted), and for level 3 four debrief answers; minus hint costs.
Ranks: S 90+, A 75+, B 55+, else C. Points are cumulative across levels. Replaying a level celebrates again (YAYYY! screen, sound, lights) but only adds the improvement over your best score.
Levels unlock in order. Everything is stored in the device's NVS and survives power-off; "Restart level" keeps points and unlocks, Settings > Reset progress clears everything.

## Victory
An accepted flag shows "YAYYY!" with confetti and a bouncing, happy Rizzler, counts up the points, plays a short melody (if sound is on) and runs a colour show on the RGB LED.
The animation polls the keyboard every frame, the sound and the LED run from the key-poll service loop, so nothing blocks. The LED returns to its previous colour (off) afterwards.
Settings > Victory lights switches the LED show off; Settings > Test celebration plays it on demand.

### The light (hardware facts and limits)
- The Cardputer-ADV has **one** addressable RGB pixel on GPIO21 (M5Unified pin table). It is inside the case, on the StampS3A module. "Different colours" therefore means a smooth colour sequence, not several lights.
- M5's documentation says the LED's power is switched by GPIO38, shared with the display backlight. The firmware never touches GPIO38 itself, so the LED needs the screen backlight on.
- M5Unified 0.2.29 defines its LED set-up but never calls it, so `M5.Led` is never enabled. The firmware drives GPIO21 with the Arduino core's `neopixelWrite` instead.
- **Not physically verified:** whether the light is visible through the case on the right-hand side, the colour order (GRB assumed), and brightness. If you try it (Settings > Test celebration, or the `win` console command), a hardware report is welcome.
- The screen's own confetti animation is separate and is not claimed to light the case.
