#!/usr/bin/env python3
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
"""What installs an image from the microSD card, or writes on it, from the screen asks for the PIN session: on the page that draws the button and again where the action is done."""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
# file, start of the block, its end, and what the block has to ask
GATES = (("main/ui.cpp", "void on_card_install(", "\n}\n", "may_set_up()"),
         ("main/ui.cpp", "void on_firmware_record(", "\n}\n", "may_set_up()"),
         ("main/ui.cpp", "if (g_fw_installable", "{\n", "may_set_up()"),
         ("main/app_main.cpp", "actions.card_install = ", "};\n", "screen_may_set_up()"),
         ("main/app_main.cpp", "actions.fw_record = ", "};\n", "screen_may_set_up()"))


def problems() -> list:
    found = []
    for name, start, end, asks in GATES:
        text = (ROOT / name).read_text(encoding="utf-8")
        at = text.find(start)
        stop = text.find(end, at) if at >= 0 else -1
        if stop < 0 or asks not in text[at:stop]:
            found.append(f"{name}: {start.strip()} must ask {asks}")
    return found


def main() -> int:
    found = problems()
    for problem in found:
        print("INSTALL_PIN=FAIL " + problem)
    if not found:
        print("INSTALL_PIN=PASS")
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
