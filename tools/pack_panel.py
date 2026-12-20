#!/usr/bin/env python3
"""Packs the files of the web pages for the image of the screen: each one is compressed with gzip (level 9, no time stamp, so the same input always gives the same bytes).

The build calls it at configure time (main/CMakeLists.txt): `pack_panel.py <out-dir> <file>...` writes <out-dir>/<file name>.gz for each file. The web server sends them as they are with
`Content-Encoding: gzip`. `--check` packs the files of panel/ into a temporary place and fails when one does not unpack to its original or the bytes change from one run to the next.

Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
"""
from __future__ import annotations

import gzip
import sys
from pathlib import Path


def pack(data: bytes) -> bytes:
    """The data as gzip, the same bytes every time."""
    return gzip.compress(data, compresslevel=9, mtime=0)


def pack_files(out_dir: Path, files: list[Path]) -> list[Path]:
    out_dir.mkdir(parents=True, exist_ok=True)
    written = []
    for source in files:
        target = out_dir / (source.name + ".gz")
        packed = pack(source.read_bytes())
        # not rewritten when it is the same: the build does not see a new file for nothing
        if not target.is_file() or target.read_bytes() != packed:
            target.write_bytes(packed)
        written.append(target)
    return written


def check(panel: Path) -> list[str]:
    problems = []
    for name in ("index.html", "text.js", "labels.js", "app.js", "style.css"):
        data = (panel / name).read_bytes()
        first, second = pack(data), pack(data)
        if first != second:
            problems.append(f"{name} does not pack to the same bytes twice")
        if gzip.decompress(first) != data:
            problems.append(f"{name} does not unpack to what it was")
    return problems


def main(argv: list[str]) -> int:
    if len(argv) == 2 and argv[1] == "--check":
        problems = check(Path(__file__).resolve().parents[1] / "panel")
        for problem in problems:
            print("  " + problem)
        print("PACK_PANEL=" + ("FAIL" if problems else "PASS"))
        return 1 if problems else 0
    if len(argv) < 3:
        print("usage: pack_panel.py <out-dir> <file>... | --check", file=sys.stderr)
        return 2
    pack_files(Path(argv[1]), [Path(name) for name in argv[2:]])
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
