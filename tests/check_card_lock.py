#!/usr/bin/env python3
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
"""The calls the screen makes on the microSD card wait for it a short time only: a download from the web page keeps the card for as long as it lasts."""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SCREEN = {"main/sd_tools.cpp": ("std::string export_to_card(", "std::string list_exports(", "std::string read_export(", "std::string list_entries(", "bool installable(", "std::string list_images("),
          "main/fw_files.cpp": ("fw::Listing list(", "bool record(")}


def problems() -> list:
    found = []
    for name, signatures in SCREEN.items():
        text = (ROOT / name).read_text(encoding="utf-8")
        for signature in signatures:
            start = text.find(signature)
            body = text[start:text.find("\n}\n", start)] if start >= 0 else ""
            if "sd::lock_soon()" not in body or "sd::lock()" in body:
                found.append(f"{name}: {signature} must wait for the card with sd::lock_soon()")
    return found


def main() -> int:
    found = problems()
    for problem in found:
        print("CARD_LOCK=FAIL " + problem)
    if not found:
        print("CARD_LOCK=PASS")
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
