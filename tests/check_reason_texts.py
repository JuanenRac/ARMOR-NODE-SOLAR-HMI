#!/usr/bin/env python3
"""Every reason an update can fail with has words, on the screen (core/screen_text.hpp) and in the web page (panel/text.js); and no source file holds a NUL byte.
Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
"""
from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REASONS = ("other_program", "image_invalid", "ota_begin", "ota_boot", "ota_write", "no_slot", "too_big", "no_signature", "hash_differs", "bad_signature", "not_newer", "not_an_image",
           "no_memory", "stalled", "busy", "low_memory", "no_answer", "no_connect", "redirect_refused", "hash_missing", "no_published_hash")
LANGUAGES = ("en", "es", "de", "fr", "it", "ja", "zh", "pt")
SOURCES = ("core", "main", "panel", "solar_wifi", "simulator")


def problems() -> list:
    found = []
    screen = (ROOT / "core/screen_text.hpp").read_text(encoding="utf-8")
    web = (ROOT / "panel/text.js").read_text(encoding="utf-8")
    for code in REASONS:
        if f'{{"reason_{code}",' not in screen:
            found.append(f"the screen has no words for {code}")
        if f"\n  {code}: [" not in web:
            found.append(f"the web page has no words for {code}")
    # two functions never share a name, and the help names a page as its button does
    rows = {}
    for line in screen.splitlines():
        if line.startswith('    {"'):
            cells = re.findall(r'"((?:[^"\\]|\\.)*)"', line)
            if len(cells) == 9:
                rows[cells[0]] = cells[1:]
    help_network = next(line for line in web.splitlines() if line.startswith("  help_network: ["))
    told = re.findall(r"'((?:[^'\\]|\\.)*)'", help_network)
    for column, language in enumerate(LANGUAGES):
        rescue = rows["rescue_net"][column].lower()
        for other in ("wifi2_name", "wifi_on_backup", "wifi_use_backup", "wifi_no_backup"):
            if rescue in rows[other][column].lower():
                found.append(f"{language}: the rescue network and the backup network share a name ({other})")
        if rows["about_button"][column] not in told[column]:
            found.append(f"{language}: the help of the network does not name the page as its button does")
    for folder in SOURCES:
        for path in sorted((ROOT / folder).rglob("*")):
            if path.suffix in (".c", ".h", ".cpp", ".hpp", ".js") and b"\0" in path.read_bytes():
                found.append(f"a NUL byte in {path.relative_to(ROOT).as_posix()}")
    return found


def main() -> int:
    found = problems()
    for problem in found:
        print("REASON_TEXTS=FAIL " + problem)
    if not found:
        print("REASON_TEXTS=PASS")
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
