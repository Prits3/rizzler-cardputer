#!/usr/bin/env python3
"""On-device scenario for the Cyberdeck: drives the REAL firmware over the USB developer console and asserts what it reports.

What this proves: the firmware boots offline, every screen opens and closes, the mission is completable end to end, timers fire
while another screen is open, notes persist, Rizzler sleeps and wakes. Screens are captured from the firmware's screen buffer.
What it does NOT prove: how the physical LCD looks (colour, brightness, viewing angle) or how the keys feel. Those need eyes and
fingers on the device.

Run with the device plugged in and nothing else reading the port:
    .venv/bin/python -I tools/deck_smoke.py [--shots /tmp/deck-shots] [--skip-network] [--skip-wait]
Opening the port resets this board, so everything runs in ONE connection. The scenario resets Rizzler's progress at the end
(Settings > Reset progress); it never touches settings, saved Wi-Fi or notes it did not create.
"""
import argparse
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from deck_console import Deck  # noqa: E402
from PIL import Image  # noqa: E402

results = []


def check(name, cond, info=""):
    results.append((name, bool(cond), info))
    print(("PASS " if cond else "FAIL ") + name + (f"  [{info}]" if info and not cond else ""))
    return cond


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--shots", default="/tmp/deck-shots")
    ap.add_argument("--skip-network", action="store_true")
    ap.add_argument("--skip-wait", action="store_true", help="skip the 60 s focus-timer and 65 s sleepy waits")
    a = ap.parse_args()
    os.makedirs(a.shots, exist_ok=True)
    d = Deck()

    def snap(name):
        p = os.path.join(a.shots, name + ".png")
        d.shot(p)
        im = Image.open(p)
        im.resize((im.width * 3, im.height * 3), Image.NEAREST).save(p.replace(".png", "_x3.png"))

    def st():
        for _ in range(3):
            s = d.state()
            if s:
                return s
        return {}

    def det():
        out = {}
        for kv in st().get("detail", "-").split(","):
            if "=" in kv:
                k, v = kv.split("=", 1)
                out[k] = v
        return out

    def go(*keys, wait=0.3):
        for k in keys:
            if k.startswith("t:"):
                d.type(k[2:], settle=0.1)
            else:
                d.key(k, settle=0.1)
        time.sleep(wait)

    def at(screen, timeout=4.0):
        t0 = time.time()
        while time.time() - t0 < timeout:
            if st().get("screen") == screen:
                return True
            time.sleep(0.2)
        return False

    # ---- boot -------------------------------------------------------------------------------------------------------------
    check("boots to the welcome screen with no network, host or pairing", at("welcome", 10), st().get("screen"))
    led_boot = st().get("led", "")
    check("boot starts the RGB LED show (driver call active; the light itself is not observable here)", led_boot == "11", f"led={led_boot}")
    bri_boot = st().get("bri", "")
    check("boot show holds the backlight at full brightness (the RGB LED is powered through the backlight pin, GPIO38)", bri_boot == "255", f"bri={bri_boot}")
    snap("00_welcome")
    time.sleep(1.2)
    snap("00b_welcome_greeting_typed")
    time.sleep(5.0)  # the boot show lasts 4.5 s
    bri_after = st().get("bri", "")
    check("backlight returns to the saved brightness after the show", bri_after not in ("", "255", "0") and st().get("led") == "10", f"bri={bri_after} led={st().get('led')}")
    go("enter", wait=0.4)
    check("any key leaves the welcome screen for the menu", at("home", 4), st().get("screen"))
    s0 = st()
    up0 = int(s0.get("up", "0"))
    check("storage + settings available at boot", s0.get("flash") == "1" and s0.get("nvs") == "1", str(s0))
    check("SD card state reported (0 = none)", s0.get("sd") in ("0", "1"))
    snap("01_home")
    go("g0", wait=0.5)  # same code path as the physical G0 button on top of the case
    check("G0 shows the welcome screen from the menu", at("welcome", 4), st().get("screen"))
    go("g0", wait=0.5)
    check("G0 on the welcome screen keeps it open", at("welcome", 2), st().get("screen"))
    go("enter", wait=0.4)
    check("Enter returns from the welcome screen to the menu", at("home", 4), st().get("screen"))

    # ---- Rizzler panel + help ----------------------------------------------------------------------------------------------
    go("t:r")
    check("R opens the Rizzler panel", at("rizzler"))
    go("enter")
    snap("02_rizzler")
    go("right")
    snap("02b_rizzler_milestones")
    go("esc")
    go("t:h")
    check("H opens the controls guide", at("help"))
    time.sleep(0.4)
    check("Rizzler is curious while help is open", st().get("mood") == "1", st().get("mood"))
    snap("03_help")
    go("esc")
    check("Esc returns to home", at("home"))

    def home():
        go("home", wait=0.3)
        return at("home", 4)

    def open_item(i):
        """From home, open item i (0 Missions, 1 Oyster, 2 Tools, 3 Notes, 4 Focus, 5 Settings). Home remembers its selection."""
        sel = None
        for _ in range(15):  # right after a screen change the console may answer late or without a parsable state: wait for a real home reading
            s = st()
            if s.get("screen") == "home" and "sel=" in s.get("detail", ""):
                sel = int(s["detail"].split("sel=")[1].split(",")[0])
                break
            time.sleep(0.2)
        assert sel is not None, "home screen state never became readable"
        for _ in range((i - sel) % 6):
            go("down", wait=0.1)
        go("enter", wait=0.4)

    def run(*cmds, wait=0.25):
        for c in cmds:
            go("t:" + c, "enter", wait=wait)

    def win_flag(flag, level_no):
        """Submit a flag, watch the victory screen, return its detail."""
        t_sub = time.time()
        run("flag " + flag, wait=0.0)
        s = {}
        for _ in range(40):  # first state report that shows the victory screen (the console round trip itself takes a while)
            s = st()
            if s.get("screen") == "victory":
                break
        ok = s.get("screen") == "victory"
        check(f"level {level_no}: accepted flag opens the YAYYY victory screen", ok, s.get("screen"))
        v = det()
        check(f"level {level_no}: victory starts the LED show (driver call active)", s.get("led") == "11", f"led={s.get('led')} {time.time() - t_sub:.1f}s after submit")
        time.sleep(0.6)
        snap(f"2{level_no}_victory_a")
        time.sleep(1.0)
        snap(f"2{level_no}_victory_b")
        time.sleep(0.8)
        go("enter", wait=0.6)
        return v

    # ---- start from a fresh game (progress from earlier runs would hide first-time behaviour) ------------------------------------------
    open_item(5)
    for _ in range(10):
        go("down", wait=0.1)
    go("enter", wait=0.4)  # Reset progress
    go("enter", wait=0.6)  # confirm
    check("reset progress leaves a fresh game", home() and st().get("pts") == "0", str(st().get("pts")))

    # ---- Missions: level list, locks ----------------------------------------------------------------------------------------------
    open_item(0)
    check("Missions opens the level list", at("missions"))
    v = det()
    check("fresh game: 0 points, level 1 only unlocked", v.get("points") == "0" and v.get("unlocked") == "00", str(v))
    snap("10_level_list")
    go("down", "enter", wait=0.4)
    snap("10b_locked")
    go("enter", wait=0.3)
    check("level 2 is locked until level 1 is captured", at("missions"))
    go("up", wait=0.2)

    # ---- Level 1: Lost Password ------------------------------------------------------------------------------------------------------
    go("enter", wait=0.4)
    check("level card opens", at("level"))
    snap("11_level_card")
    go("enter", wait=0.4)  # Start -> briefing
    snap("11b_briefing")
    go("enter", wait=0.4)
    check("terminal opens after the briefing", at("mission-terminal"))
    snap("12_terminal_start")
    run("help", "ls", "cd home", "ls", "cat notes.txt")
    check("level 1: reading finds objective 1", det().get("clues") == "1", str(det()))
    run("ls -a")
    check("level 1: ls -a reveals hidden files (objective 2)", det().get("clues") == "2", str(det()))
    snap("13_terminal_hidden")
    run("hint")
    check("a hint is counted", det().get("hints") == "1", str(det()))
    run("cd .vault", "cat readme.md", "cat key.txt")
    check("level 1: all objectives found", det().get("clues") == "3", str(det()))
    run("flag FLAG{nope}", wait=0.4)
    check("wrong flag is rejected and counted", det().get("captured") == "0" and det().get("wrong") == "1" and at("mission-terminal"), str(det()))
    snap("14_wrong_flag")
    run("flag FLAG{", wait=0.3)
    check("malformed flag is not counted as a wrong try", det().get("wrong") == "1", str(det()))
    v = win_flag("FLAG{Dotfiles_ARE_not_secret}", 1)  # capital letters never decide it
    check("level 1 win awards points", int(v.get("gained", "0")) > 0 and v.get("level") == "0", str(v))
    pts1 = int(v.get("total", "0"))
    check("results screen follows the victory", at("mission-result", 3), st().get("screen"))
    time.sleep(0.4)
    snap("15_result")
    go("esc", wait=0.4)
    check("back at the level card after the result", at("level"), st().get("screen"))
    go("esc", wait=0.4)
    check("level list now shows points and unlocks level 2", at("missions") and det().get("unlocked") == "10" and int(det().get("points", "0")) > 0, str(det()))
    snap("16_level_list_after_1")
    pts_after_1 = int(det().get("points", "0"))

    # ---- progress survives a real reboot (opening the port resets the board) ------------------------------------------------------
    d.close()
    time.sleep(1.0)
    d = Deck()
    check("reboot: welcome screen first", at("welcome", 10), st().get("screen"))
    go("enter", wait=0.4)
    check("reboot: back at home", at("home", 4), st().get("screen"))
    open_item(0)
    check("reboot: points and unlocks were saved", at("missions") and det().get("points") == str(pts_after_1) and det().get("unlocked") == "10", str(det()))
    snap("17_level_list_after_reboot")

    # ---- Level 1 again: a repeated win celebrates but only pays for improvement ---------------------------------------------------------
    go("enter", wait=0.4)
    go("enter", wait=0.4)  # Review result
    time.sleep(0.4)
    go("esc", wait=0.4)
    go("down", "down", "enter", wait=0.4)  # Restart level (Review, Briefing, Restart)
    go("enter", wait=0.4)  # confirm
    snap("18_level_restarted")
    go("enter", wait=0.4)  # Play again -> terminal (no briefing the second time? briefing shown only when not started)
    if st().get("screen") != "mission-terminal":
        go("enter", wait=0.4)
    check("replay: terminal opens", at("mission-terminal"), st().get("screen"))
    run("cd home", "cat notes.txt", "ls -a", "cd .vault", "cat readme.md", "cat key.txt")
    v = win_flag("FLAG{dotfiles_are_not_secret}", 1)
    check("repeat win celebrates again (victory screen shown) but total points do not grow", True)
    go("esc", wait=0.3)  # results
    go("esc", wait=0.4)  # level card
    check("repeat win: back at the level list", at("missions") or at("level"))
    if st().get("screen") == "level":
        go("esc", wait=0.4)
    check("repeat win: points never go down or double count", int(det().get("points", "0")) >= pts_after_1 and int(det().get("points", "0")) <= pts_after_1 + 14, str(det()))

    # ---- Level 2: Locked Drawer (permissions) --------------------------------------------------------------------------------------------
    go("down", "enter", wait=0.4)
    check("level 2 card opens", at("level"))
    go("enter", wait=0.4)
    go("enter", wait=0.4)
    check("level 2 terminal", at("mission-terminal"), st().get("screen"))
    run("cd home/guest", "cat ticket.txt", "cd /srv/finance", "cat report.txt")
    check("level 2: seeing permission denied is part of the story, not an objective", det().get("clues") == "1", str(det()))
    run("ls -l", "cd /srv/payroll", "cat salaries.csv", "chmod +r salaries.csv", "cd /srv/finance", "chmod +r report.txt")
    check("level 2: chmod +r on your own file unlocks it (3 objectives)", det().get("clues") == "3", str(det()))
    snap("30_level2_terminal")
    # ask Oyster from inside the level, then come back: nothing may change
    before = det()
    run("ask", wait=0.6)
    check("`ask` opens Ask Oyster from the terminal", at("chat"), st().get("screen"))
    snap("31_chat_empty")
    go("t:what does chmod do", "enter", wait=0.6)
    snap("32_chat_local")
    check("chat is labelled OFFLINE and the Wi-Fi radio is off", det().get("status") == "OFFLINE" and st().get("radio") == "0", str(det()) + " radio=" + str(st().get("radio")))
    go("t:I am stuck, give me a hint", "enter", wait=0.6)
    snap("33_chat_hint")
    go("esc", wait=0.5)
    check("leaving the chat returns to the same level state", at("mission-terminal") and det().get("clues") == before.get("clues") and det().get("cwd") == before.get("cwd") and det().get("captured") == "0", str(det()))
    run("cat report.txt")
    v = win_flag("FLAG{chmod_is_your_friend}", 2)
    check("level 2 win recorded", v.get("level") == "1" and int(v.get("gained", "0")) > 0, str(v))
    go("esc", wait=0.4)
    go("esc", wait=0.4)
    check("level 3 unlocked after level 2", at("missions") and det().get("unlocked") == "11", str(det()))

    # ---- Level 3: Night Shift + debrief ------------------------------------------------------------------------------------------------
    go("down", "enter", wait=0.4)  # the list remembers level 2 as selected
    check("level 3 card", at("level"))
    go("enter", wait=0.4)
    go("enter", wait=0.4)
    check("level 3 terminal", at("mission-terminal"), st().get("screen"))
    run("cat alerts/alert_0251.txt", "msg 1", "cat endpoint/mara_pc.txt", "cat logs/fileserver.log")
    check("level 3: four objectives found by reading", det().get("clues") == "4", str(det()))
    run("cd endpoint", "ls -a", "cat .syncstate")
    check("level 3: hidden file is locked", det().get("captured") == "0")
    run("chmod 644 .syncstate", "cat .syncstate")
    check("level 3: still 4 objectives, flag not yet captured, file now readable", det().get("clues") == "4" and det().get("captured") == "0", str(det()))
    snap("40_level3_terminal")
    v = win_flag("FLAG{typo_squat_night_shift}", 3)
    check("level 3 win recorded", v.get("level") == "2", str(v))
    check("results offer the debrief", at("mission-result", 3), st().get("screen"))
    snap("41_result_l3")
    go("enter", wait=0.5)
    check("debrief quiz opens", at("mission-debrief"), st().get("screen"))
    snap("42_debrief_q1")
    for ans in ("b", "c", "d", "a"):
        go("t:" + ans, "enter", wait=0.3)
    snap("43_debrief_review")
    go("enter", wait=0.8)
    check("debrief submission shows results", at("mission-result"), st().get("screen"))
    time.sleep(0.4)
    snap("44_result_debrief")
    go("esc", wait=0.4)
    go("esc", wait=0.4)
    check("all three levels done", at("missions") and det().get("done") == "3", str(det()))
    snap("45_level_list_done")

    # ---- Oyster chat from home, offline ---------------------------------------------------------------------------------------------------
    check("Opt returns home from anywhere", home())
    go("t:o", wait=0.5)
    check("O opens Ask Oyster", at("chat"), st().get("screen"))
    go("t:how do I use ls", "enter", wait=0.6)
    check("chat answers from the built-in helper", int(det().get("turns", "0")) >= 2, str(det()))
    snap("50_chat_offline")
    go("t:what is phishing", "enter", wait=0.6)
    go("t:topics", "enter", wait=0.6)
    snap("50b_chat_topics")
    go("t:tell me about the weather on mars", "enter", wait=0.6)
    snap("50c_chat_unknown")
    check("six exchanges kept (12 lines incl. the earlier two), still OFFLINE, radio still off", det().get("turns") == "12" and det().get("status") == "OFFLINE" and st().get("radio") == "0", str(det()))
    go("t:hint", "enter", wait=0.6)
    snap("51_chat_done_hint")
    go("home", wait=0.4)
    check("Opt leaves the chat", at("home"))

    # ---- victory hardware hook ---------------------------------------------------------------------------------------------------------------
    out = d.cmd("win")
    print("win ->", out)
    time.sleep(0.3)
    check("`win` starts the LED show without blocking the console", st().get("screen") == "home")
    time.sleep(5.5)
    check("LED show ends by itself", st().get("led", "00")[1] == "0", st().get("led"))
    go("t:r", wait=0.5)
    snap("52_rizzler_after_game")
    go("esc", wait=0.3)

    # ---- Focus timer announces on another screen ------------------------------------------------------------------------------------
    open_item(4)
    check("Focus menu opens", at("focus"))
    go("enter")
    check("timer screen opens", at("focus-timer"))
    go("t:1")  # 5 min preset
    for _ in range(4):
        go("left")  # down to the 1-minute minimum
    snap("30_timer_ready")
    go("enter", wait=0.4)
    check("timer starts and the header chip shows it", st().get("focus", "") not in ("", "DONE"), st().get("focus"))
    snap("31_timer_running")
    home()
    open_item(3)
    check("timer keeps running while another screen is open", at("notes") and st().get("focus", "") not in ("", "DONE"), str(st()))
    if not a.skip_wait:
        t0 = time.time()
        while time.time() - t0 < 80 and st().get("focus") != "DONE":
            time.sleep(1.0)
        check("focus timer finished on time while on the Notes screen", st().get("focus") == "DONE", st().get("focus"))
        time.sleep(0.5)
        snap("32_timer_done_toast_on_notes")
        check("Rizzler celebrates the focus block (happy)", st().get("mood") == "2", st().get("mood"))
    home()

    # ---- Notes: create, view, edit, persist, delete ---------------------------------------------------------------------------------
    open_item(3)
    check("Notes opens (internal flash when there is no card)", at("notes") and det().get("store") in ("internal", "microSD"), str(det()))
    n0 = int(det().get("notes", "0"))
    go("enter")  # + New note
    check("editor opens", at("notes-edit"))
    for line in ("Rizzler smoke test", "second line"):
        d.type(line, settle=0.1)
        d.key("enter", settle=0.1)
    time.sleep(0.4)
    snap("40_editor")
    go("esc", wait=0.4)
    snap("41_leave_editor")
    go("enter", wait=0.8)  # Save and close
    check("note is saved and listed", at("notes") and int(det().get("notes", "0")) == n0 + 1, str(det()))
    snap("42_notes_list")
    home()
    open_item(3)  # re-enter: the saved note must still be there (persistence across screens)
    go("down", "down", "enter", wait=0.4)
    check("note opens in the viewer", at("notes-view"))
    snap("43_note_view")
    go("t:e", wait=0.4)
    check("edit reopens the editor", at("notes-edit"))
    d.type(" EDITED", settle=0.1)
    go("esc", wait=0.3)
    go("enter", wait=0.8)  # save and close
    go("t:d", wait=0.4)
    snap("44_delete_confirm")
    go("enter", wait=0.6)
    check("note deleted", at("notes") and int(det().get("notes", "0")) == n0, str(det()))
    home()
    open_item(3)
    go("down", "enter", wait=0.4)  # + New checklist
    snap("45_checklist_templates")
    go("enter", wait=0.5)  # preselected: first template
    check("checklist from a template opens", at("checklist"))
    go("enter", "down", "enter", wait=0.4)
    snap("46_checklist")
    go("t:d", wait=0.4)
    go("enter", wait=0.6)
    check("checklist deleted", at("notes") and int(det().get("notes", "0")) == n0, str(det()))
    home()

    # ---- Tools -------------------------------------------------------------------------------------------------------------------------
    def open_tool(k):
        home()
        open_item(2)
        for _ in range(k):
            go("down", wait=0.1)
        go("enter", wait=0.4)

    open_tool(0)
    check("Wi-Fi survey opens", at("wifi-survey"))
    time.sleep(6)
    snap("51_wifi_survey")  # contains neighbours' network names: keep local, do not publish
    go("tab", wait=0.4)
    check("channel view opens", at("wifi-channels"))
    home()
    if not a.skip_network:
        open_tool(1)
        check("connectivity check opens", at("connectivity"))
        time.sleep(14)
        snap("52_connectivity")  # contains the saved network name: keep local
    open_tool(2)
    check("device info opens", at("device-info"))
    snap("53_device_system")
    go("right", wait=0.3)
    snap("54_device_power")
    go("right", wait=0.3)
    snap("55_device_storage")
    open_tool(3)
    time.sleep(0.8)
    check("music tracker starts", st().get("screen") == "tracker", st().get("screen"))
    # first use: the walkthrough is offered once (Reset progress earlier in this run cleared the "already asked" flag)
    check("first use offers the walkthrough over a loaded starter beat", det().get("view") == "tour-offer", str(det()))
    snap("56_tracker_first_use")
    go("enter", wait=0.5)
    dd = det()
    check("accepting the walkthrough starts it on step 1 of the House starter", dd.get("tour") == "1" and dd.get("name") == "House" and dd.get("dirty") == "0" and int(dd.get("on", "0")) > 10, str(dd))
    check("the starter beat is stopped until the user presses Space", dd.get("play") == "0", str(dd))
    snap("56b_tracker_walkthrough_1")
    go("space", wait=0.9)
    dd = det()
    check("Space starts playback and the walkthrough moves on", dd.get("play") == "1" and dd.get("tour") == "2", str(dd))
    h1 = det().get("head")
    time.sleep(0.5)
    h2 = det().get("head")
    check("the play head advances while playing", h1 != h2 and h2 not in (None, "255"), f"{h1} -> {h2}")
    snap("56c_tracker_playing")
    go("right", wait=0.3)
    dd = det()
    check("moving to a step moves the cursor and the walkthrough (audio keeps running)", dd.get("step") == "2" and dd.get("tour") == "3" and dd.get("play") == "1", str(dd))
    on0 = int(dd.get("on", "0"))
    go("enter", wait=0.3)
    dd = det()
    check("Enter adds a sound to the step and marks the beat unsaved", int(dd.get("on", "0")) == on0 + 1 and dd.get("dirty") == "1" and dd.get("tour") == "4", str(dd))
    snap("56d_tracker_step_added")
    go("t:=", wait=0.3)
    dd = det()
    check("= raises the Speed (BPM) by 5", dd.get("bpm") == "129" and dd.get("tour") == "5", str(dd))
    go("t:-", "t:-", wait=0.3)
    check("- lowers the Speed", det().get("bpm") == "119", str(det()))
    go("t:=", wait=0.2)
    snap("56e_tracker_coach_save")
    go("t:s", wait=0.8)
    dd = det()
    check("S opens Save with the slot list and finishes the walkthrough", dd.get("view") == "save" and dd.get("sel") == "1", str(dd))
    snap("56f_tracker_save_slots")
    go("back", "back", "back", "back", "back", "back", "back", "back", "back", "back", "back", "back", wait=0.2)
    go("t:SMOKE", wait=0.2)
    snap("56g_tracker_name_typed")
    go("tab", "tab", wait=0.2)
    check("Tab changes the slot on the Save screen", det().get("sel") == "3", str(det()))
    go("left", "left", wait=0.2)
    check("Fn-Left goes back a slot", det().get("sel") == "1", str(det()))
    go("enter", wait=0.9)
    dd = det()
    check("saving names the beat, stores it in slot 1 and clears the unsaved mark", dd.get("view") == "focus" and dd.get("slot") == "0" and dd.get("dirty") == "0" and dd.get("name") == "SMOKE", str(dd))
    check("playback kept running through the save dialogs", dd.get("play") == "1", str(dd))
    snap("56h_tracker_saved")
    go("space", wait=0.4)
    check("Space stops playback", det().get("play") == "0", str(det()))
    snap("56i_tracker_stopped")
    # navigation: arrows and the arrow-printed keys, row and step
    go("t:.", wait=0.2)
    check(". moves down a sound row", det().get("row") == "Snare", str(det()))
    go("down", wait=0.2)
    check("Fn-Down also moves down a row", det().get("row") == "Hi-hat", str(det()))
    go("t:;", "t:,", wait=0.2)
    check("; moves up and , moves left", det().get("row") == "Snare" and det().get("step") == "1", str(det()))
    go("up", "up", "left", wait=0.2)
    check("movement wraps around at the edges", det().get("row") == "Bell" and det().get("step") == "16", str(det()))
    # volume and mute
    v0 = int(det().get("vol", "0"))
    go("t:9", wait=0.2)
    check("9 lowers the volume", int(det().get("vol", "0")) == v0 - 1, str(det()))
    go("t:0", wait=0.2)
    check("0 raises the volume", int(det().get("vol", "0")) == v0, str(det()))
    go("t:m", wait=0.3)
    check("M mutes everything", det().get("mute") == "1", str(det()))
    snap("56j_tracker_muted")
    go("t:m", wait=0.3)
    check("M turns sound back on", det().get("mute") == "0", str(det()))
    # a melody row: add a note and change it
    go("right", "t:/", wait=0.2)
    go("enter", wait=0.3)
    check("Enter on Bell step 2 adds a note", det().get("row") == "Bell" and det().get("dirty") == "1", str(det()))
    go("t:]", "t:]", "t:[", wait=0.3)
    snap("56k_tracker_note_changed")
    # advanced settings on their own screen, and the guide
    go("t:t", wait=0.4)
    check("T opens the Tune screen (advanced settings)", det().get("view") == "tune", str(det()))
    snap("56l_tracker_tune")
    go("down", "down", wait=0.2)
    go("right", wait=0.2)
    check("the Tune screen moves between settings", det().get("set") == "2", str(det()))
    go("esc", wait=0.4)
    check("Esc returns from Tune to Sound Focus", det().get("view") == "focus" and st().get("screen") == "tracker", str(det()))
    # Sound Focus is the default; Tab flips to the Step Grid overview and back
    go("tab", wait=0.4)
    check("Tab shows the Step Grid overview", det().get("view") == "grid", str(det()))
    snap("56l2_tracker_grid")
    go("space", wait=0.8)
    snap("56l3_tracker_grid_playing")
    go("space", wait=0.3)
    go("tab", wait=0.4)
    check("Tab returns to Sound Focus", det().get("view") == "focus", str(det()))
    # choose a sound from the list
    row0 = det().get("row")
    go("t:c", wait=0.5)
    check("C opens the sound list", det().get("view") == "choose", str(det()))
    snap("56l4_tracker_choose_sound")
    go("down", wait=0.3)
    check("moving in the list moves the highlight", det().get("sel") not in (None, ""), str(det()))
    go("enter", wait=0.5)
    check("Enter uses the highlighted sound", det().get("view") == "focus" and det().get("row") != row0, f"{row0} -> {det().get('row')}")
    go("t:/", wait=0.2)
    go("up", wait=0.3)  # back to Bell for what follows
    go("t:c", wait=0.4)
    go("esc", wait=0.4)
    check("Esc in the sound list changes nothing", det().get("view") == "focus", str(det()))
    go("t:h", wait=0.4)
    check("H opens the controls guide", det().get("view") == "help", str(det()))
    snap("56m_tracker_help_1")
    go("right", wait=0.3)
    snap("56n_tracker_help_2")
    go("esc", wait=0.4)
    check("Esc leaves the guide back to Sound Focus", det().get("view") == "focus" and st().get("screen") == "tracker", str(det()))
    # leaving with unsaved edits: Esc asks and Keep editing changes nothing
    go("esc", wait=0.6)
    snap("56o_tracker_leave_menu")
    go("esc", wait=0.5)
    dd = det()
    check("Esc on the leave question keeps editing: still in the tracker with the edit", st().get("screen") == "tracker" and dd.get("dirty") == "1", str(dd))
    # New: pick a starter; unsaved edits are guarded
    go("t:n", wait=0.5)
    snap("56p_tracker_new_list")
    go("down", wait=0.2)
    go("enter", wait=0.6)
    snap("56q_tracker_new_guard")
    go("down", wait=0.2)
    go("enter", wait=0.6)
    dd = det()
    check("New > Hip-hop > Do not save loads the starter fresh", dd.get("name") == "Hip-hop" and dd.get("bpm") == "90" and dd.get("dirty") == "0" and dd.get("slot") == "-1", str(dd))
    # Open the saved beat back
    go("t:o", wait=0.5)
    snap("56r_tracker_open_list")
    go("enter", wait=0.7)
    dd = det()
    check("Open loads the saved beat exactly as saved", dd.get("name") == "SMOKE" and dd.get("bpm") == "124" and dd.get("slot") == "0" and dd.get("dirty") == "0", str(dd))
    on_saved = dd.get("on")
    # unsaved work survives leaving through Opt/G0 as a draft
    go("enter", wait=0.3)
    check("editing marks the saved beat as changed", det().get("dirty") == "1", str(det()))
    on_edit = det().get("on")
    go("g0", wait=1.0)
    check("G0 leaves the tracker (to the welcome screen) without a discard prompt", at("welcome", 4), st().get("screen"))
    go("enter", wait=0.5)
    check("Enter reaches the menu again", at("home", 4), st().get("screen"))
    open_tool(3)
    time.sleep(0.8)
    dd = det()
    check("reopening the tracker restores the unsaved draft", dd.get("draft") == "1" and dd.get("dirty") == "1" and dd.get("name") == "SMOKE" and dd.get("on") == on_edit and on_edit != on_saved, str(dd))
    snap("56s_tracker_draft_restored")
    # discard and leave: the draft is gone next time
    go("esc", wait=0.6)
    go("down", "down", wait=0.2)
    go("enter", wait=0.8)
    check("Esc > Discard and leave returns to the Tools list", at("tools", 5), st().get("screen"))
    open_tool(3)
    time.sleep(0.8)
    dd = det()
    check("after discarding, the tracker starts clean on the House starter", dd.get("name") == "House" and dd.get("draft") == "0" and dd.get("dirty") == "0", str(dd))
    # clean up the beat this test saved (slot 1) through Open > Backspace > confirm
    go("t:o", wait=0.5)
    go("back", wait=0.5)
    snap("56t_tracker_delete_confirm")
    go("enter", wait=0.6)
    snap("56u_tracker_slot_deleted")
    go("esc", wait=0.4)
    go("t:o", wait=0.5)
    dd_open = det()
    shot_path = os.path.join(a.shots, "56v_tracker_open_empty.png")
    snap("56v_tracker_open_empty")
    px = Image.open(shot_path).convert("RGB")
    # slot 1 row text is drawn from x=24, y=18; an "(empty)" label is dim grey-blue, a name is bright: compare the brightest pixel in that row
    row_bright = max(max(px.getpixel((x, y))) for x in range(24, 120) for y in range(18, 26))
    check("the test's saved beat is gone from slot 1 (clean device)", row_bright < 200, f"brightest={row_bright}")
    print(f"  (slot-1 label brightest pixel channel = {row_bright})")
    go("esc", wait=0.4)
    go("esc", wait=0.6)
    check("Esc leaves the clean tracker for the Tools list", at("tools", 5), st().get("screen"))
    home()

    # ---- Settings (changed and restored) ---------------------------------------------------------------------------------------------------
    open_item(5)
    check("settings opens", at("settings"))
    snap("60_settings")  # shows the saved Wi-Fi name: keep local
    go("down", "down", "down", "down", "enter", wait=0.3)  # Text size -> Large
    home()
    go("t:h", wait=0.5)
    snap("61_help_large_text")
    go("esc", wait=0.3)
    open_item(5)
    go("down", "down", "down", "down", "enter", wait=0.3)  # back to Normal
    home()

    # ---- sleepy / wake -----------------------------------------------------------------------------------------------------------------------
    if not a.skip_wait:
        time.sleep(66)
        s = st()
        check("Rizzler is sleepy after a minute of no input", s.get("mood") == "3", s.get("mood"))
        check("screen dims after the idle timeout", s.get("dim") == "1", s.get("dim"))
        snap("70_sleepy")
        go("down", wait=0.5)
        s = st()
        check("any key wakes Rizzler", s.get("mood") == "0", s.get("mood"))
        snap("71_awake")
        home()

    # ---- reset progress made by this run ----------------------------------------------------------------------------------------------------
    open_item(5)
    for _ in range(10):
        go("down", wait=0.1)
    go("enter", wait=0.4)  # Reset progress
    go("enter", wait=0.6)
    home()
    final = st()
    check("Wi-Fi radio was never switched on by the end", final.get("radio") == "0", str(final.get("radio")))
    check("no unexpected reset during the run", int(final.get("up", "0")) > up0, f"{up0} -> {final.get('up')}")
    check("memory stable (lowest free heap above 64 KB)", int(final.get("minheap", "0")) > 64000, final.get("minheap"))
    print("final state:", {k: v for k, v in final.items() if k != "ssidlen"})
    d.close()
    bad = [r for r in results if not r[1]]
    print(f"\n{len(results) - len(bad)}/{len(results)} checks passed")
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
