#!/usr/bin/env python3
"""The solar screen follows ARMOR-STUDIO: every file of Studio about batteries, energy and solar equipment has a row in docs/parity_studio.json.

Usage:  python tools/check_studio_parity.py [--tree FILE]

Without --tree the list of files of ARMOR-STUDIO (branch main) is read with `gh api`, which needs no secret for a public repository. A file of that scope that no row lists is a failure:
add the row (HECHO, PARCIAL, PENDIENTE or NO-HACER, with the reason) in the same change that wants to ignore it, or port the function to the screen. Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
"""
import json
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def studio_files(tree_file):
    if tree_file:
        return [line.strip() for line in Path(tree_file).read_text(encoding="utf-8").splitlines() if line.strip()]
    result = subprocess.run(["gh", "api", "repos/JuanenRac/ARMOR-STUDIO/git/trees/main?recursive=1", "--jq", ".tree[].path"], capture_output=True, text=True, check=False)
    if result.returncode != 0:
        print("STUDIO_PARITY=FAIL the list of files of ARMOR-STUDIO could not be read:", result.stderr.strip()[:200])
        sys.exit(1)
    return result.stdout.split()


def main(argv):
    tree = argv[argv.index("--tree") + 1] if "--tree" in argv else None
    data = json.loads((ROOT / "docs" / "parity_studio.json").read_text(encoding="utf-8"))
    pattern = re.compile(data["scope_pattern"])
    problems = []
    listed = {}
    for item in data["items"]:
        if item["status"] not in data["statuses"]:
            problems.append(f"{item['id']}: status {item['status']!r} is not one of {data['statuses']}")
        if item["status"] != "HECHO" and not item.get("reason", "").strip():
            problems.append(f"{item['id']}: a row that is not HECHO says why")
        for name in item["studio_files"]:
            if name in listed:
                problems.append(f"{name} is in two rows ({listed[name]} and {item['id']})")
            listed[name] = item["id"]
    scope = sorted(path for path in studio_files(tree) if pattern.match(path) and ".test." not in path and ".live." not in path)
    if len(scope) < 20:
        problems.append(f"only {len(scope)} files of Studio match the scope: the pattern or the list is wrong")
    for path in scope:
        if path not in listed:
            problems.append(f"{path} is new in ARMOR-STUDIO and has no row in docs/parity_studio.json")
    for path in listed:
        if path not in scope:
            problems.append(f"{path} is listed but is no longer in ARMOR-STUDIO: remove it from its row")
    if problems:
        print("STUDIO_PARITY=FAIL")
        for problem in problems:
            print("  " + problem)
        return 1
    counts = {s: sum(1 for i in data["items"] if i["status"] == s) for s in data["statuses"]}
    print(f"STUDIO_PARITY=PASS {len(scope)} files in {len(data['items'])} rows {counts}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
