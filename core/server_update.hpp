// ARMOR-NODE-SOLAR-HMI - the newer firmware of the screen held by ARMOR-SERVER: the paths that are asked and how the answer is read. No hardware: main/server_firmware.cpp does the
// download. Nothing of the answer is trusted: the image is installed only through the checks of core/update_policy.hpp (signed with the key of the releases for this program and this
// board, and newer than the one that runs).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstddef>
#include <string>
#include <string_view>

#include "json.hpp"
#include "semver.hpp"

namespace armor::solarhmi::serverupdate {

constexpr const char* kPath = "/api/v1/panel/firmware";
constexpr std::size_t kMaxImage = 0x600000;

inline bool plain_word(std::string_view text, std::size_t longest) {
  if (text.empty() || text.size() > longest) return false;
  for (const char c : text)
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '-')) return false;
  return true;
}

// "" when the board or the version cannot go into an address.
inline std::string check_path(std::string_view board, std::string_view version) {
  if (!plain_word(board, 31) || !plain_word(version, 31)) return "";
  return std::string(kPath) + "?board=" + std::string(board) + "&current=" + std::string(version);
}
inline std::string image_path(std::string_view board, std::string_view version) {
  if (!plain_word(board, 31) || !plain_word(version, 31)) return "";
  return std::string(kPath) + "/image?board=" + std::string(board) + "&version=" + std::string(version);
}

struct Offer {
  std::string version;      // "" when there is nothing newer
  std::size_t size = 0;
  std::string signature;    // of the manifest of the image, as 128 hexadecimal digits
};

// "" and an offer (empty when the server holds nothing newer), or "bad_answer".
inline std::string read_offer(std::string_view body, std::string_view running, Offer& out) {
  out = Offer{};
  json::Value document;
  if (!json::parse(body, document) || !document.is_object()) return "bad_answer";
  const json::Value* latest = document.get("latest");
  if (latest == nullptr || !latest->is_object()) return "";   // nothing held for this board
  const std::string version = latest->string_or("version", "");
  if (!plain_word(version, 31) || !semver::parse(version).ok) return "bad_answer";
  if (!semver::is_newer(version, running)) return "";
  const std::string signature = latest->string_or("signature", "");
  const long long size = latest->integer_or("size", 0, 0, static_cast<long long>(kMaxImage));
  if (signature.size() != 128 || size <= 0) return "bad_answer";
  out.version = version;
  out.size = static_cast<std::size_t>(size);
  out.signature = signature;
  return "";
}

// The reason of a status the server answered that is not 200.
inline std::string status_reason(int status) {
  if (status == 0) return "server_no_answer";   // words of their own: "no_answer" is told of GitHub
  if (status == 401) return "server_sign_in";
  if (status == 403) return "server_off";
  if (status == 404) return "server_missing";
  return "http_" + std::to_string(status);
}

}  // namespace armor::solarhmi::serverupdate
