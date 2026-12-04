#!/usr/bin/env python3
"""The web pages of the solar screen: every word in the eight languages, every word the program asks for exists, nothing is written as HTML and the scripts parse.

Usage:  python tests/check_panel.py
Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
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
              "edit_off", "refused", "would_lock_out", "not_saved", "password_refused", "nothing_to_install"}   # the error codes the board answers
    # the words of the settings forms: [key, word, kind]
    asked |= set(re.findall(r"\['[\w.]+', '(\w+)'(?:, '\w+')?\](?=[,\]])", app.split("const addressFields", 1)[-1].split("// The bar of an install", 1)[0]))
    # the sign-in and passwordBox are the only places that make a password input, and both give it the eye
    if app.count("type: 'password',") != 2 or "view: eyeRow(input)" not in app:
        problems.append("a password input without the eye: use passwordBox")
    problems += [f"{key} is asked for and has no text" for key in sorted(asked - keys)]
    if "innerHTML" in app or "insertAdjacentHTML" in app:
        problems.append("app.js writes HTML: use textContent")
    # the password of the sign-in has an eye: it starts hidden, shows what was typed and hides it again
    if "eyeRow(password)" not in app or "input.type = shown ? 'text' : 'password'" not in app:
        problems.append("the password field of the sign-in has no eye")
    problems += [f"{key} has no text" for key in ("show_password", "hide_password") if key not in keys]
    # the page must load every script it needs, the words first: without them app.js stops at its first word and the browser shows an empty page
    loaded = re.findall(r'<script src="([^"]+)"', (PANEL / "index.html").read_text(encoding="utf-8"))
    problems += [f"index.html does not load {file.name}" for file in sorted(PANEL.glob("*.js")) if file.name not in loaded]
    if "text.js" in loaded and "app.js" in loaded and loaded.index("text.js") > loaded.index("app.js"):
        problems.append("index.html loads app.js before text.js")
    node = shutil.which("node")
    if node:
        for name in ("text.js", "app.js"):
            done = subprocess.run([node, "--check", str(PANEL / name)], capture_output=True, text=True)
            if done.returncode != 0:
                problems.append(f"{name} does not parse: {done.stderr.strip()[:300]}")
    if problems:
        print("PANEL=FAIL")
        for problem in problems:
            print("  " + problem)
        return 1
    print(f"PANEL=PASS {len(keys)} words in 8 languages" + ("" if node else " (no node: the scripts were not parsed)"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
