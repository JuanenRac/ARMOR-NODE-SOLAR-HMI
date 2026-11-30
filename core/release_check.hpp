// ARMOR-NODE-SOLAR-HMI - looking for a newer release on GitHub: the tag of the latest release, the address of the image of THIS board in it, and which redirects a download may follow.
// Pure: tested on a computer. Nothing is trusted from the answer but the tag (plain digits and dots); the address is built here, never taken from the answer, and the image is installed only if
// core/update_policy.hpp accepts it (signed, this board, newer).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#pragma once
#include <string>
#include <string_view>

#include "semver.hpp"

namespace armor::solarhmi::release_check {

inline constexpr const char* kLatestUrl = "https://api.github.com/repos/JuanenRac/ARMOR-NODE-SOLAR-HMI/releases/latest";
inline constexpr const char* kDownloadBase = "https://github.com/JuanenRac/ARMOR-NODE-SOLAR-HMI/releases/download/";
constexpr std::size_t kMaxTag = 24;

// The value of "tag_name" of the answer of GitHub, or "" when it is missing or is not a plain version (digits and dots, an optional leading "v").
inline std::string tag_of(std::string_view json) {
  const std::string_view key = "\"tag_name\"";
  const std::size_t at = json.find(key);
  if (at == std::string_view::npos) return "";
  std::size_t i = at + key.size();
  while (i < json.size() && (json[i] == ' ' || json[i] == ':')) ++i;
  if (i >= json.size() || json[i] != '"') return "";
  ++i;
  std::string tag;
  while (i < json.size() && json[i] != '"') {
    const char c = json[i++];
    if (!((c >= '0' && c <= '9') || c == '.' || (c == 'v' && tag.empty()))) return "";
    if (tag.size() >= kMaxTag) return "";
    tag += c;
  }
  if (i >= json.size() || !semver::parse(tag).ok) return "";
  return tag;
}

// The tag of a release newer than the one that runs; "" when there is none or the answer says nothing usable.
inline std::string newer_tag(std::string_view json, std::string_view running_version) {
  const std::string tag = tag_of(json);
  if (tag.empty() || !semver::is_newer(tag, running_version)) return "";
  return tag;
}

// Where the image of this board is: `board` is the name of core/update_policy.hpp (board_name), "jc1060-rev3-newpanel-wifi".
inline std::string image_url(std::string_view tag, std::string_view board) {
  return std::string(kDownloadBase) + std::string(tag) + "/armor_solar_hmi-" + std::string(board) + ".bin";
}

// A redirect of a download may only go to https and to the hosts GitHub serves its release files from.
inline bool redirect_allowed(std::string_view url) {
  const std::string_view prefix = "https://";
  if (url.substr(0, prefix.size()) != prefix) return false;
  url.remove_prefix(prefix.size());
  const std::size_t end = url.find_first_of("/?#");
  const std::string_view host = url.substr(0, end);
  if (host.find('@') != std::string_view::npos || host.find(':') != std::string_view::npos) return false;   // no credentials, no odd port
  return host == "github.com" || host == "objects.githubusercontent.com" || host == "release-assets.githubusercontent.com";
}

}  // namespace armor::solarhmi::release_check
