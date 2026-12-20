#!/usr/bin/env python3
"""The spoken messages of the screen: one WAV file for each event and language, for the microSD card.

Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

The screen plays /armor-audio/<language>/<event>.wav (16 kHz, one channel, 16 bits, at most 512 KB) when "spoken messages" is on, and beeps when there is no file
(core/audio_plan.hpp). This writes those files with a text-to-speech program installed on the computer that runs it: the program takes the sentence on its standard input,
the language in ARMOR_VOICE_LANGUAGE, and writes a WAVE file on its standard output - the same contract as the speech programs of the voice gateway (ARMOR-DEVOPS
scripts/voice_engines/tts.py). Nothing is sent anywhere.

    python tools/make_voice_messages.py --tts "/opt/armor/voice-engines/venv/bin/python /opt/armor/voice-engines/tts.py" --out card

Then copy card/armor-audio to the root of the card (or upload the files from the web page of the screen). A language the program has no voice for is skipped and said; the
screen beeps for it.
"""
from __future__ import annotations

import argparse
import io
import json
import os
import shlex
import subprocess
import sys
import wave
from pathlib import Path

MAX_BYTES = 512 * 1024
CONFIG = Path(__file__).resolve().parent.parent / "main" / "voice_config.json"


def load_config(path: Path = CONFIG) -> dict:
    """The file of the spoken orders and alarms (main/voice_config.json): the sentences live there, not in this program."""
    return json.loads(path.read_text(encoding="utf-8"))


# the events and, for each language, the sentence of each event in the order of EVENTS: all of it read from the file
EVENTS = tuple(load_config()["spoken"])
SENTENCES: dict[str, tuple[str, ...]] = {
    language: tuple(load_config()["spoken"][event][language] for event in EVENTS) for language in load_config()["languages"]
}


def usable(data: bytes) -> bool:
    """Whether the screen plays these bytes: a WAVE of 16 kHz, one channel, 16 bits, with samples, of at most 512 KB."""
    if len(data) > MAX_BYTES:
        return False
    try:
        with wave.open(io.BytesIO(data), "rb") as audio:
            return (audio.getnchannels(), audio.getsampwidth(), audio.getframerate()) == (1, 2, 16_000) and audio.getnframes() > 0
    except (wave.Error, EOFError):
        return False


def make(command: list[str], out: Path, languages: list[str], timeout_s: float = 60.0) -> tuple[list[Path], list[str]]:
    """Writes the files and returns them with the languages that could not be made (all four of a language, or none)."""
    written: list[Path] = []
    skipped: list[str] = []
    for language in languages:
        clips: list[bytes] = []
        for sentence in SENTENCES[language]:
            done = subprocess.run(command, input=sentence.encode("utf-8"), capture_output=True, timeout=timeout_s, check=False,
                                  env={**os.environ, "ARMOR_VOICE_LANGUAGE": language})
            if done.returncode != 0 or not usable(done.stdout):
                break
            clips.append(done.stdout)
        if len(clips) != len(EVENTS):
            skipped.append(language)
            continue
        folder = out / "armor-audio" / language
        folder.mkdir(parents=True, exist_ok=True)
        for event, clip in zip(EVENTS, clips, strict=True):
            (folder / f"{event}.wav").write_bytes(clip)
            written.append(folder / f"{event}.wav")
    return written, skipped


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Write the spoken messages of the screen for its microSD card.")
    parser.add_argument("--tts", required=True, help="the text-to-speech command (standard input to WAVE on standard output)")
    parser.add_argument("--out", type=Path, required=True, help="the folder that gets armor-audio/")
    parser.add_argument("--languages", default=",".join(SENTENCES), help="comma separated (default: all eight)")
    args = parser.parse_args(argv)
    languages = [item for item in args.languages.split(",") if item]
    unknown = [item for item in languages if item not in SENTENCES]
    command = shlex.split(args.tts)
    if unknown or not languages or not command:
        parser.error(f"unknown language {unknown}" if unknown else "a command and a language are needed")
    try:
        written, skipped = make(command, args.out, languages)
    except (OSError, subprocess.TimeoutExpired) as error:
        print(f"the speech program did not run: {type(error).__name__}", file=sys.stderr)
        return 1
    print(f"{len(written)} file(s) written under {args.out / 'armor-audio'}" + (f"; no voice for: {', '.join(skipped)}" if skipped else ""))
    return 0 if written else 1


if __name__ == "__main__":
    sys.exit(main())
