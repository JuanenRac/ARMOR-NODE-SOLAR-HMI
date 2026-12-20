#!/usr/bin/env python3
"""The battery labels of the web pages (panel/labels.js): runs tests/test_labels.js with node, which checks the code of the QR against the vectors core/battery_code.hpp is tested with,
the QR encoder and the sheets. Without node the check says so and passes, as tests/check_panel.py does.

Usage:  python tests/check_labels.py
Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
"""
from __future__ import annotations

import shutil
import subprocess
import sys
from pathlib import Path

TESTS = Path(__file__).resolve().parent


def main() -> int:
    node = shutil.which("node")
    if node is None:
        print("LABELS=SKIP node was not found: panel/labels.js was not run")
        return 0
    done = subprocess.run([node, str(TESTS / "test_labels.js")], capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=300, check=False)
    print(done.stdout.strip())
    if done.returncode != 0:
        print(done.stderr.strip()[:2000])
        print("LABELS=FAIL")
        return 1
    print("LABELS=PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
