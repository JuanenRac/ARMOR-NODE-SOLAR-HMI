#!/usr/bin/env python3
"""The web pages of the solar screen: every word in the eight languages, every word the program asks for exists, nothing is written as HTML and the scripts parse.

Usage:  python tests/check_panel.py
Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
"""
from __future__ import annotations

import re
import shutil
import subprocess
import sys
from pathlib import Path

PANEL = Path(__file__).resolve().parents[1] / "panel"
ROW = re.compile(r"^  (\w+): \[(.*)\],$")
QUOTED = re.compile(r"'((?:[^'\\]|\\.)*)'")


def main() -> int:
    text = (PANEL / "text.js").read_text(encoding="utf-8")
    app = (PANEL / "app.js").read_text(encoding="utf-8")
    problems = []
    keys = set()
    for line in text.splitlines():
        match = ROW.match(line)
        if not match:
            continue
        key, values = match.group(1), QUOTED.findall(match.group(2))
        if key in keys:
            problems.append(f"{key} is there twice")
        keys.add(key)
        if len(values) != 8 or not all(values):
            problems.append(f"{key} does not have its eight texts ({len(values)})")
    asked = set(re.findall(r"\bt\('(\w+)'\)", app))
    asked |= set(re.findall(r"PAGES = \[([^\]]*)\]", app)[0].replace("'", "").replace(" ", "").split(","))
    asked |= {"outside_network", "busy", "wrong_credentials", "too_many_attempts", "setup_required", "failed", "forbidden", "invalid", "too_large", "not_signed_in", "not_found",
              "edit_off", "refused", "would_lock_out", "not_saved", "password_refused", "nothing_to_install",
              "bad_signature", "no_signature", "other_program", "not_newer", "image_invalid", "too_big", "stalled", "cut", "no_slot", "ota_begin", "ota_write", "ota_boot", "installing", "restarting",
              "never", "not_verified", "on_probation", "grp_screen", "grp_solar", "confirm_required", "no_dump", "https_only",
              "help_summary", "help_batteries", "help_inverters", "help_files", "help_checker", "help_network", "help_config", "help_system", "help_update", "help_diagnostics",
              "radio_not_started", "radio_no_answer", "radio_match", "radio_patch", "radio_minor", "radio_major", "cpu_clock", "last_reset", "radio_differs", "reset_power_on", "reset_reset_pin", "reset_restart", "reset_crash", "reset_interrupt_watchdog", "reset_task_watchdog", "reset_watchdog", "reset_deep_sleep", "reset_low_supply", "reset_unknown",
              "radio_bad_hash", "radio_bad_size", "radio_bad_image", "radio_no_image", "radio_not_needed", "radio_begin", "radio_write", "radio_end", "radio_activate", "radio_step_reading",
              "radio_step_checking", "radio_step_done", "no_card", "not_available", "low_memory"}   # the error codes the board answers and the words asked by name
    # the words of the settings forms: [key, word, kind]
    asked |= set(re.findall(r"\['[\w.]+', '(\w+)'(?:, '\w+')?\](?=[,\]])", app.split("const addressFields", 1)[-1].split("// The bar of an install", 1)[0]))
    # the sign-in and passwordBox are the only places that make a password input, and both give it the eye
    if app.count("type: 'password',") != 2 or "view: eyeRow(input)" not in app:
        problems.append("a password input without the eye: use passwordBox")
    problems += [f"{key} is asked for and has no text" for key in sorted(asked - keys)]
    # the help covers every page: a page added without its help topic and its text fails here
    pages = re.findall(r"PAGES = \[([^\]]*)\]", app)[0].replace("'", "").replace(" ", "").split(",")
    topics = re.findall(r"HELP_TOPICS = \[([^\]]*)\]", app)[0].replace("'", "").replace(" ", "").split(",")
    problems += [f"the page {page} has no help topic" for page in pages if page not in ("help", "about") and page not in topics]
    problems += [f"the help topic {topic} has no text help_{topic}" for topic in topics if f"help_{topic}" not in keys]
    # and says what the screen does now: each help names what its page has (in English, the first text of the row)
    english = {match.group(1): QUOTED.findall(match.group(2))[0] for match in map(ROW.match, text.splitlines()) if match}
    must = {"help_files": ("exFAT", "never in a loop"), "help_update": ("ota_0", "ota_1", "404", "grey", "ESP32-C6", "RADIO"), "help_batteries": ("1-5", "MOS", "STM32F107", "deduced"),
            "help_inverters": ("calculated", "--", "Hz"), "help_summary": ("ESP32-C6", "--"),
            "help_labels": ("ZIJIANG", "150 x 100", "50 x 50", "100 %", "ARMOR-BAT:")}
    problems += [f"help {key} does not say {word}" for key, words in must.items() for word in words if word not in english.get(key, "")]
    if "innerHTML" in app or "insertAdjacentHTML" in app:
        problems.append("app.js writes HTML: use textContent")
    # the password of the sign-in has an eye: it starts hidden, shows what was typed and hides it again
    if "eyeRow(password)" not in app or "input.type = shown ? 'text' : 'password'" not in app:
        problems.append("the password field of the sign-in has no eye")
    problems += [f"{key} has no text" for key in ("show_password", "hide_password") if key not in keys]
    # the page loads one script and needs the words in it: without them app.js stops at its first word and the browser shows an empty page.
    # The build joins text.js and labels.js in front of app.js (main/CMakeLists.txt); index.html is the shared file and loads app.js alone.
    build = (PANEL.parent / "main" / "CMakeLists.txt").read_text(encoding="utf-8")
    if 'file(WRITE "${SOLAR_PANEL_APP}" "${SOLAR_PANEL_TEXT}\n${SOLAR_PANEL_LABELS}\n${SOLAR_PANEL_CODE}")' not in build or '"${SOLAR_PANEL_APP}" "${CMAKE_CURRENT_LIST_DIR}/../panel/text.js"' not in build:
        problems.append("main/CMakeLists.txt does not pack text.js and labels.js in front of app.js")
    # the four files are carried packed with gzip and sent with their encoding: one without the other and the browser shows noise or nothing
    wanted = ("index.html.gz", "app.js.gz", "text.js.gz", "style.css.gz")
    if "EMBED_FILES" not in build or "EMBED_TXTFILES" in build or not all(f"/{name}" in build for name in wanted):
        problems.append("main/CMakeLists.txt does not embed the four packed files (EMBED_FILES, .gz)")
    server = (PANEL.parent / "main" / "web_panel.cpp").read_text(encoding="utf-8")
    if 'httpd_resp_set_hdr(request, "Content-Encoding", "gzip")' not in server or "_gz_start" not in server or "file.end - file.begin - 1" in server:
        problems.append("main/web_panel.cpp does not send the packed files with Content-Encoding: gzip")
    done = subprocess.run([sys.executable, str(PANEL.parent / "tools" / "pack_panel.py"), "--check"], capture_output=True, text=True)
    if done.returncode != 0:
        problems.append("tools/pack_panel.py --check failed: " + done.stdout.strip()[:300])
    loaded = re.findall(r'<script src="([^"]+)"', (PANEL / "index.html").read_text(encoding="utf-8"))
    if loaded != ["app.js"]:
        problems.append(f"index.html should load app.js alone, it loads {loaded}")
    # sign-out and the language are only in the foot of the side bar: a narrow screen keeps them
    narrow = re.search(r"@media \(max-width: 800px\) \{(.*?)\n\}", (PANEL / "style.css").read_text(encoding="utf-8"), re.S)
    if narrow is None or re.search(r"\.side-foot[^{}]*\{[^{}]*display: none", narrow.group(1)):
        problems.append("style.css hides the foot of the side bar (sign-out, language) on a narrow screen")
    node = shutil.which("node")
    if node:
        for name in ("text.js", "labels.js", "app.js"):
            done = subprocess.run([node, "--check", str(PANEL / name)], capture_output=True, text=True)
            if done.returncode != 0:
                problems.append(f"{name} does not parse: {done.stderr.strip()[:300]}")
    if node:
        done = subprocess.run([node, str(PANEL.parent / "tests" / "test_chart_turn.js")], capture_output=True, text=True, timeout=60)
        if done.returncode != 0:
            problems.append("the charts take a stale answer: " + (done.stdout + done.stderr).strip()[:300])
    if problems:
        print("PANEL=FAIL")
        for problem in problems:
            print("  " + problem)
        return 1
    print(f"PANEL=PASS {len(keys)} words in 8 languages" + ("" if node else " (no node: the scripts were not parsed)"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
