// ARMOR-NODE-SOLAR-HMI host tests: the spoken orders of the screen against the real file main/voice_config.json - its closed grammar, the match of what was heard, the sentences of
// the spoken alarms in the eight languages and the repeats. No recording, no recogniser, no loudspeaker: what the board would hear is fed in as text.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "voice_orders.hpp"

using namespace armor::solarhmi;

namespace {

std::string whole(const char* path) {
  std::ifstream file(path, std::ios::binary);
  std::ostringstream text;
  text << file.rdbuf();
  return text.str();
}

voice::ConfigError read_from(const std::string& text, voice::Config& config) { return voice::read_config(text, config); }

// The file with one text replaced (nothing happens when the text is not there, which a test would show).
std::string with(std::string text, const std::string& from, const std::string& to) {
  const std::size_t at = text.find(from);
  if (at != std::string::npos) text.replace(at, from.size(), to);
  return text;
}

}  // namespace

int main() {
  const std::string file = whole(VOICE_CONFIG);
  CHECK(!file.empty());
  voice::Config config;
  CHECK(read_from(file, config) == voice::ConfigError::kNone);
  CHECK(config.commands.size() == 10);
  CHECK(config.spoken.size() == 6);

  // off by default, with the repeats of the file
  CHECK(!config.settings.listen);
  CHECK(config.settings.repeat == 2 && config.settings.repeat_every_s == 60 && config.settings.max_seconds == 6 && config.settings.unknown == "[unk]");

  // every order has phrases in every language, and the grammar of a language is those phrases and the unknown word
  for (const char* language : voice::kLanguages) {
    const std::vector<std::string> grammar = voice::grammar_of(config, language);
    std::size_t phrases = 0;
    for (const voice::Command& command : config.commands) {
      const std::size_t index = static_cast<std::size_t>(voice::language_index(language));
      CHECK(!command.phrases[index].empty());
      phrases += command.phrases[index].size();
    }
    CHECK(grammar.size() == phrases + 1 && grammar.back() == "[unk]");
    // what the grammar lets the recogniser say, the screen understands: every phrase is exactly one order
    for (std::size_t i = 0; i + 1 < grammar.size(); ++i) CHECK(voice::match(config, language, grammar[i]) != nullptr);
    CHECK(voice::match(config, language, "[unk]") == nullptr);
  }
  CHECK(voice::grammar_json(config, "en").front() == '[' && voice::grammar_json(config, "en").find("\"show the alarms\"") != std::string::npos);
  CHECK(voice::grammar_json(config, "en").find("\"[unk]\"]") != std::string::npos);
  CHECK(voice::grammar_of(config, "xx").empty() && voice::grammar_json(config, "xx") == "[]");

  // the match is exact: case and blanks do not matter, nothing else does
  const voice::Command* order = voice::match(config, "en", "  Show   THE alarms ");
  CHECK(order != nullptr && order->id == "show_alarms");
  CHECK(voice::action_parts(order->action) == std::make_pair(std::string("page"), std::string("Alarms")));
  CHECK(voice::action_parts("back") == std::make_pair(std::string("back"), std::string()));
  CHECK(voice::match(config, "en", "show the") == nullptr);                 // a part of a phrase
  CHECK(voice::match(config, "en", "show the alarms please") == nullptr);   // a phrase and more
  CHECK(voice::match(config, "en", "muestra las alarmas") == nullptr);      // a phrase of another language
  CHECK(voice::match(config, "es", "muestra las alarmas") != nullptr);
  CHECK(voice::match(config, "en", "") == nullptr && voice::match(config, "en", "   ") == nullptr);
  CHECK(voice::match(config, "xx", "alarms") == nullptr);
  CHECK(voice::match(config, "ja", "アラーム を 表示")->id == "show_alarms");
  CHECK(voice::match(config, "zh", "返回")->id == "go_back");
  CHECK(voice::match(config, "pt", "cala-te")->id == "stop_speaking");
  // "activate" and "deactivate" the alarm are no orders: the screen never changes the state of the alarm by voice
  CHECK(voice::match(config, "es", "activa la alarma") == nullptr && voice::match(config, "es", "desactiva la alarma") == nullptr);

  // the sentences of the spoken alarms: all six events, all eight languages, none empty
  for (const char* event : {"alarm", "question", "chain_cut", "battery_low", "battery_alarm", "inverter_alarm"})
    for (const char* language : voice::kLanguages) CHECK(!voice::sentence_of(config, event, language).empty());
  CHECK(voice::sentence_of(config, "nothing", "en").empty() && voice::sentence_of(config, "alarm", "xx").empty());
  CHECK(voice::sentence_of(config, "battery_alarm", "pt") == "Atenção. Uma bateria da instalação solar tem um alarme.");

  // a file that is not whole is never used
  voice::Config bad;
  CHECK(read_from("", bad) == voice::ConfigError::kNotJson && bad.commands.empty());
  CHECK(read_from("[]", bad) == voice::ConfigError::kShape);
  CHECK(read_from(std::string(70000, ' '), bad) == voice::ConfigError::kTooBig);
  CHECK(read_from(with(file, "\"ja\", \"zh\"", "\"zh\", \"ja\""), bad) == voice::ConfigError::kLanguage && bad.commands.empty());
  CHECK(read_from(with(file, "\"show the summary\"", "\"Show The Summary\""), bad) == voice::ConfigError::kPhrase);        // not in the form the recogniser answers in
  CHECK(read_from(with(file, "\"show the summary\"", "\"show the alarms\""), bad) == voice::ConfigError::kPhrase);         // one phrase for two orders
  CHECK(read_from(with(file, "\"id\": \"show_flow\"", "\"id\": \"show_energy\""), bad) == voice::ConfigError::kCommand);   // an order twice
  CHECK(read_from(with(file, "\"pt\": \"Atenção. Há um alarme na instalação solar.\"", "\"pt\": \"\""), bad) == voice::ConfigError::kSpoken);
  CHECK(bad.commands.empty() && bad.spoken.empty());

  // the repeats: said when it begins, then every minute until twice, never more while it lasts, again when it comes back
  {
    voice::Repeater repeater;
    const voice::Settings& s = config.settings;
    CHECK(!repeater.due(false, 0, s));
    CHECK(repeater.due(true, 1000, s));
    CHECK(!repeater.due(true, 30000, s));
    CHECK(repeater.due(true, 61000, s));
    CHECK(!repeater.due(true, 200000, s));
    CHECK(!repeater.due(true, 900000, s));
    CHECK(!repeater.due(false, 901000, s));
    CHECK(repeater.due(true, 902000, s));      // it ended and came back
    repeater.silence(s);
    CHECK(!repeater.due(true, 990000, s));     // "be quiet" holds until it ends
    CHECK(!repeater.due(false, 991000, s));
    CHECK(repeater.due(true, 992000, s));
  }
  {   // a file that asks for more repeats than it allows, or too often, gets the defaults for those two values
    voice::Config limits;
    CHECK(read_from(with(with(file, "\"repeat\": 2", "\"repeat\": 9"), "\"repeat_every_s\": 60", "\"repeat_every_s\": 1"), limits) == voice::ConfigError::kNone);
    CHECK(limits.settings.repeat == 2 && limits.settings.repeat_every_s == 60);
  }

  FINISH("test_voice_orders");
}
