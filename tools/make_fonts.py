"""ARMOR-NODE-SOLAR-HMI - generate the LVGL fonts of the screen (see docs/FONTS.md). Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

Generate the LVGL fonts of ARMOR-NODE-SOLAR-HMI: Inter (Latin-1 and punctuation) at three sizes, and for Japanese and Chinese only the glyphs the screen's texts use."""
import glob
import os
import re
import subprocess
import sys

from fontTools.ttLib import TTFont  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
OUT = os.path.join(ROOT, "main", "fonts")
os.makedirs(OUT, exist_ok=True)
text = open(os.path.join(ROOT, "core", "screen_text.hpp"), encoding="utf-8").read()
# the characters of the Japanese and Chinese texts that are not in the Latin font
STRING = re.compile(r'"((?:[^"\\]|\\.)*)"')
_declared = re.search(r"kLanguages\{([^}]*)\}", text)
assert _declared is not None, "kLanguages is not declared in screen_text.hpp"
LANGS = re.findall(r'"([a-z]{2})"', _declared.group(1))
rows = [STRING.findall(line) for line in text.splitlines() if line.startswith('    {"')]
rows = [r for r in rows if len(r) == 1 + len(LANGS)]   # the key and one text for each language
if not rows:
    sys.exit("no row of screen_text.hpp has " + str(1 + len(LANGS)) + " strings: the fonts would have no glyph of Japanese or Chinese")
# the characters of the screen that the program writes itself (main/ui.cpp) count for every language
ui_text = "".join(open(os.path.join(ROOT, "main", name), encoding="utf-8").read() for name in ("ui.cpp", "diag_ui.cpp"))
ui_chars = {c for literal in STRING.findall(ui_text) for c in literal if ord(c) > 0x7F}
LATIN_KEPT = {0x2014, 0x2026} | set(range(0x2018, 0x2020))   # the dash, the ellipsis and the quotes come from the Latin font that every language carries
# the characters of the Japanese and Chinese texts that are not in the Latin font
chars_by_lang = {lang: sorted({c for r in rows for c in r[1 + LANGS.index(lang)] if ord(c) >= 0x2E80 and ord(c) not in LATIN_KEPT} | {c for c in ui_chars if ord(c) >= 0x2E80}) for lang in ("ja", "zh")}
chars = sorted(set(chars_by_lang["ja"]) | set(chars_by_lang["zh"]))
print("CJK glyphs:", len(chars))
symbols = "".join(chars)
nm = os.environ.get("ARMOR_FONT_MODULES", os.path.join(ROOT, "node_modules"))   # lv_font_conv and the @fontsource packages: npm install them anywhere and say where
conv = ["node", os.path.join(nm, "lv_font_conv", "lv_font_conv.js")]
inter = os.path.join(nm, "@fontsource", "inter", "files", "inter-latin-500-normal.woff")
inter_ext = os.path.join(nm, "@fontsource", "inter", "files", "inter-latin-ext-500-normal.woff")
sizes = {"s": 18, "m": 24, "l": 44}


def run(args):
    print(" ".join(args)[:200])
    subprocess.run(args, check=True)


# the names of the languages (core/screen_text.hpp: kLanguageNames), each in its own letters, in one small font of two sizes
_names = re.search(r"kLanguageNames\{([^}]*)\}", text)
assert _names is not None, "kLanguageNames is not declared in screen_text.hpp"
name_chars = sorted({c for name in STRING.findall(_names.group(1)) for c in name if ord(c) >= 0x2E80})
for tag, size in (("s", 18), ("m", 24)):
    args = conv + ["--font", inter, "-r", "0x20-0xFF"]
    for family, symbols_of in (("noto-sans-jp", "日本語"), ("noto-sans-sc", "中文")):
        wanted = [c for c in symbols_of if c in name_chars]
        for slice_path in sorted(glob.glob(os.path.join(nm, "@fontsource", family, "files", f"{family}-*-500-normal.woff"))):
            cmap = TTFont(slice_path).getBestCmap()
            mine = [c for c in wanted if ord(c) in cmap]
            if mine:
                args += ["--font", slice_path, "--symbols", "".join(mine)]
                wanted = [c for c in wanted if c not in mine]
        assert not wanted, wanted
    args += ["--size", str(size), "--bpp", "4", "--format", "lvgl", "--lv-include", "lvgl.h", "--no-compress", "-o", os.path.join(OUT, f"solar_font_names_{tag}.c"), "--lv-font-name", f"solar_font_names_{tag}"]
    subprocess.run(args, check=True)

# the "about" sign of a worked-out figure is not in Inter: one glyph of the Japanese family carries it into every font
ABOUT = 0x2248
about_slices = [p for p in sorted(glob.glob(os.path.join(nm, "@fontsource", "noto-sans-jp", "files", "noto-sans-jp-*-500-normal.woff"))) if ABOUT in TTFont(p).getBestCmap()]
assert about_slices, "no slice holds U+2248"
about_args = ["--font", about_slices[0], "-r", hex(ABOUT)]

for tag, size in sizes.items():
    # Latin-1, the Latin extended letters, the general punctuation (quotes, ellipsis) and the degree sign
    run(conv + ["--font", inter, "-r", "0x20-0xFF,0x152-0x153,0x2014,0x2018-0x201F,0x2026,0x2022", "--font", inter_ext, "-r", "0x100-0x151,0x154-0x17F", *about_args, "--size", str(size), "--bpp", "4", "--format", "lvgl",
         "--lv-include", "lvgl.h", "--no-compress", "-o", os.path.join(OUT, f"solar_font_latin_{tag}.c"), "--lv-font-name", f"solar_font_latin_{tag}"])

for lang, family in (("ja", "noto-sans-jp"), ("zh", "noto-sans-sc")):
    slices = sorted(glob.glob(os.path.join(nm, "@fontsource", family, "files", f"{family}-*-500-normal.woff")))
    assert slices, family
    # which slice of the family holds which of the glyphs: each slice is given only its own, so the command stays short
    plan, missing = [], set(chars_by_lang[lang])
    for slice_path in slices:
        cmap = TTFont(slice_path).getBestCmap()
        mine = [c for c in chars_by_lang[lang] if ord(c) in cmap and c in missing]
        if mine:
            plan.append((slice_path, "".join(mine)))
            missing -= set(mine)
    print(lang, "slices used:", len(plan), "glyphs without a font:", "".join(sorted(missing)).encode("unicode_escape").decode())
    if missing:
        sys.exit("some characters of the " + lang + " texts are in no font: " + "".join(sorted(missing)).encode("unicode_escape").decode())
    for tag, size in sizes.items():
        args = conv + ["--font", inter, "-r", "0x20-0x7F,0xB0,0x2014,0x2018-0x201F,0x2026", *about_args]
        for slice_path, slice_symbols in plan:
            args += ["--font", slice_path, "--symbols", slice_symbols]
        args += ["--size", str(size), "--bpp", "4", "--format", "lvgl", "--lv-include", "lvgl.h", "--no-compress", "-o", os.path.join(OUT, f"solar_font_{lang}_{tag}.c"), "--lv-font-name", f"solar_font_{lang}_{tag}"]
        run(args)
# The generator writes the command it was run with into each file, paths of this computer included: only the names of the files are kept.
for name in sorted(os.listdir(OUT)):
    if not name.endswith(".c"):
        continue
    path = os.path.join(OUT, name)
    body = open(path, encoding="utf-8", newline="").read()
    body = re.sub(r"(--font|-o) [^\s]*?[\\/]([^\\/\s]+)(?=\s)", r"\1 \2", body)
    open(path, "w", encoding="utf-8", newline="").write(body)
print(sorted(os.listdir(OUT)))
