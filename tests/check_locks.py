#!/usr/bin/env python3
"""The locks of the downloaded components are kept in the repository and agree with the manifests that ask for them.

Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LOCKS = {"dependencies.lock": ["main/idf_component.yml"],
         "dependencies.lock.wifi": ["main/idf_component.yml", "solar_wifi/idf_component.yml"],
         "solar_wifi/radio_c6/dependencies.lock": ["solar_wifi/radio_c6/main/idf_component.yml"]}


def asked(manifest: str) -> dict[str, str]:
    text = (ROOT / manifest).read_text(encoding="utf-8")
    return dict(re.findall(r'^  ([A-Za-z0-9_\-]+/[A-Za-z0-9_\-]+): "([^"]+)"', text, re.M))


def locked(lock: str) -> dict[str, str]:
    versions, name = {}, None
    for line in (ROOT / lock).read_text(encoding="utf-8").splitlines():
        entry = re.match(r"^  ([A-Za-z0-9_\-/]+):\s*$", line)
        if entry:
            name = entry[1]
        version = re.match(r"^    version: '?([^'\s]+)", line)
        if version and name:
            versions[name] = version[1]
    return versions


def parts(version: str) -> tuple[int, ...]:
    return tuple(int(part) for part in version.split("~")[0].split("."))


def satisfies(version: str, wanted: str) -> bool:
    operator, bound = re.match(r"^(==|~|\^|>=)(.+)$", wanted).groups()
    have, low = parts(version), parts(bound)
    if operator == "==":
        return have == low
    if have < low:
        return False
    return {"~": have[:2] == low[:2], "^": have[:1] == low[:1], ">=": True}[operator]


def main() -> int:
    problems = []
    ignored = (ROOT / ".gitignore").read_text(encoding="utf-8").split()
    if any("dependencies.lock" in line for line in ignored):
        problems.append(".gitignore leaves a component lock out")
    checked = 0
    for lock, manifests in LOCKS.items():
        if not (ROOT / lock).is_file():
            problems.append(f"{lock} is missing")
            continue
        have = locked(lock)
        for manifest in manifests:
            wanted = asked(manifest)
            if not wanted:
                problems.append(f"{manifest}: no component read")
            for name, spec in wanted.items():
                checked += 1
                if name not in have or not satisfies(have[name], spec):
                    problems.append(f"{lock}: {name} is {have.get(name)}, {manifest} asks {spec}")
    for problem in problems:
        print(problem)
    print(f"COMPONENT_LOCKS={'FAIL' if problems else 'PASS'} {checked} components checked")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
