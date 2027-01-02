#!/usr/bin/env python3
"""The files of core/, main/ and panel/ that come from the shared firmware base of ARMOR-COMMON are still the same as their source (until this repository is one of the nodes that
`sync_firmware_base.py` writes, this check is what stops the two from drifting apart).

Needs ARMOR-COMMON next to this repository; without it the check is skipped, unless ARMOR_REQUIRE_SIBLINGS says that a skip is a failure.
Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
"""
from __future__ import annotations

import os
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BASE = ROOT.parent / "ARMOR-COMMON" / "firmware_base"
SHARED = ("core/json.hpp", "core/hmac_sha256.hpp", "core/secret_seal.hpp", "core/fw_trust.hpp", "core/ed25519_verify.hpp", "core/semver.hpp", "core/auth.hpp", "core/admin_sources.hpp",
          "core/slot_trust.hpp", "main/tls_cert.cpp", "main/tls_cert.hpp", "main/emblem.cpp", "main/emblem.hpp", "panel/index.html", "panel/style.css")
# the readers of the solar node that the battery and inverter checker uses as they are (core/tester_drivers.hpp): the same files as ARMOR-NODE-SOLAR/core, byte for byte
NODE = ROOT.parent / "ARMOR-NODE-SOLAR" / "core"
NODE_COPIES = ("pylontech.hpp", "battery_info.hpp", "voltronic.hpp", "voltronic_pi18.hpp", "equipment_driver.hpp", "driver_bms.hpp", "driver_modbus.hpp", "modbus_table.hpp",
               "driver_pylontech_rs485.hpp", "driver_vedirect.hpp", "ant_bms.hpp", "reply_book.hpp", "bms_fault_names.hpp")
NAMES = {"@PROJECT@": "ARMOR-NODE-SOLAR-HMI", "@project-@": "armor-solar-hmi", "@project_@": "armor_solar_hmi", "@kind@": "solar-hmi"}


def base_copies() -> int:
    if not BASE.is_dir():
        if os.environ.get("ARMOR_REQUIRE_SIBLINGS", "") not in ("", "0"):
            print("SHARED_FILES=FAIL ARMOR-COMMON is not next to this repository", file=sys.stderr)
            return 1
        print("SHARED_FILES=SKIPPED ARMOR-COMMON is not next to this repository")
        return 0
    changed = []
    for name in SHARED:
        source = (BASE / name).read_text(encoding="utf-8")
        for mark, value in NAMES.items():
            source = source.replace(mark, value)
        if (ROOT / name).read_text(encoding="utf-8") != source:
            changed.append(name)
    if changed:
        print(f"SHARED_FILES=FAIL differs from ARMOR-COMMON/firmware_base: {', '.join(changed)}", file=sys.stderr)
        return 1
    print(f"SHARED_FILES=PASS {len(SHARED)} files")
    return 0


def node_copies() -> int:
    # Compared whenever the solar node is next to this repository; the workflow (from the template of ARMOR-COMMON) fetches it, so there a skip is a failure.
    if not NODE.is_dir():
        if os.environ.get("ARMOR_REQUIRE_SIBLINGS", "") not in ("", "0"):
            print("NODE_COPIES=FAIL ARMOR-NODE-SOLAR is not next to this repository", file=sys.stderr)
            return 1
        print("NODE_COPIES=SKIPPED ARMOR-NODE-SOLAR is not next to this repository")
        return 0
    changed = [name for name in NODE_COPIES if (ROOT / "core" / name).read_text(encoding="utf-8") != (NODE / name).read_text(encoding="utf-8")]
    if changed:
        print(f"NODE_COPIES=FAIL differs from ARMOR-NODE-SOLAR/core: {', '.join(changed)}", file=sys.stderr)
        return 1
    print(f"NODE_COPIES=PASS {len(NODE_COPIES)} files")
    return 0


def main() -> int:
    return max(base_copies(), node_copies())


if __name__ == "__main__":
    raise SystemExit(main())
