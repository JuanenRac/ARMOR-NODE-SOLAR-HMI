#!/usr/bin/env python3
"""The closed grammar of the spoken orders of the screen, one file for each language, for a Vosk recogniser.

Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

The orders the screen understands are listed in main/voice_config.json, not in code. A Vosk recogniser started with one of these files as its grammar can only answer with one of the
phrases of the list (or the unknown word), and the screen accepts nothing that is not exactly one of them (core/voice_orders.hpp). Nothing is recorded or sent anywhere.

    python tools/make_voice_grammar.py --out grammars        # grammars/grammar_en.json ... grammar_pt.json
    python tools/make_voice_grammar.py --check                # only checks that the list is whole

The file is checked first: every order has phrases in the eight languages, no phrase is written twice in a language, every phrase is in the form the recogniser answers in, every
spoken alarm has its sentence in the eight languages and every order does something the screen has (a page, back, or the voice itself).
"""
from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CONFIG = ROOT / "main" / "voice_config.json"
LANGUAGES = ("en", "es", "de", "fr", "it", "ja", "zh", "pt")
ACTIONS = ("back", "speak:alarms", "speak:stop")


def load(path: Path = CONFIG) -> dict:
    return json.loads(path.read_text(encoding="utf-8"))


def pages_of_the_screen() -> set[str]:
    """The pages the screen has (main/ui.hpp, enum Page), without the leading k."""
    text = (ROOT / "main" / "ui.hpp").read_text(encoding="utf-8")
    body = re.search(r"enum class Page \{([^}]*)\}", text)
    return {name.strip()[1:] for name in body.group(1).split(",") if name.strip().startswith("k")} if body else set()


def normal(phrase: str) -> bool:
    """A phrase in the form the recogniser answers in: lower case, single blanks, none at the ends, nothing that breaks a JSON list."""
    return bool(phrase) and phrase == " ".join(phrase.lower().split()) and not re.search(r'["\\\[\]]', phrase) and len(phrase.encode("utf-8")) <= 96


def problems_of(config: dict, pages: set[str]) -> list[str]:
    found: list[str] = []
    if tuple(config.get("languages", ())) != LANGUAGES:
        found.append(f"languages must be {', '.join(LANGUAGES)}")
    if config.get("listen", {}).get("enabled") is not False:
        found.append("listen.enabled must be false: recognition is off by default")
    speak = config.get("speak", {})
    if not (1 <= speak.get("repeat", 0) <= speak.get("max_repeat", 0)) or not (speak.get("min_every_s", 0) <= speak.get("repeat_every_s", 0) <= 3600):
        found.append("speak.repeat and speak.repeat_every_s must be inside their limits")
    ids: set[str] = set()
    for command in config.get("commands", []):
        name = command.get("id", "?")
        if name in ids:
            found.append(f"order {name} is written twice")
        ids.add(name)
        action = command.get("action", "")
        if action not in ACTIONS and not (action.startswith("page:") and action[5:] in pages):
            found.append(f"order {name}: the screen has no action {action!r}")
        phrases = command.get("phrases", {})
        if set(phrases) != set(LANGUAGES):
            found.append(f"order {name}: phrases in {sorted(phrases)} instead of the eight languages")
        for language, listed in phrases.items():
            if not listed:
                found.append(f"order {name}: no phrase in {language}")
            found += [f"order {name} ({language}): phrase not in the form the recogniser answers in: {phrase!r}" for phrase in listed if not normal(phrase)]
    for language in LANGUAGES:
        seen: dict[str, str] = {}
        for command in config.get("commands", []):
            for phrase in command.get("phrases", {}).get(language, []):
                if phrase in seen:
                    found.append(f"{language}: {phrase!r} is a phrase of {seen[phrase]} and of {command['id']}")
                seen[phrase] = command["id"]
    for event, sentences in config.get("spoken", {}).items():
        if set(sentences) != set(LANGUAGES):
            found.append(f"spoken {event}: sentences in {sorted(sentences)} instead of the eight languages")
        found += [f"spoken {event} ({language}): empty sentence" for language, sentence in sentences.items() if not str(sentence).strip()]
    return found


def grammar_of(config: dict, language: str) -> list[str]:
    phrases = [phrase for command in config["commands"] for phrase in command["phrases"][language]]
    return [*phrases, config["listen"]["unknown_word"]]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Write the closed grammar of the spoken orders of the screen, one file for each language.")
    parser.add_argument("--out", type=Path, help="the folder that gets grammar_<language>.json")
    parser.add_argument("--check", action="store_true", help="only check the list")
    args = parser.parse_args(argv)
    config = load()
    found = problems_of(config, pages_of_the_screen())
    for problem in found:
        print(f"VOICE_CONFIG=FAIL {problem}", file=sys.stderr)
    if found:
        return 1
    if args.out:
        args.out.mkdir(parents=True, exist_ok=True)
        for language in LANGUAGES:
            (args.out / f"grammar_{language}.json").write_text(json.dumps(grammar_of(config, language), ensure_ascii=False) + "\n", encoding="utf-8", newline="\n")
    print(f"VOICE_CONFIG=PASS {len(config['commands'])} orders, {len(config['spoken'])} spoken alarms, {len(LANGUAGES)} languages" + (f", grammars in {args.out}" if args.out else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())
