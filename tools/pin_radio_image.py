#!/usr/bin/env python3
"""Fix in the build of the screen the image of the ESP32-C6 it may send (ARMOR-NODE-SOLAR-HMI).

Usage:  python tools/pin_radio_image.py <armor_solar_radio_c6.bin> [--check]

Reads the image built from solar_wifi/radio_c6 (build/armor_solar_radio_c6.bin), checks that it is an ESP-IDF image for the ESP32-C6 with a version inside, and writes its size,
SHA-256 and version to core/radio_image.hpp. The screen sends to the C6 only a file of the microSD card with exactly those bytes (core/radio_update.hpp). With --check it writes
nothing and fails when core/radio_image.hpp does not already hold that image.
"""
import hashlib
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HEADER = ROOT / "core" / "radio_image.hpp"
CHIP_ESP32C6 = 0x000D
DESCRIPTION_MAGIC = 0xABCD5432


def facts(data: bytes) -> tuple[str, str]:
    if len(data) < 80 or data[0] != 0xE9:
        raise ValueError("not an ESP-IDF image")
    if struct.unpack_from("<H", data, 12)[0] != CHIP_ESP32C6:
        raise ValueError("not an image for the ESP32-C6")
    if struct.unpack_from("<I", data, 32)[0] != DESCRIPTION_MAGIC:
        raise ValueError("the image has no description")
    version = data[48:80].split(b"\0", 1)[0].decode("ascii")
    if not version:
        raise ValueError("the image has no version")
    return version, hashlib.sha256(data).hexdigest()


def header_text(version: str, size: int, sha256: str) -> str:
    file = f"radio-c6-{version}.bin"
    return (
        "// ARMOR-NODE-SOLAR-HMI - the image of the ESP32-C6 that this build of the screen may send (core/radio_update.hpp). Written by tools/pin_radio_image.py from the image built\n"
        "// from solar_wifi/radio_c6: do not edit it by hand.\n"
        "// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.\n"
        "#pragma once\n"
        '#include "radio_update.hpp"\n'
        "\n"
        "namespace armor::solarhmi::radio {\n"
        "\n"
        f'constexpr Pinned kImage{{"{version}", {size}u, "{sha256}", "{file}"}};\n'
        "\n"
        "}  // namespace armor::solarhmi::radio\n"
    )


def main() -> int:
    arguments = [a for a in sys.argv[1:] if a != "--check"]
    if len(arguments) != 1:
        print(__doc__)
        return 2
    data = Path(arguments[0]).read_bytes()
    try:
        version, sha256 = facts(data)
    except ValueError as error:
        print(f"PIN_RADIO=FAIL {error}")
        return 1
    text = header_text(version, len(data), sha256)
    if "--check" in sys.argv:
        current = HEADER.read_text(encoding="utf-8") if HEADER.is_file() else ""
        if current.replace("\r\n", "\n") != text:
            print("PIN_RADIO=FAIL core/radio_image.hpp does not hold this image")
            return 1
    else:
        HEADER.write_text(text, encoding="utf-8", newline="\r\n")
    print(f"PIN_RADIO=PASS version={version} size={len(data)} sha256={sha256}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
