#!/usr/bin/env python3
"""The spoken messages of the screen: one WAV file for each event and language, for the microSD card.

Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.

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
import os
import shlex
import subprocess
import sys
import wave
from pathlib import Path

EVENTS = ("alarm", "question", "chain_cut", "battery_low")
MAX_BYTES = 512 * 1024
SENTENCES: dict[str, tuple[str, str, str, str]] = {
    "en": ("Attention. There is an alarm in the solar installation.", "A question is waiting for your answer on the screen.",
           "Warning. The chain of batteries would be cut.", "The battery of the screen is low."),
    "es": ("Atención. Hay una alarma en la instalación solar.", "Hay una pregunta esperando tu respuesta en la pantalla.",
           "Aviso. Se cortaría la cadena de baterías.", "La batería de la pantalla está baja."),
    "de": ("Achtung. In der Solaranlage liegt ein Alarm an.", "Eine Frage auf dem Bildschirm wartet auf Ihre Antwort.",
           "Warnung. Die Batteriekette würde unterbrochen.", "Der Akku des Bildschirms ist schwach."),
    "fr": ("Attention. Il y a une alarme dans l'installation solaire.", "Une question attend votre réponse à l'écran.",
           "Attention. La chaîne de batteries serait coupée.", "La batterie de l'écran est faible."),
    "it": ("Attenzione. C'è un allarme nell'impianto solare.", "Una domanda aspetta la tua risposta sullo schermo.",
           "Avviso. La catena delle batterie verrebbe interrotta.", "La batteria dello schermo è scarica."),
    "ja": ("注意してください。太陽光発電システムにアラームがあります。", "画面の質問が回答を待っています。", "警告。バッテリーの接続が切れます。", "画面のバッテリー残量が少なくなっています。"),
    "zh": ("请注意。太阳能系统有报警。", "屏幕上有一个问题等待您回答。", "警告。电池链路将被切断。", "屏幕电池电量低。"),
    "pt": ("Atenção. Há um alarme na instalação solar.", "Há uma pergunta à espera da sua resposta no ecrã.",
           "Aviso. A cadeia de baterias seria cortada.", "A bateria do ecrã está fraca."),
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
