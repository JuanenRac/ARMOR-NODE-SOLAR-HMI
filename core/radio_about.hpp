// ARMOR-NODE-SOLAR-HMI - the facts of the radio chip (ESP32-C6) on the About page of the screen and of the web pages: its firmware, the esp_hosted of the screen, whether they get on,
// the signed update found on the microSD card, the link between them, its Wi-Fi address and whether it joined a network. Only what was already read: nothing here asks the chip, so the page that
// draws them never waits. A value not known (or a build without the radio) is a dash. Pure: tested on a computer.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <string>
#include <vector>

#include "web_board.hpp"

namespace armor::solarhmi::radio {

constexpr const char* kUnknown = "\xE2\x80\x94";   // the em dash: a value not known

// One line of the block: the word of its name and its value. `word`: the value is a word of the texts (screen_text.hpp, panel/text.js) to be translated, not a figure.
struct Fact {
  std::string name, value;
  bool word = false;
};

// How the firmware of the C6 gets on with the screen: "radio_compat_ok" when they speak the same protocol (same version, or only the last number differs), the warning of another
// minor version, and the way to the update for another major version. "" when it is not known (no radio, not started, no answer).
inline std::string compat_word(const std::string& state) {
  if (state == "match" || state == "patch") return "radio_compat_ok";
  if (state == "minor") return "radio_state_minor";
  if (state == "major") return "radio_compat_major";
  return "";
}

// The Wi-Fi link: what the radio is doing, as one word. "" when there is no radio.
inline std::string link_word(const std::string& state, bool joined) {
  if (state == "none") return "";
  if (state == "not_started" || state == "no_answer") return "radio_state_" + state;
  return joined ? "radio_link_joined" : "radio_link_none";
}

// The block, always the same eight lines in the same order. `radio` as last read (radio_ota::seen, with the version of the update on the card), `mac` the address of the Wi-Fi interface
// ("" when not known) and `joined` whether it holds an address on a network.
inline std::vector<Fact> about_facts(const web::Radio& radio, const std::string& mac, bool joined) {
  const bool present = radio.state != "none";
  const auto text = [present](const std::string& value) { return present && !value.empty() ? value : std::string(kUnknown); };
  const auto word_or_dash = [](const std::string& word) { return word.empty() ? Fact{"", kUnknown, false} : Fact{"", word, true}; };
  std::vector<Fact> facts;
  facts.push_back({"about_chip", text("ESP32-C6"), false});
  facts.push_back({"radio_fact_firmware", text(radio.coprocessor), false});
  facts.push_back({"radio_fact_host", text(radio.host), false});
  Fact compat = word_or_dash(present ? compat_word(radio.state) : "");
  compat.name = "radio_fact_compat";
  facts.push_back(compat);
  facts.push_back({"radio_fact_image", text(radio.image), false});
  facts.push_back({"radio_fact_transport", text("SDIO"), false});
  facts.push_back({"radio_fact_mac", text(mac), false});
  Fact link = word_or_dash(link_word(radio.state, joined));
  link.name = "radio_fact_link";
  facts.push_back(link);
  return facts;
}

}  // namespace armor::solarhmi::radio
