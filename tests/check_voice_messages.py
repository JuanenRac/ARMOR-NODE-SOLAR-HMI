#!/usr/bin/env python3
"""The generator of the spoken messages, with a stand-in speech program (no real voice is involved).

Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
"""
import io
import re
import sys
import tempfile
import unittest
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))

import make_voice_messages as tool  # noqa: E402

# Speaks for every language but Japanese: a tenth of a second of silence at the rate it is told.
FAKE = """import io, os, sys, wave
sys.stdin.buffer.read()
if os.environ["ARMOR_VOICE_LANGUAGE"] == "ja": sys.exit(2)
out = io.BytesIO()
with wave.open(out, "wb") as audio:
    audio.setnchannels(1); audio.setsampwidth(2); audio.setframerate(int(sys.argv[1])); audio.writeframes(bytes(3200))
sys.stdout.buffer.write(out.getvalue())
"""


class VoiceMessages(unittest.TestCase):
    def test_the_events_are_the_ones_the_screen_plays(self):
        header = (ROOT / "core" / "audio_plan.hpp").read_text(encoding="utf-8")
        self.assertEqual(set(re.findall(r'case Event::k\w+: return "(\w+)";', header)), set(tool.EVENTS))
        self.assertIn('"/armor-audio/"', header)

    def test_every_language_has_a_sentence_for_every_event(self):
        self.assertEqual(sorted(tool.SENTENCES), sorted(("en", "es", "de", "fr", "it", "ja", "zh", "pt")))
        self.assertTrue(all(len(lines) == len(tool.EVENTS) and all(lines) for lines in tool.SENTENCES.values()))

    def test_the_files_are_written_and_a_language_without_a_voice_is_skipped_whole(self):
        with tempfile.TemporaryDirectory() as folder:
            written, skipped = tool.make([sys.executable, "-c", FAKE, "16000"], Path(folder), ["es", "ja", "pt"])
            self.assertEqual(skipped, ["ja"])
            self.assertEqual(len(written), 2 * len(tool.EVENTS))
            self.assertFalse((Path(folder) / "armor-audio" / "ja").exists())
            self.assertTrue(tool.usable((Path(folder) / "armor-audio" / "es" / "chain_cut.wav").read_bytes()))

    def test_audio_the_screen_would_not_play_is_not_written(self):
        with tempfile.TemporaryDirectory() as folder:
            self.assertEqual(tool.make([sys.executable, "-c", FAKE, "22050"], Path(folder), ["en"]), ([], ["en"]))
        out = io.BytesIO()
        with wave.open(out, "wb") as audio:
            audio.setnchannels(1)
            audio.setsampwidth(2)
            audio.setframerate(16000)
            audio.writeframes(bytes(tool.MAX_BYTES))
        self.assertFalse(tool.usable(out.getvalue()))
        self.assertFalse(tool.usable(b"RIFF"))


if __name__ == "__main__":
    unittest.main()
