#!/usr/bin/env python3
"""Fix in the build of the screen the image of the ESP32-C6 it carries and may send (ARMOR-NODE-SOLAR-HMI).

Usage:  python tools/pin_radio_image.py <armor_solar_radio_c6.bin>
        python tools/pin_radio_image.py --check [<image>]

Reads the image built from solar_wifi/radio_c6 (build/armor_solar_radio_c6.bin), checks that it is an ESP-IDF image for the ESP32-C6 with a version inside, copies it to
solar_wifi/radio_c6/prebuilt/radio-c6-<version>.bin (the file the Wi-Fi build embeds, solar_wifi/CMakeLists.txt) and writes its size, SHA-256 and version to core/radio_image.hpp.
With --check it writes nothing and fails when core/radio_image.hpp and the embedded file do not agree (or, given an image, when the header does not hold that image).
"""
import hashlib
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HEADER = ROOT / "core" / "radio_image.hpp"
PREBUILT = ROOT / "solar_wifi" / "radio_c6" / "prebuilt"
CHIP_ESP32C6 = 0x000D
DESCRIPTION_MAGIC = 0xABCD5432
PINNED = re.compile(r'kImage\{"([0-9.]+)", ([0-9]+)u, "([0-9a-f]{64})", "([^"]+)"\}')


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


def file_name(version: str) -> str:
    return f"radio-c6-{version}.bin"


def header_text(version: str, size: int, sha256: str) -> str:
    return (
        "// ARMOR-NODE-SOLAR-HMI - the image of the ESP32-C6 that this build of the screen carries and may send (core/radio_update.hpp). Written by tools/pin_radio_image.py from the\n"
        "// image built from solar_wifi/radio_c6, copied to solar_wifi/radio_c6/prebuilt: do not edit it by hand.\n"
        "// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.\n"
        "#pragma once\n"
        '#include "radio_update.hpp"\n'
        "\n"
        "namespace armor::solarhmi::radio {\n"
        "\n"
        f'constexpr Pinned kImage{{"{version}", {size}u, "{sha256}", "{file_name(version)}"}};\n'
        "\n"
        "}  // namespace armor::solarhmi::radio\n"
    )


def check_embedded(root: Path = ROOT) -> list[str]:
    """The problems between core/radio_image.hpp and the file the Wi-Fi build embeds (empty when they agree)."""
    header = root / "core" / "radio_image.hpp"
    if not header.is_file():
        return ["core/radio_image.hpp is missing"]
    pinned = PINNED.search(header.read_text(encoding="utf-8"))
    if pinned is None:
        return ["core/radio_image.hpp does not name an image of the ESP32-C6"]
    version, size, sha256, name = pinned.group(1), int(pinned.group(2)), pinned.group(3), pinned.group(4)
    image = root / "solar_wifi" / "radio_c6" / "prebuilt" / name
    if not image.is_file():
        return [f"solar_wifi/radio_c6/prebuilt/{name} is missing"]
    data = image.read_bytes()
    try:
        found_version, found_sha = facts(data)
    except ValueError as error:
        return [f"solar_wifi/radio_c6/prebuilt/{name}: {error}"]
    problems = []
    if len(data) != size or found_sha != sha256:
        problems.append(f"solar_wifi/radio_c6/prebuilt/{name} is not the image core/radio_image.hpp names (size or SHA-256)")
    if found_version != version or name != file_name(version):
        problems.append(f"solar_wifi/radio_c6/prebuilt/{name} says version {found_version}, core/radio_image.hpp {version}")
    return problems


def main() -> int:
    arguments = [a for a in sys.argv[1:] if a != "--check"]
    check = "--check" in sys.argv
    if check and not arguments:
        problems = check_embedded()
        for problem in problems:
            print(f"PIN_RADIO=FAIL {problem}")
        if not problems:
            print("PIN_RADIO=PASS the embedded image is the one core/radio_image.hpp names")
        return 1 if problems else 0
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
    if check:
        current = HEADER.read_text(encoding="utf-8") if HEADER.is_file() else ""
        if current.replace("\r\n", "\n") != text:
            print("PIN_RADIO=FAIL core/radio_image.hpp does not hold this image")
            return 1
    else:
        PREBUILT.mkdir(parents=True, exist_ok=True)
        (PREBUILT / file_name(version)).write_bytes(data)
        HEADER.write_text(text, encoding="utf-8", newline="\r\n")
    print(f"PIN_RADIO=PASS version={version} size={len(data)} sha256={sha256}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
