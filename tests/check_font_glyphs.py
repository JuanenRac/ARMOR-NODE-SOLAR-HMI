#!/usr/bin/env python3
# =============================================================================
# ARMOR-NODE-SOLAR-HMI - tests/check_font_glyphs.py
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
# =============================================================================
"""Check that the screen's fonts hold every character the screen can draw (ARMOR-NODE-SOLAR-HMI; the same check as the one of ARMOR-NODE-HMI).

Usage:  python tests/check_font_glyphs.py

The fonts are generated for exactly the characters the texts use (tools/make_fonts.py). A text added after the fonts were made has no glyph and is drawn as nothing or as a square, so this
reads the code points the generated files list (the `U+XXXX` comments) and checks, language by language, every character of core/screen_text.hpp, of the texts the firmware writes itself
(main/ui.cpp, main/diag_ui.cpp) and of the font of that language: Japanese and Chinese have their own font, the other six use the Latin one.

It also checks the words themselves: every row has its eight texts, and every key the screens ask for with `word("key")` has a row (a key without one is drawn as the bare key, in every
language). A key built from a prefix (`word("sv_o_" + name)`) needs a row that starts with it, and a suffix beside a prefix needs the row of the two together.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LANGUAGES = ["en", "es", "de", "fr", "it", "ja", "zh", "pt"]
STRING = re.compile(r'"((?:[^"\\]|\\.)*)"')


def glyphs_of(path: Path) -> set:
    return {int(m.group(1), 16) for m in re.finditer(r"/\* U\+([0-9A-Fa-f]{4,6}) ", path.read_text(encoding="utf-8", errors="replace"))}


def unescape(text: str) -> str:
    return text.replace('\\"', '"').replace("\\\\", "\\").replace("\\n", "\n")


def call_arguments(source: str, start: int) -> str:
    """The text between the parenthesis that opens at `start` and the one that closes it (strings skipped)."""
    depth = 0
    index = start
    while index < len(source):
        char = source[index]
        if char == '"':
            index += 1
            while index < len(source) and source[index] != '"':
                index += 2 if source[index] == "\\" else 1
        elif char == "(":
            depth += 1
        elif char == ")":
            depth -= 1
            if depth == 0:
                return source[start + 1:index]
        index += 1
    return ""


def check_keys(source: str, rows: list, problems: list) -> None:
    """Every row of the table has its eight texts, and every key the screens ask for with word(...) has a row."""
    keys = set(re.findall(r'^\s*\{"([A-Za-z0-9_]+)", \{', source, re.M))
    if len(keys) != len(rows):
        problems.append(f"{len(keys)} keys in screen_text.hpp but {len(rows)} rows of {1 + len(LANGUAGES)} strings: a row without its eight texts")
    for path in sorted((ROOT / "main").glob("*.cpp")):
        code = path.read_text(encoding="utf-8", errors="replace")
        for call in re.finditer(r"\bword\(", code):
            arguments = call_arguments(code, call.end() - 1)
            literals = [m.group(1) for m in re.finditer(r'"([A-Za-z0-9_]+)"', arguments) if not re.search(r"[=!]=\s*$", arguments[:m.start()])]
            prefixes = [lit for lit in literals if lit.endswith("_")]
            for literal in literals:
                if literal in prefixes:
                    if not any(key.startswith(literal) for key in keys):
                        problems.append(f"{path.name}: no text starts with {literal}")
                elif prefixes:
                    if not any(prefix + literal in keys for prefix in prefixes):
                        problems.append(f"{path.name}: no text is {' or '.join(prefixes)} followed by {literal}")
                elif literal not in keys:
                    problems.append(f"{path.name}: the screen asks for the text {literal} and the table has no row for it")


def main() -> int:
    fonts = {}
    for family in ("latin", "ja", "zh"):
        sizes = [glyphs_of(ROOT / "main" / "fonts" / f"solar_font_{family}_{tag}.c") for tag in ("s", "m", "l")]
        fonts[family] = sizes
    source = (ROOT / "core" / "screen_text.hpp").read_text(encoding="utf-8")
    rows = [STRING.findall(line) for line in source.splitlines() if line.startswith('    {"')]
    rows = [r for r in rows if len(r) == 1 + len(LANGUAGES)]
    problems = []
    if len(rows) < 20:
        problems.append(f"only {len(rows)} rows of {1 + len(LANGUAGES)} strings found in screen_text.hpp")
    check_keys(source, rows, problems)
    ui = "".join((ROOT / "main" / name).read_text(encoding="utf-8") for name in ("ui.cpp", "diag_ui.cpp"))
    ui_literals = [unescape(s) for s in STRING.findall(ui) if any(ord(c) > 0x7F for c in s)]
    for lang_index, lang in enumerate(LANGUAGES):
        family = lang if lang in ("ja", "zh") else "latin"
        needed = set()
        for row in rows:
            needed |= {c for c in unescape(row[1 + lang_index]) if c not in "\n\r"}
        for literal in ui_literals:
            needed |= set(literal)
        for size, have in zip("sml", fonts[family], strict=False):
            missing = sorted(ord(c) for c in needed if ord(c) >= 0x20 and ord(c) not in have)
            if missing:
                problems.append(f"{lang}: the font {family}_{size} has no glyph for " + " ".join(f"U+{c:04X}" for c in missing))
    names = re.search(r"kLanguageNames\{([^}]*)\}", source)
    letters = {c for name in STRING.findall(names.group(1)) for c in name} if names else set()
    if not letters:
        problems.append("kLanguageNames is not declared in screen_text.hpp")
    for size in "sm":
        have = glyphs_of(ROOT / "main" / "fonts" / f"solar_font_names_{size}.c")
        missing = sorted(ord(c) for c in letters if ord(c) not in have)
        if missing:
            problems.append(f"the font names_{size} has no glyph for " + " ".join(f"U+{c:04X}" for c in missing))
    if problems:
        print("FONT_GLYPHS=FAIL")
        for problem in problems:
            print("  " + problem)
        return 1
    print(f"FONT_GLYPHS=PASS {len(rows)} rows in {len(LANGUAGES)} languages")
    return 0


if __name__ == "__main__":
    sys.exit(main())
