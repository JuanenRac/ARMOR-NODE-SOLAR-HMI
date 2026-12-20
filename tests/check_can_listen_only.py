#!/usr/bin/env python3
# ARMOR-NODE-SOLAR-HMI - the CAN checker sends no frame. Reads the driver (nothing is built) and fails when the controller of the checker could drive the bus of a battery:
#   - it is started in listen-only mode; the normal mode (which acknowledges the frames it hears, a dominant bit on the bus) only when the setting can.ack, off by default, asks for it;
#   - its transmit queue has zero frames;
#   - nothing in the program sends a frame with the CAN driver.
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PORT = ROOT / "main" / "tester_port.cpp"


def code_of(text: str) -> str:
    """The source without comments, so that a word in a comment proves nothing."""
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def main() -> int:
    failures: list[str] = []
    code = code_of(PORT.read_text(encoding="utf-8"))
    if "TWAI_MODE_LISTEN_ONLY" not in code:
        failures.append("main/tester_port.cpp does not start the controller in listen-only mode")
    if "TWAI_MODE_NO_ACK" in code:
        failures.append("main/tester_port.cpp uses TWAI_MODE_NO_ACK")
    if code.count("TWAI_MODE_NORMAL") != code.count("confirm_ ? TWAI_MODE_NORMAL : TWAI_MODE_LISTEN_ONLY"):
        failures.append("main/tester_port.cpp uses the normal mode other than as the choice of can.ack")
    if not re.search(r"bool\s+opened_[^;]*confirm_\s*=\s*false\s*;", code) or not re.search(
            r"bool\s+can_ack\s*=\s*false\s*;", code_of((ROOT / "core" / "panel_config.hpp").read_text(encoding="utf-8"))):
        failures.append("can.ack is not off by default")
    if not re.search(r"tx_queue_len\s*=\s*0\s*;", code):
        failures.append("main/tester_port.cpp does not set the transmit queue to zero frames")
    for source in sorted((ROOT / "main").glob("*.cpp")) + sorted((ROOT / "core").glob("*.hpp")):
        if re.search(r"\btwai_transmit\w*\s*\(", code_of(source.read_text(encoding="utf-8", errors="replace"))):
            failures.append(f"{source.relative_to(ROOT).as_posix()} sends a frame with the CAN driver")
    for failure in failures:
        print("FAIL:", failure)
    print("CAN_LISTEN_ONLY=" + ("FAIL" if failures else "PASS"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
