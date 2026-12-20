#!/usr/bin/env python3
"""Makes the folder of an update of the radio chip (ESP32-C6) for the microSD card of the screen (ARMOR-NODE-SOLAR-HMI).

Usage:  python tools/make_radio_card.py manifest <image.bin>
        python tools/make_radio_card.py card <image.bin> <signature-file> <folder>

`manifest` prints the text that the maintainer signs with the private key of the A.R.M.O.R. firmware releases (the same manifest a release signs: project, board, version and SHA-256).
The key never goes through this tool. `card` takes the 128 hexadecimal digits of that signature and writes, in <folder>, a copy of the image and `radio-c6.json`, the card that the
screen reads from /armor-radio on the card. The screen verifies the signature again, and offers the update only when the version is newer than the one the C6 runs.
Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
"""
import hashlib
import json
import re
import shutil
import sys
from pathlib import Path

PROJECT = "armor-solar-radio-c6"
BOARD = "esp32c6"
DESCRIPTION_AT = 24 + 8
VERSION_AT = DESCRIPTION_AT + 16
MAGIC = 0xABCD5432


def facts(image: Path):
    data = image.read_bytes()
    if len(data) < VERSION_AT + 32 or data[0] != 0xE9 or int.from_bytes(data[12:14], "little") != 0x000D:
        raise SystemExit("not an image for the ESP32-C6")
    if int.from_bytes(data[DESCRIPTION_AT:DESCRIPTION_AT + 4], "little") != MAGIC:
        raise SystemExit("the image has no description with its version")
    version = data[VERSION_AT:VERSION_AT + 32].split(b"\0")[0].decode("ascii")
    if not re.fullmatch(r"v?\d+\.\d+\.\d+(\.\d+)?", version):
        raise SystemExit(f"the version inside the image is not a version: {version!r}")
    return data, version.lstrip("v"), hashlib.sha256(data).hexdigest()


def manifest(version: str, sha256: str) -> str:
    return f"armor-fw/1|{PROJECT}|{BOARD}|{version}|{sha256}"


def main(argv) -> int:
    if len(argv) == 3 and argv[1] == "manifest":
        _, version, sha = facts(Path(argv[2]))
        print(manifest(version, sha))
        return 0
    if len(argv) == 5 and argv[1] == "card":
        image = Path(argv[2])
        data, version, sha = facts(image)
        signature = Path(argv[3]).read_text(encoding="ascii").strip()
        if not re.fullmatch(r"[0-9a-fA-F]{128}", signature):
            raise SystemExit("the signature file must hold 128 hexadecimal digits")
        folder = Path(argv[4])
        folder.mkdir(parents=True, exist_ok=True)
        name = f"radio-c6-{version}.bin"
        shutil.copyfile(image, folder / name)
        card = {"project": PROJECT, "board": BOARD, "version": version, "sha256": sha, "size": len(data), "file": name, "signature": signature.lower()}
        (folder / "radio-c6.json").write_text(json.dumps(card, indent=2) + "\n", encoding="ascii")
        print(f"CARD=WRITTEN {folder} ({name}, version {version})")
        return 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv))
