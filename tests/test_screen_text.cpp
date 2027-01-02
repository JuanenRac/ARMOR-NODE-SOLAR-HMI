// ARMOR-NODE-SOLAR-HMI host tests - the words of the screen: every key in the eight languages, no key twice.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <set>
#include <string>

#include "check.hpp"
#include "screen_model.hpp"
#include "screen_text.hpp"

using namespace armor::solarhmi;

int main() {
  std::set<std::string> keys;
  for (const text::Row& row : text::kRows) {
    CHECK(keys.insert(std::string(row.key)).second);
    for (const std::string_view value : row.text) CHECK(!value.empty());
  }
  CHECK(text::kRowCount == keys.size());
  CHECK(text::effective_language("pt") == "pt");
  CHECK(text::effective_language("xx") == "en");
  CHECK(text::word("back", "es") == "Volver");
  CHECK(text::language_name("es") == "Español" && text::language_name("ja") == "日本語" && text::language_name("zh") == "中文" && text::language_name("xx") == "xx");
  CHECK(text::word("back", "nothing") == "Back");
  CHECK(text::word("no_such_key", "es") == "no_such_key");

  // every key the model can answer has a row
  for (const char* mode : {"power_on", "standby", "line", "battery", "fault", "power_saving", "shutdown", "bypass", "charging", "hybrid", "eco", "battery_test", "something else"}) CHECK(text::known_key(mode_key(mode)));
  for (const WriteBlock block : {WriteBlock::kNotFromScreen, WriteBlock::kServerOff, WriteBlock::kNoPermission, WriteBlock::kAccountNoPin, WriteBlock::kNoServer, WriteBlock::kOldData, WriteBlock::kExample,
                                 WriteBlock::kNoPin})
    CHECK(text::known_key(block_key(block)));
  for (const double watts : {-100.0, 0.0, 100.0}) CHECK(text::known_key(flow_key(watts)));
  CHECK(text::known_key(flow_key(std::nullopt)));
  for (const Level level : {Level::kOk, Level::kWarn, Level::kAlarm, Level::kFault}) CHECK(text::known_key(mark_of(level).word));
  for (const char* key : {"bms_fault", "bms_protect", "bms_notice", "left_out", "deduced"}) CHECK(text::known_key(key));

  // the reasons an update or a look failed are told in every language, and a code with no text is still shown as the code
  for (const char* code : {"no_answer", "no_connect", "redirect_refused", "low_memory", "hash_missing", "sig_missing", "image_missing", "no_published_hash", "bad_answer"}) {
    CHECK(text::known_key(std::string("reason_") + code));
    for (const std::string_view language : text::kLanguages) CHECK(text::reason_text(code, language) != code);
  }
  CHECK(text::reason_text("some_new_code", "es") == "some_new_code");   // one with no words is shown as it came, so that it can be searched for
  CHECK(text::reason_text("http_403", "de") == "GitHub antwortete mit HTTP 403");   // a status with no words of its own is told as such, in every language
  CHECK(text::reason_text("http_500", "en") == "GitHub answered HTTP 500" && text::reason_text("http_502", "es") == "GitHub respondió HTTP 502");
  for (const std::string_view language : text::kLanguages) CHECK(text::reason_text("http_503", language).find("503") != std::string::npos && text::reason_text("http_503", language) != "http_503");
  CHECK(text::reason_text("http_9", "en") == "http_9" && text::reason_text("http_x", "en") == "http_x");
  CHECK(text::reason_text("no_connect", "es") == "no se pudo conectar con GitHub" && text::reason_text("redirect_refused", "es") == "redirección no permitida");
  CHECK(text::reason_text("no_connect", "en") != text::reason_text("no_answer", "en") && text::reason_text("redirect_refused", "en") != text::reason_text("no_answer", "en"));
  CHECK(text::reason_text("no_answer", "es") == "GitHub no responde");
  CHECK(text::reason_text("hash_missing", "en") == "hash file missing");
  CHECK(text::reason_text("low_memory", "en") != text::reason_text("no_answer", "en"));   // not told as one another
  // the source priorities of an inverter are told with the words of Studio and the phone apps
  CHECK(text::word("x_output_priority", "en") == "Output source priority");
  CHECK(text::word("opri_utility_first", "en") == "Grid first" && text::word("opri_sbu", "en") == "Solar, then battery, then grid");
  CHECK(text::word("opri_sbu", "es") == "Sol, luego batería, luego red");
  // filling the values of a text
  CHECK(text::fill("a {} b", "X") == "a X b");
  CHECK(text::fill("{} then {}", "1", "2") == "1 then 2");
  CHECK(text::fill("{} then {}", "1").empty() == false && text::fill("{} then {}", "1") == "1 then ");
  CHECK(text::fill("no value", "X") == "no value");
  CHECK(text::fill("{", "X") == "{" && text::fill("a{b}", "X") == "a{b}");
  // the line about the last look
  CHECK(text::look_sentence(-1, "", "en") == "Has not looked at GitHub yet");
  CHECK(text::look_sentence(-1, "no_answer", "en") == "Has not looked at GitHub yet");
  CHECK(text::look_sentence(720, "", "en") == "Looked at GitHub 12 min ago");
  CHECK(text::look_sentence(720, "no_answer", "en") == "Look at GitHub failed 12 min ago: no answer from GitHub");
  CHECK(text::look_sentence(45, "low_memory", "es") == "La consulta a GitHub falló hace 45 s: falta memoria libre");
  CHECK(text::look_sentence(7200, "http_403", "en") == "Look at GitHub failed 2 h ago: GitHub answered HTTP 403");
  for (const std::string_view language : text::kLanguages) {
    for (const long age : {0L, 100L, 5000L, 200000L}) {
      const std::string ok = text::look_sentence(age, "", language), bad = text::look_sentence(age, "low_memory", language);
      CHECK(!ok.empty() && !bad.empty() && ok != bad);
      CHECK(ok.find('{') == std::string::npos && bad.find('{') == std::string::npos);   // every value was filled in
      CHECK(bad.find(text::reason_text("low_memory", language)) != std::string::npos);
    }
    CHECK(!text::look_sentence(-1, "", language).empty());
  }
  FINISH("test_screen_text");
}
