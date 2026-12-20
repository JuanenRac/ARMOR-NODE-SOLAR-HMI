#!/usr/bin/env python3
"""The list of spoken orders and spoken alarms (main/voice_config.json) against the screen: the grammar covers every order, the spoken phrases exist in the eight languages.

Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
"""
import copy
import json
import re
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))

import make_voice_grammar as tool


class VoiceConfig(unittest.TestCase):
    def setUp(self):
        self.config = tool.load()
        self.pages = tool.pages_of_the_screen()

    def test_the_real_file_has_no_problem(self):
        self.assertEqual(tool.problems_of(self.config, self.pages), [])

    def test_the_screen_pages_are_found(self):
        self.assertTrue({"Summary", "Batteries", "Inverters", "Alarms", "History", "Flow", "Energy"} <= self.pages)

    def test_the_grammar_covers_every_order_in_every_language(self):
        for language in tool.LANGUAGES:
            grammar = tool.grammar_of(self.config, language)
            self.assertEqual(grammar[-1], "[unk]")
            for command in self.config["commands"]:
                self.assertTrue(command["phrases"][language], f"{command['id']} has no phrase in {language}")
                self.assertTrue(set(command["phrases"][language]) <= set(grammar))
            self.assertEqual(len(grammar), len(set(grammar)), f"a phrase is repeated in {language}")

    def test_the_spoken_alarms_exist_in_the_eight_languages_and_are_the_events_of_the_screen(self):
        header = (ROOT / "core" / "audio_plan.hpp").read_text(encoding="utf-8")
        events = set(re.findall(r'case Event::k\w+: return "(\w+)";', header))
        self.assertEqual(set(self.config["spoken"]), events)
        for event, sentences in self.config["spoken"].items():
            self.assertEqual(sorted(sentences), sorted(tool.LANGUAGES), event)
            self.assertTrue(all(text.strip() for text in sentences.values()), event)

    def test_the_orders_do_nothing_that_changes_an_alarm_or_a_setting(self):
        for command in self.config["commands"]:
            self.assertTrue(command["action"] in tool.ACTIONS or command["action"].startswith("page:"), command["id"])
        words = " ".join(phrase for command in self.config["commands"] for phrase in command["phrases"]["es"])
        self.assertNotIn("activa", words)

    def test_it_is_off_by_default_and_the_repeat_is_inside_its_limits(self):
        self.assertIs(self.config["listen"]["enabled"], False)
        speak = self.config["speak"]
        self.assertTrue(1 <= speak["repeat"] <= speak["max_repeat"] and speak["min_every_s"] <= speak["repeat_every_s"] <= 3600)

    def test_the_front_camera_is_not_looked_for_unless_the_build_asks_for_it(self):
        kconfig = (ROOT / "main" / "Kconfig.projbuild").read_text(encoding="utf-8")
        block = kconfig.split("config SOLAR_CAMERA\n", 1)[1].split("config SOLAR_CAMERA_LANES", 1)[0]
        self.assertIn("default n", block)
        self.assertNotIn("CONFIG_SOLAR_CAMERA=y", (ROOT / "sdkconfig.defaults").read_text(encoding="utf-8"))

    def test_a_broken_list_is_found(self):
        broken = copy.deepcopy(self.config)
        broken["commands"][0]["phrases"]["en"].append(broken["commands"][3]["phrases"]["en"][0])   # one phrase for two orders
        broken["commands"][1]["phrases"]["de"] = []                                                 # an order with no phrase
        broken["commands"][2]["phrases"]["fr"][0] = "Affiche  Les Onduleurs"                         # not as the recogniser answers
        broken["commands"][4]["action"] = "page:Nowhere"                                            # a page the screen does not have
        del broken["spoken"]["battery_alarm"]["ja"]
        broken["listen"]["enabled"] = True
        found = "\n".join(tool.problems_of(broken, self.pages))
        for needle in ("is a phrase of", "no phrase in de", "not in the form", "no action 'page:Nowhere'", "spoken battery_alarm", "off by default"):
            self.assertIn(needle, found)

    def test_the_grammar_files_are_written(self):
        with tempfile.TemporaryDirectory() as folder:
            self.assertEqual(tool.main(["--out", folder]), 0)
            written = json.loads((Path(folder) / "grammar_en.json").read_text(encoding="utf-8"))
            self.assertIn("show the alarms", written)
            self.assertEqual(written[-1], "[unk]")
            self.assertEqual(len(list(Path(folder).glob("grammar_*.json"))), 8)


if __name__ == "__main__":
    unittest.main()
