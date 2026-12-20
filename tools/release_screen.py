#!/usr/bin/env python3
"""ARMOR-NODE-SOLAR-HMI - the files of a release of the screen, from the images a firmware build made. Run on the release computer.

    python tools/release_screen.py DOWNLOADED_DIR OUT_DIR [--signer "node ../ARMOR-COMMON/tools/firmware_sign.mjs"]

DOWNLOADED_DIR holds the artifacts of the firmware workflow (any depth): armor-solar-hmi-<version>-<name>-app.bin and -complete.bin. For each build found it writes
armor_solar_hmi-jc1060-<name>.bin (what the screen downloads) with its .sha256 and its .sig2 (the signature of `armor-fw/1|armor_solar_hmi|jc1060-<name>|<version>|<sha256>`),
the complete image for the cable with its .sha256, and NOTICE.md. The signer and the checks are the ones of ARMOR-COMMON's tools/release_firmware.py; the key is never read here
and nothing is published.
Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
"""
from __future__ import annotations

import argparse
import json
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT.parent / "ARMOR-COMMON" / "tools"))
import release_firmware as shared  # noqa: E402

PROJECT = "armor_solar_hmi"
BUILDS = ("rev1-newpanel", "rev3-newpanel", "rev1-oldpanel", "rev1-newpanel-wifi", "rev3-newpanel-wifi")


def build(downloaded: Path, out: Path, version: str, signer, trusted_key: str) -> list[Path]:
    if signer(["--public"]).strip() != trusted_key:
        raise shared.ReleaseError("the signing key is not the one the screen trusts (core/fw_trust.hpp)")
    out.mkdir(parents=True, exist_ok=False)
    written: list[Path] = []

    def put(source: Path, name: str) -> str:
        shutil.copyfile(source, out / name)
        digest = shared.sha256_of(out / name)
        (out / (name + ".sha256")).write_text(f"{digest}  {name}\n", encoding="ascii", newline="\n")
        written.extend([out / name, out / (name + ".sha256")])
        return digest

    for name in BUILDS:
        found = sorted(downloaded.rglob(f"armor-solar-hmi-{version}-{name}-app.bin"))
        complete = sorted(downloaded.rglob(f"armor-solar-hmi-{version}-{name}-complete.bin"))
        if not found and not complete:
            continue
        if len(found) != 1 or len(complete) != 1:
            raise shared.ReleaseError(f"{name}: one application image and one complete image are needed")
        project, built = shared.describe_image(found[0])
        if (project, built) != (PROJECT, version):
            raise shared.ReleaseError(f"{name}: the image says it is {project} {built}, not {PROJECT} {version}")
        asset = f"{PROJECT}-jc1060-{name}.bin"
        digest = put(found[0], asset)
        signature = shared.check_signature_text(signer(["--manifest", PROJECT, f"jc1060-{name}", version, digest]), "the manifest")
        (out / (asset + ".sig2")).write_text(signature + "\n", encoding="ascii", newline="\n")
        written.append(out / (asset + ".sig2"))
        put(complete[0], complete[0].name)
    if not written:
        raise shared.ReleaseError(f"no image of version {version} in {downloaded}")
    shutil.copyfile(ROOT / "solar_wifi" / "NOTICE.md", out / "NOTICE.md")
    written.append(out / "NOTICE.md")
    return written


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("downloaded", type=Path)
    parser.add_argument("out", type=Path, help="a folder that does not exist yet")
    parser.add_argument("--signer", help="the command that signs (default: node ARMOR-COMMON/tools/firmware_sign.mjs)")
    args = parser.parse_args(argv)
    version = json.loads((ROOT / "armor.project.json").read_text(encoding="utf-8"))["version"]
    trusted = shared.public_key_in_firmware((ROOT / "core" / "fw_trust.hpp").read_text(encoding="utf-8"))
    try:
        files = build(args.downloaded, args.out, version, shared.make_signer(args.signer), trusted)
    except (shared.ReleaseError, OSError) as error:
        print(f"RELEASE_SCREEN=FAIL {error}", file=sys.stderr)
        return 1
    print(f"RELEASE_SCREEN=PASS {version}: {len(files)} files in {args.out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
