// ARMOR-NODE-SOLAR-HMI - looking for a newer release on GitHub: the tag of the latest release, the address of the image of THIS board in it, and which redirects a download may follow.
// Pure: tested on a computer. Nothing is trusted from the answer but the tag (plain digits and dots); the address is built here, never taken from the answer, and the image is installed only if
// core/update_policy.hpp accepts it (signed, this board, newer).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#pragma once
#include <cstddef>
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

// ---- why a look or a download fails -------------------------------------------------------------------------------------------------
// A file that could not be read must never be told as a file that is wrong: "no answer", "low memory" and "the file is not there" are three different faults with three different
// remedies, and only the third one is a question of the release.

// The stack of the task that looks for a release, in bytes. A TLS connection and the answer of GitHub need more than the 6 KB it had; the install task (a TLS download too) has 10 KB.
inline constexpr int kLookStackBytes = 10 * 1024;
inline constexpr int kInstallStackBytes = 10 * 1024;

// Memory of the chip's internal RAM below which a TLS connection is likely to fail: the total free and the largest free block.
inline constexpr std::size_t kMinFreeInternal = 48 * 1024;
inline constexpr std::size_t kMinLargestBlock = 16 * 1024;
inline bool memory_low(std::size_t free_internal, std::size_t largest_block) { return free_internal < kMinFreeInternal || largest_block < kMinLargestBlock; }

// The buffers of the HTTP client. Its defaults (512 bytes each way) are too small for GitHub: the address a download is redirected to is about a thousand characters long and does not
// fit the request buffer ("Out of buffer"), so the hash file next to an image could never be read. A request above 4 KB goes to the external RAM first, so the roomy header buffer costs no
// internal memory; a board with no external RAM free takes the smallest one that holds the headers.
inline constexpr int kRequestBuffer = 4096;
inline constexpr int kHeaderBufferExternal = 20480;
inline constexpr int kHeaderBufferInternal = 6144;
static_assert(kRequestBuffer >= 2048, "the request buffer must hold the long address GitHub redirects a download to");
inline int header_buffer_size(std::size_t free_external_bytes) {
  return free_external_bytes >= 2u * static_cast<std::size_t>(kHeaderBufferExternal) ? kHeaderBufferExternal : kHeaderBufferInternal;
}

// How long and how often a connection waits for the memory to come back before it tries anyway.
inline constexpr int kMemoryWaitMs = 5000;
inline constexpr int kMemoryWaits = 6;

// The reason a small file could not be read: "low_memory" or "no_answer" when there was no connection, "missing" when the server says there is no such file, "no_answer" for what
// else (a redirect that is not allowed, an error of the server).
inline std::string fetch_failure(bool client_made, bool opened, int status, bool memory_is_low) {
  if (!client_made || !opened) return memory_is_low ? "low_memory" : "no_answer";
  if (status == 404 || status == 410) return "missing";
  return "no_answer";
}

// The reason an image, its hash or its signature is told as: "hash_missing", "sig_missing", "image_missing" when the file is not there; the other reasons as they are.
inline std::string asset_reason(std::string_view failure, std::string_view kind) {
  if (failure == "missing") return std::string(kind) + "_missing";
  return std::string(failure);
}

// Only a fault of the connection can pass by itself.
inline bool worth_retrying(std::string_view failure) { return failure == "no_answer" || failure == "low_memory"; }
inline constexpr int kFetchAttempts = 3;
inline int retry_wait_ms(int attempt) { return attempt <= 0 ? 3000 : attempt == 1 ? 8000 : 15000; }

// The answer of the API of GitHub that is not a release: "http_403" and so on.
inline std::string http_reason(int status) { return "http_" + std::to_string(status); }

// How long a look that failed waits before the next one: 30 s, 1 min, 2 min, 5 min, then 10 min.
inline constexpr int kEveryMs = 24 * 60 * 60 * 1000;
inline int look_wait_ms(int failures) {
  if (failures <= 0) return kEveryMs;
  switch (failures) {
    case 1: return 30 * 1000;
    case 2: return 60 * 1000;
    case 3: return 2 * 60 * 1000;
    case 4: return 5 * 60 * 1000;
    default: return 10 * 60 * 1000;
  }
}

// "35 s", "12 min", "3 h", "2 d"; "" for a time that is not known (negative).
inline std::string age_text(long seconds) {
  if (seconds < 0) return "";
  if (seconds < 60) return std::to_string(seconds) + " s";
  if (seconds < 3600) return std::to_string(seconds / 60) + " min";
  if (seconds < 86400) return std::to_string(seconds / 3600) + " h";
  return std::to_string(seconds / 86400) + " d";
}

// What the line about the last look says: never looked, looked and it worked, or looked and it failed (with the reason).
enum class LookLine { kNever, kOk, kFailed };
inline LookLine look_line(long age_s, std::string_view reason) {
  if (age_s < 0) return LookLine::kNever;
  return reason.empty() ? LookLine::kOk : LookLine::kFailed;
}

}  // namespace armor::solarhmi::release_check
