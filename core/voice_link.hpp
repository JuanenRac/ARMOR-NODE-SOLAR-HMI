// ARMOR-NODE-SOLAR-HMI - a spoken order on its way: what goes to POST /api/v1/panel/solar/voice of ARMOR-SERVER (the recording and the closed list of phrases of the language) and what
// comes back ({"heard": "..."}). The server only has it written down; what an order does is decided here, by core/voice_orders.hpp, and no order changes the state of anything.
// Nothing here records or sends. NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "json.hpp"
#include "voice_orders.hpp"

namespace armor::solarhmi::voice {

constexpr const char* kPath = "/api/v1/panel/solar/voice";
// The server takes ten seconds at most (16 kHz, 16 bit, one channel).
constexpr std::size_t kMaxAudioBytes = 320000;

// Where a spoken order stands, as the screen tells it.
enum class Stage { kIdle, kRecording, kSending, kDone, kNotUnderstood, kFailed, kOff };

struct Turn {
  Stage stage = Stage::kIdle;
  std::string heard;              // what the server wrote down, once
  std::uint32_t generation = 0;   // goes up with every change, so that the screen acts once
};

// The word of a stage (core/screen_text.hpp); "" when nothing is said.
inline const char* status_key(Stage stage) {
  switch (stage) {
    case Stage::kRecording: return "voice_listening";
    case Stage::kSending: return "voice_sending";
    case Stage::kNotUnderstood: return "voice_unknown";
    case Stage::kFailed: return "voice_failed";
    case Stage::kOff: return "voice_server_off";
    case Stage::kIdle:
    case Stage::kDone: break;
  }
  return "";
}

inline std::string base64(std::string_view data) {
  static const char table[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string out;
  out.reserve((data.size() + 2) / 3 * 4);
  for (std::size_t i = 0; i < data.size(); i += 3) {
    const std::size_t left = data.size() - i;
    std::uint32_t n = static_cast<std::uint32_t>(static_cast<unsigned char>(data[i])) << 16;
    if (left > 1) n |= static_cast<std::uint32_t>(static_cast<unsigned char>(data[i + 1])) << 8;
    if (left > 2) n |= static_cast<std::uint32_t>(static_cast<unsigned char>(data[i + 2]));
    out += table[(n >> 18) & 63];
    out += table[(n >> 12) & 63];
    out += left > 1 ? table[(n >> 6) & 63] : '=';
    out += left > 2 ? table[n & 63] : '=';
  }
  return out;
}

// The header `X-Armor-Grammar` of a language: the closed list of its phrases; "" for an unknown language.
inline std::string grammar_header(const Config& config, std::string_view language) {
  return grammar_of(config, language).empty() ? std::string() : base64(grammar_json(config, language));
}

// How a turn ended: the stage and what was heard. A server without the route, or with it off, is told as such.
inline Stage answer_of(int status, std::string_view body, std::string& heard) {
  heard.clear();
  if (status == 403 || status == 404) return Stage::kOff;
  if (status != 200) return Stage::kFailed;
  json::Value document;
  if (body.size() > 4096 || !json::parse(body, document) || !document.is_object()) return Stage::kFailed;
  const json::Value* text = document.get("heard");
  if (text == nullptr || !text->is_string()) return Stage::kFailed;
  heard = text->text.substr(0, 200);
  return Stage::kDone;
}

}  // namespace armor::solarhmi::voice
