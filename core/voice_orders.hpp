// ARMOR-NODE-SOLAR-HMI - the spoken orders of the screen and its spoken alarms, as far as they need no hardware: the fixed list of orders read from main/voice_config.json (never written
// in code), the CLOSED grammar of the speech recogniser (the engine may only answer with one of its phrases), the match of what was heard against that list, and the repeats of a
// spoken alarm. Nothing here records, recognises or plays: main/audio.cpp and the voice engine of the server do. NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "json.hpp"

namespace armor::solarhmi::voice {

constexpr std::size_t kMaxCommands = 32;
constexpr std::size_t kMaxPhrasesPerLanguage = 8;
constexpr std::size_t kMaxPhraseBytes = 96;
constexpr const char* kLanguages[8] = {"en", "es", "de", "fr", "it", "ja", "zh", "pt"};

struct Command {
  std::string id;                                      // what the screen does, by name: show_alarms, go_back ...
  std::string action;                                  // page:<Name>, back, speak:alarms or speak:stop
  std::vector<std::vector<std::string>> phrases;       // by language, in the order of kLanguages
};

struct Settings {
  bool listen = false;          // recognition of spoken orders: off by default
  int max_seconds = 6;          // the longest recording of one order
  std::string unknown = "[unk]";
  int repeat = 2;               // times a spoken alarm is said in all
  int repeat_every_s = 60;      // seconds between two
};

struct Config {
  Settings settings;
  std::vector<Command> commands;
  // the sentence of each spoken event, by language in the order of kLanguages: {event name, sentences}
  std::vector<std::pair<std::string, std::vector<std::string>>> spoken;
};

enum class ConfigError { kNone, kTooBig, kNotJson, kShape, kLanguage, kCommand, kPhrase, kSpoken };

inline int language_index(std::string_view language) {
  for (int i = 0; i < 8; ++i)
    if (language == kLanguages[i]) return i;
  return -1;
}

// The form a phrase is compared in: ASCII letters in lower case, runs of blanks as one blank, none at the ends. The recogniser answers in this form already.
inline std::string normalize(std::string_view text) {
  std::string out;
  bool blank = false;
  for (const char c : text) {
    if (c == ' ' || c == '\t' || c == '\n' || c == '\r') { blank = !out.empty(); continue; }
    if (blank) out += ' ';
    blank = false;
    out += (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
  }
  return out;
}

namespace detail {

inline bool phrase_ok(const std::string& text) {
  if (text.empty() || text.size() > kMaxPhraseBytes || normalize(text) != text) return false;
  for (const char c : text)
    if (static_cast<unsigned char>(c) < 0x20 || c == '"' || c == '\\' || c == '[' || c == ']') return false;
  return true;
}

inline bool read_sentences(const json::Value& object, std::vector<std::vector<std::string>>& out, bool single) {
  out.assign(8, {});
  if (!object.is_object() || object.items.size() != 8) return false;
  for (int i = 0; i < 8; ++i) {
    const json::Value* member = object.get(kLanguages[i]);
    if (member == nullptr) return false;
    if (single) {
      if (!member->is_string() || member->text.empty() || member->text.size() > 400) return false;
      out[static_cast<std::size_t>(i)].push_back(member->text);
    } else {
      if (!member->is_array() || member->items.empty() || member->items.size() > kMaxPhrasesPerLanguage) return false;
      for (const json::Value& item : member->items) {
        if (!item.is_string() || !phrase_ok(item.text)) return false;
        out[static_cast<std::size_t>(i)].push_back(item.text);
      }
    }
  }
  return true;
}

}  // namespace detail

// Reads the file. On any error `out` is left empty: half a list of orders is never used. Every language and every order has its phrases, no phrase is written twice in a language
// (the recogniser could not tell which order was meant), and every event has its sentence in the eight languages.
inline ConfigError read_config(std::string_view text, Config& out) {
  out = Config{};
  if (text.size() > json::kMaxText) return ConfigError::kTooBig;
  json::Value document;
  if (!json::parse(text, document)) return ConfigError::kNotJson;
  const json::Value* languages = document.get("languages");
  const json::Value* commands = document.get("commands");
  const json::Value* spoken = document.get("spoken");
  if (!document.is_object() || languages == nullptr || commands == nullptr || spoken == nullptr || !languages->is_array() || !commands->is_array() || !spoken->is_object())
    return ConfigError::kShape;
  if (languages->items.size() != 8) return ConfigError::kLanguage;
  for (int i = 0; i < 8; ++i)
    if (!languages->items[static_cast<std::size_t>(i)].is_string() || languages->items[static_cast<std::size_t>(i)].text != kLanguages[i]) return ConfigError::kLanguage;
  Config config;
  if (const json::Value* listen = document.get("listen"); listen != nullptr && listen->is_object()) {
    config.settings.listen = listen->bool_or("enabled", false);
    config.settings.max_seconds = static_cast<int>(listen->integer_or("max_seconds", 6, 1, 10));
    const std::string unknown = listen->string_or("unknown_word", "[unk]");
    if (!unknown.empty() && unknown.size() <= 16) config.settings.unknown = unknown;
  }
  if (const json::Value* speak = document.get("speak"); speak != nullptr && speak->is_object()) {
    const int most = static_cast<int>(speak->integer_or("max_repeat", 5, 1, 10));
    const int least_every = static_cast<int>(speak->integer_or("min_every_s", 15, 5, 3600));
    config.settings.repeat = static_cast<int>(speak->integer_or("repeat", 2, 1, most));
    config.settings.repeat_every_s = static_cast<int>(speak->integer_or("repeat_every_s", 60, least_every, 3600));
  }
  if (commands->items.empty() || commands->items.size() > kMaxCommands) return ConfigError::kCommand;
  for (const json::Value& item : commands->items) {
    Command command;
    command.id = item.is_object() ? item.string_or("id", "") : "";
    command.action = item.is_object() ? item.string_or("action", "") : "";
    const json::Value* phrases = item.is_object() ? item.get("phrases") : nullptr;
    if (command.id.empty() || command.id.size() > 32 || command.action.empty() || command.action.size() > 32 || phrases == nullptr) return ConfigError::kCommand;
    for (const Command& earlier : config.commands)
      if (earlier.id == command.id) return ConfigError::kCommand;
    if (!detail::read_sentences(*phrases, command.phrases, false)) return ConfigError::kPhrase;
    config.commands.push_back(std::move(command));
  }
  for (std::size_t language = 0; language < 8; ++language) {
    std::vector<std::string> seen;
    for (const Command& command : config.commands)
      for (const std::string& phrase : command.phrases[language]) {
        for (const std::string& other : seen)
          if (other == phrase) return ConfigError::kPhrase;
        seen.push_back(phrase);
      }
  }
  if (spoken->items.empty() || spoken->items.size() > 16) return ConfigError::kSpoken;
  for (std::size_t i = 0; i < spoken->items.size(); ++i) {
    std::vector<std::vector<std::string>> sentences;
    if (!detail::read_sentences(spoken->items[i], sentences, true)) return ConfigError::kSpoken;
    std::vector<std::string> by_language;
    for (const std::vector<std::string>& one : sentences) by_language.push_back(one[0]);
    config.spoken.emplace_back(spoken->names[i], std::move(by_language));
  }
  out = std::move(config);
  return ConfigError::kNone;
}

// The closed grammar of a language: every phrase of every order, then the unknown word (what the recogniser says when it hears none of them). Empty for an unknown language.
inline std::vector<std::string> grammar_of(const Config& config, std::string_view language) {
  std::vector<std::string> out;
  const int index = language_index(language);
  if (index < 0) return out;
  for (const Command& command : config.commands)
    for (const std::string& phrase : command.phrases[static_cast<std::size_t>(index)]) out.push_back(phrase);
  if (!out.empty()) out.push_back(config.settings.unknown);
  return out;
}

// The same, as the JSON array a Vosk recogniser takes as its grammar.
inline std::string grammar_json(const Config& config, std::string_view language) {
  std::string out = "[";
  bool first = true;
  for (const std::string& phrase : grammar_of(config, language)) {
    if (!first) out += ", ";
    first = false;
    out += '"' + phrase + '"';
  }
  return out + "]";
}

// What was heard, matched against the orders of the language: the order, or nullptr for anything that is not exactly one of its phrases (the unknown word, a partial phrase, a phrase of
// another language, silence). Nothing is guessed: a close phrase is not an order.
inline const Command* match(const Config& config, std::string_view language, std::string_view heard) {
  const int index = language_index(language);
  if (index < 0) return nullptr;
  const std::string text = normalize(heard);
  if (text.empty() || text == config.settings.unknown) return nullptr;
  for (const Command& command : config.commands)
    for (const std::string& phrase : command.phrases[static_cast<std::size_t>(index)])
      if (phrase == text) return &command;
  return nullptr;
}

// What an order does, split: "page:Alarms" is {"page", "Alarms"}, "back" is {"back", ""}.
inline std::pair<std::string, std::string> action_parts(const std::string& action) {
  const std::size_t colon = action.find(':');
  return colon == std::string::npos ? std::make_pair(action, std::string()) : std::make_pair(action.substr(0, colon), action.substr(colon + 1));
}

// The sentence of a spoken event in a language, or "" when there is none.
inline std::string sentence_of(const Config& config, std::string_view event, std::string_view language) {
  const int index = language_index(language);
  if (index < 0) return "";
  for (const auto& entry : config.spoken)
    if (entry.first == event) return entry.second[static_cast<std::size_t>(index)];
  return "";
}

// The repeats of a spoken alarm: said when it begins, then again every `repeat_every_s` until it has been said `repeat` times in all, and no more while it lasts; when it ends and comes
// back it begins again. Time is given by the caller in milliseconds, so the behaviour is the same on a computer and on the board.
class Repeater {
 public:
  // `active` is true while the alarm lasts. True when it is to be said now.
  bool due(bool active, std::int64_t now_ms, const Settings& settings) {
    if (!active) {
      said_ = 0;
      return false;
    }
    if (said_ >= settings.repeat) return false;
    if (said_ > 0 && now_ms - last_ms_ < static_cast<std::int64_t>(settings.repeat_every_s) * 1000) return false;
    ++said_;
    last_ms_ = now_ms;
    return true;
  }
  // Silences it until it ends: the order "be quiet".
  void silence(const Settings& settings) { said_ = settings.repeat; }

 private:
  int said_ = 0;
  std::int64_t last_ms_ = 0;
};

}  // namespace armor::solarhmi::voice
