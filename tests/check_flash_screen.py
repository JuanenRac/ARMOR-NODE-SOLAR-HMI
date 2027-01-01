#!/usr/bin/env python3
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
"""tools/flash_screen.py with a made-up esptool and gh: writing the application alone erases the record of the slot that starts, at the place the partition table gives it."""
import contextlib
import io
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
sys.dont_write_bytecode = True
import flash_screen  # noqa: E402


def calls(complete: bool) -> list:
    made = []

    def fake_run(command, check=True):
        if command[0] == "gh" and command[2] == "download":
            folder = Path(command[command.index("-D") + 1])
            for suffix in ("-app.bin", "-complete.bin"):
                (folder / ("solar-hmi" + suffix)).write_bytes(b"x")
        elif "esptool" in command:
            made.append(command[command.index("--after") + 2:])
        return "123"

    flash_screen.run = fake_run
    flash_screen.chip_revision = lambda port: 1
    sys.argv = ["flash_screen.py", "--port", "COM0"] + (["--complete"] if complete else [])
    with contextlib.redirect_stdout(io.StringIO()):
        flash_screen.main()
    return made


def main() -> int:
    table = [[cell.strip() for cell in line.split(",")] for line in (ROOT / "partitions.csv").read_text(encoding="utf-8").splitlines() if not line.startswith("#")]
    otadata = next(row for row in table if row[0] == "otadata")
    found = []
    app = calls(False)
    if [words[0] for words in app] != ["erase-region", "write-flash"] or app[0][1:] != [otadata[3], otadata[4]] or app[1][1] != "0x20000":
        found.append("the application alone: otadata is erased at its place, then the first slot is written, not " + repr(app))
    complete = calls(True)
    if [words[0] for words in complete] != ["write-flash"] or complete[0][1] != "0x0":
        found.append("the complete image is written alone, not " + repr(complete))
    for problem in found:
        print("FLASH_SCREEN=FAIL " + problem)
    if not found:
        print("FLASH_SCREEN=PASS")
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
