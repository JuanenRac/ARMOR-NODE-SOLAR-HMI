// ARMOR-NODE-SOLAR-HMI - looking for a newer release on GitHub: the tag of the latest release, the address of the image of THIS board in it, and which redirects a download may follow.
// Pure: tested on a computer. Nothing is trusted from the answer but the tag (plain digits and dots); the address is built here, never taken from the answer, and the image is installed only if
// core/update_policy.hpp accepts it (signed, this board, newer).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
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

// The longest address a redirect may carry. The signed address of a release file (release-assets.githubusercontent.com) is about 1100 characters; the request buffer below holds the
// request line and the headers around it with room to spare.
constexpr std::size_t kMaxRedirectUrl = 3072;

// How many redirects a download follows (the first address, then at most three more).
inline constexpr int kMaxRedirects = 3;

// The part of an address between "https://" and the first "/", "?" or "#": the host, as it is written ("" when it is not an https address). Never the path or the query: the query of a
// release file carries a signed token that has no place in a log.
inline std::string_view host_of(std::string_view url) {
  const std::string_view prefix = "https://";
  if (url.substr(0, prefix.size()) != prefix) return {};
  url.remove_prefix(prefix.size());
  return url.substr(0, url.find_first_of("/?#"));
}

// A redirect of a download may only go to https and to the hosts GitHub serves its release files from, with an address that fits the request buffer.
inline bool redirect_allowed(std::string_view url) {
  if (url.size() > kMaxRedirectUrl) return false;
  const std::string_view host = host_of(url);
  if (host.empty()) return false;
  if (host.find('@') != std::string_view::npos || host.find(':') != std::string_view::npos) return false;   // no credentials, no odd port
  return host == "github.com" || host == "objects.githubusercontent.com" || host == "release-assets.githubusercontent.com";
}

// The "Location" header of an answer, collected one header at a time as the HTTP client reports them (the client gives the headers of a RESPONSE only through its event handler, never through
// a getter). The name is compared without regard to case; the first "Location" decides and a repeated one is ignored; a value longer than kMaxRedirectUrl is dropped (never cut, a cut
// address would lead somewhere else) and counts as given but empty.
struct LocationCatcher {
  std::string location;   // the address, "" when none came or it was too long
  bool seen = false;      // a "Location" header came (even a refused one)
  bool too_long = false;  // it came and was longer than kMaxRedirectUrl

  void offer(std::string_view key, std::string_view value) {
    constexpr std::string_view name = "location";
    if (seen || key.size() != name.size()) return;
    for (std::size_t i = 0; i < name.size(); ++i) {
      const char c = key[i];
      if ((c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c) != name[i]) return;
    }
    seen = true;
    if (value.size() > kMaxRedirectUrl) {
      too_long = true;
      return;
    }
    location.assign(value);
  }
};

// The statuses that say "ask there instead".
inline bool is_redirect(int status) { return status == 301 || status == 302 || status == 303 || status == 307 || status == 308; }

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
static_assert(kRequestBuffer >= static_cast<int>(kMaxRedirectUrl) + 512, "the request buffer must hold the longest redirect address plus the request line and the headers");
inline int header_buffer_size(std::size_t free_external_bytes) {
  return free_external_bytes >= 2u * static_cast<std::size_t>(kHeaderBufferExternal) ? kHeaderBufferExternal : kHeaderBufferInternal;
}

// How long and how often a connection waits for the memory to come back before it tries anyway.
inline constexpr int kMemoryWaitMs = 5000;
inline constexpr int kMemoryWaits = 6;

// The reason a small file could not be read, each one a different fault with a different remedy:
//   "low_memory"        there was no connection and the internal memory was short;
//   "no_connect"        there was no connection (no client, or the connection did not open: the network, the name, the certificate);
//   "no_answer"         the connection opened and nothing readable came back (no status);
//   "redirect_refused"  the server said "ask there" and that address is not one a download may follow (or none was given);
//   "missing"           the server says there is no such file (404, 410);
//   "http_NNN"          any other status of the server.
// The answer of GitHub that is not what was asked for: "http_403" and so on.
inline std::string http_reason(int status) { return "http_" + std::to_string(status); }
inline std::string fetch_failure(bool client_made, bool opened, int status, bool memory_is_low) {
  if (!client_made || !opened) return memory_is_low ? "low_memory" : "no_connect";
  if (status == 404 || status == 410) return "missing";
  if (status <= 0) return "no_answer";
  if (is_redirect(status)) return "redirect_refused";
  return http_reason(status);
}

// The reason an image, its hash or its signature is told as: "hash_missing", "sig_missing", "image_missing" when the file is not there; the other reasons as they are.
inline std::string asset_reason(std::string_view failure, std::string_view kind) {
  if (failure == "missing") return std::string(kind) + "_missing";
  return std::string(failure);
}

// The status a reason of the form "http_NNN" carries, 0 for any other text.
inline int http_status_of(std::string_view reason) {
  const std::string_view prefix = "http_";
  if (reason.substr(0, prefix.size()) != prefix || reason.size() == prefix.size() || reason.size() > prefix.size() + 3) return 0;
  int status = 0;
  for (const char c : reason.substr(prefix.size())) {
    if (c < '0' || c > '9') return 0;
    status = status * 10 + (c - '0');
  }
  return status >= 100 && status <= 599 ? status : 0;
}

// Only a fault of the connection or of the server's side can pass by itself; a refused redirect or an answer such as 403 does not.
inline bool worth_retrying(std::string_view failure) {
  if (failure == "no_answer" || failure == "no_connect" || failure == "low_memory") return true;
  const int status = http_status_of(failure);
  return status >= 500 && status <= 599;
}
inline constexpr int kFetchAttempts = 3;
inline int retry_wait_ms(int attempt) { return attempt <= 0 ? 3000 : attempt == 1 ? 8000 : 15000; }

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
