#!/usr/bin/env python3
"""The release files of the screen, from made-up images and a stand-in signer (ARMOR-NODE-SOLAR-HMI). Skipped without ARMOR-COMMON next to this repository.

Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
"""
import struct
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
if not (ROOT.parent / "ARMOR-COMMON" / "tools" / "release_firmware.py").is_file():
    print("RELEASE_SCREEN_TEST=SKIP no ARMOR-COMMON next to this repository")
    sys.exit(0)
sys.path.insert(0, str(ROOT / "tools"))
import release_screen  # noqa: E402


def image(project: str, version: str) -> bytes:
    head = bytearray(32)
    head[0] = 0xE9
    description = struct.pack("<II8x32s32s", 0xABCD5432, 0, version.encode(), project.encode())
    return bytes(head) + description + bytes(256)


def signer(arguments):
    return "k" * 64 if arguments[0] == "--public" else "ab" * 64


with tempfile.TemporaryDirectory() as temporary:
    base = Path(temporary)
    stem = "armor-solar-hmi-1.2.3-rev1-newpanel-wifi"
    (base / "in").mkdir()
    (base / "in" / f"{stem}-app.bin").write_bytes(image("armor_solar_hmi", "1.2.3"))
    (base / "in" / f"{stem}-complete.bin").write_bytes(b"x" * 100)
    names = {p.name for p in release_screen.build(base / "in", base / "out", "1.2.3", signer, "k" * 64)}
    asset = "armor_solar_hmi-jc1060-rev1-newpanel-wifi.bin"
    assert {asset, asset + ".sha256", asset + ".sig2", f"{stem}-complete.bin", f"{stem}-complete.bin.sha256", "NOTICE.md"} == names, names
    for bad_key, version in (("z" * 64, "1.2.3"), ("k" * 64, "9.9.9")):
        try:
            release_screen.build(base / "in", base / f"no-{version}-{bad_key[0]}", version, signer, bad_key)
        except release_screen.shared.ReleaseError:
            continue
        raise AssertionError("a wrong key or a missing version was accepted")
print("RELEASE_SCREEN_TEST=PASS")
