// ARMOR-NODE-SOLAR-HMI - the update of the firmware of the radio chip (ESP32-C6) from the screen, over the same SDIO link it uses for the Wi-Fi: whether the screen warns and offers it,
// the proof of the image before a single byte is sent, and the steps of the update itself against a link that can be a double in the tests. Nothing here starts by itself: a person asks
// for it, on the glass or in the web pages, and confirms it. Pure: tested on a computer.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// The screen carries no image of the C6. A newer one is put on the microSD card by the person who looks after the screen: the folder /armor-radio holds the image and its card
// (radio-c6.json), which names the image, its size, its SHA-256 and its version and carries the Ed25519 signature, with the key of the A.R.M.O.R. firmware releases (core/fw_trust.hpp),
// of the manifest of that image (the same text a release signs: project, board, version and hash). Nothing is offered unless that signature verifies AND the version on the card is
// newer than the one the C6 says it runs; the screen still proves the bytes (size, SHA-256, chip, version inside the image) before the radio is touched.
// The update writes the slot of the C6 that does not run; the C6 starts from it only after the whole image was written and checked by the C6 itself. A cut before that leaves the C6
// with the firmware it had.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

#include "ed25519_verify.hpp"
#include "fw_trust.hpp"
#include "hmac_sha256.hpp"
#include "json.hpp"
#include "semver.hpp"

namespace armor::solarhmi::radio {

// The image the screen may send, as proved from the card (pinned_of). size 0: nothing was proved, and the update is not offered.
struct Pinned {
  const char* version = "";   // "3.2.0": what the C6 says of itself after the update, and the version inside the image
  std::size_t size = 0;
  const char* sha256 = "";    // 64 lowercase hexadecimal digits
  const char* file = "";      // the name of the image in the folder of the card
};

// ---- the card of the image kept on the microSD card ----

constexpr const char* kCardFolder = "/armor-radio";
constexpr const char* kCardFile = "radio-c6.json";
constexpr const char* kProject = "armor-solar-radio-c6";   // the project the manifest names
constexpr const char* kBoard = "esp32c6";                  // the chip the image is for
constexpr std::size_t kMaxCardText = 2048;                 // a card is a few lines
constexpr std::size_t kMaxImageBytes = 2u * 1024u * 1024u;  // the slot of the C6 holds no more

struct Card {
  std::string project, board, version, sha256, file, signature;
  std::size_t size = 0;
};

// A name of a file inside the folder: letters, digits, dot, dash and underscore only, no folder part, not a hidden file.
inline bool card_file_ok(const std::string& name) {
  if (name.empty() || name.size() > 64 || name[0] == '.') return false;
  for (const char c : name)
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '_')) return false;
  return true;
}

inline bool lower_hex64(const std::string& text) {
  if (text.size() != 64) return false;
  for (const char c : text)
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
  return true;
}

// The card as the text of radio-c6.json: {"project","board","version","sha256","size","file","signature"}. False for anything that is not exactly that shape.
inline bool parse_card(const std::string& text, Card& out) {
  out = Card{};
  if (text.empty() || text.size() > kMaxCardText) return false;
  json::Value document;
  if (!json::parse(text, document) || !document.is_object()) return false;
  Card card;
  card.project = document.string_or("project", "");
  card.board = document.string_or("board", "");
  card.version = document.string_or("version", "");
  card.sha256 = document.string_or("sha256", "");
  card.file = document.string_or("file", "");
  card.signature = document.string_or("signature", "");
  card.size = static_cast<std::size_t>(document.integer_or("size", 0, 0, static_cast<long long>(kMaxImageBytes)));
  if (card.project != kProject || card.board != kBoard || !semver::parse(card.version).ok || !lower_hex64(card.sha256) || !card_file_ok(card.file) || card.size == 0) return false;
  if (card.signature.size() != 128) return false;
  out = card;
  return true;
}

enum class Verdict {
  kReady,           // signed by the key, and newer than what the C6 runs: it may be offered
  kBadCard,         // the card is not a card of this kind
  kBadSignature,    // the signature is not the key's, or does not cover what the card says
  kNotNewer,        // signed, but the C6 already runs this version or a newer one
  kUnknownRunning,  // the C6 does not say its version, so nothing can be compared
};

// The code the pages use for a verdict (web::Radio::card; their words are rc_<code>): "" when it is ready.
inline const char* verdict_word(Verdict verdict) {
  switch (verdict) {
    case Verdict::kReady: return "";
    case Verdict::kBadCard: return "bad";
    case Verdict::kBadSignature: return "sign";
    case Verdict::kNotNewer: return "same";
    case Verdict::kUnknownRunning: return "unknown";
  }
  return "bad";
}

// Whether the signature of the card is the one of `key` over its manifest.
inline bool card_signature_ok(const Card& card, const std::uint8_t key[32]) {
  std::uint8_t signature[64];
  if (!fw_trust::parse_signature(card.signature, signature)) return false;
  for (const std::string* part : {&card.project, &card.board, &card.version, &card.sha256})
    for (const char c : *part)
      if (c == '|' || c == ' ' || c == '\n' || c == '\r' || c == '\t') return false;
  const std::string message = fw_trust::manifest_text(card.project, card.board, card.version, card.sha256);
  return ed25519::verify(signature, reinterpret_cast<const std::uint8_t*>(message.data()), message.size(), key);
}

// What the card allows, given the version the C6 says it runs ("" when it does not say). The signature is judged first: a card that is not signed is never read any further.
inline Verdict judge(const Card& card, const std::string& running, const std::uint8_t key[32] = fw_trust::kPublicKey) {
  if (card.project != kProject || card.board != kBoard || card.size == 0) return Verdict::kBadCard;
  if (!card_signature_ok(card, key)) return Verdict::kBadSignature;
  if (running.empty() || !semver::parse(running).ok) return Verdict::kUnknownRunning;
  if (!semver::is_newer(card.version, running)) return Verdict::kNotNewer;
  return Verdict::kReady;
}

// The image the update may send, from a card that was judged ready. The pointers are into `card`, which has to outlive it.
inline Pinned pinned_of(const Card& card) { return Pinned{card.version.c_str(), card.size, card.sha256.c_str(), card.file.c_str()}; }

// ---- the warning and the offer ----

// The verdict of core/web_board.hpp (radio_verdict and the states before it) that the screen warns about on its own: another major version speaks another protocol.
inline bool should_warn(const std::string& state) { return state == "major"; }

// Whether the button is offered: a build with the radio, and a card on the microSD card that was judged ready (signed, and newer than what the C6 runs). Never otherwise.
inline bool may_offer(const std::string& state, bool card_ready) { return state != "none" && card_ready; }

// ---- the proof of the image ----

enum class ImageError { kNone, kNoImage, kSize, kHash, kHeader, kChip, kDescription, kVersion };

inline const char* image_error_word(ImageError error) {
  switch (error) {
    case ImageError::kNone: return "";
    case ImageError::kNoImage: return "radio_no_image";
    case ImageError::kSize: return "radio_bad_size";
    case ImageError::kHash: return "radio_bad_hash";
    case ImageError::kHeader:
    case ImageError::kChip:
    case ImageError::kDescription:
    case ImageError::kVersion: return "radio_bad_image";
  }
  return "radio_bad_image";
}

constexpr std::uint8_t kImageMagic = 0xE9;             // the first byte of every ESP-IDF image
constexpr std::uint16_t kChipEsp32C6 = 0x000D;         // the chip of the image header (esp_chip_id_t)
constexpr std::uint32_t kDescriptionMagic = 0xABCD5432u;
constexpr std::size_t kDescriptionAt = 24 + 8;        // after the image header and the header of the first segment
constexpr std::size_t kVersionAt = kDescriptionAt + 16;
constexpr std::size_t kSmallest = kVersionAt + 32;

inline std::uint32_t little32(const std::uint8_t* at) { return at[0] | (at[1] << 8) | (static_cast<std::uint32_t>(at[2]) << 16) | (static_cast<std::uint32_t>(at[3]) << 24); }

// The version written inside an image (esp_app_desc_t), "" when the image is too short to hold one.
inline std::string image_version(const std::uint8_t* data, std::size_t size) {
  if (data == nullptr || size < kSmallest || little32(data + kDescriptionAt) != kDescriptionMagic) return "";
  const char* text = reinterpret_cast<const char*>(data + kVersionAt);
  std::size_t length = 0;
  while (length < 32 && text[length] != '\0') ++length;
  return std::string(text, length);
}

inline std::string hex_of(const hash::Digest& digest) { return hash::to_hex(digest); }

// The bytes to send against what the build fixed: the size first (cheap), then the SHA-256 of all of them, then what the image says of itself.
inline ImageError check_image(const std::uint8_t* data, std::size_t size, const Pinned& pinned) {
  if (pinned.size == 0 || pinned.sha256 == nullptr || std::strlen(pinned.sha256) != 64) return ImageError::kNoImage;
  if (data == nullptr || size != pinned.size) return ImageError::kSize;
  hash::Sha256 sha;
  sha.update(data, size);
  if (hex_of(sha.finish()) != pinned.sha256) return ImageError::kHash;
  // a fixed hash of a wrong file would still be refused here: these are the facts the C6 checks too
  if (size < kSmallest || data[0] != kImageMagic) return ImageError::kHeader;
  if (static_cast<std::uint16_t>(data[12] | (data[13] << 8)) != kChipEsp32C6) return ImageError::kChip;
  if (little32(data + kDescriptionAt) != kDescriptionMagic) return ImageError::kDescription;
  if (image_version(data, size) != pinned.version) return ImageError::kVersion;
  return ImageError::kNone;
}

// ---- the update ----

// The link to the C6 (esp_hosted on the board, a double in the tests). Each call blocks until the C6 answered or the link gave up.
class Link {
 public:
  virtual ~Link() = default;
  virtual bool version(std::uint32_t out[3]) = 0;   // what the C6 says it runs
  virtual bool begin() = 0;
  virtual bool write(const std::uint8_t* data, std::size_t size) = 0;
  virtual bool end() = 0;        // the C6 checks the whole image it received
  virtual bool activate() = 0;   // the C6 sets it to start (firmware 2.6.0 and later; older ones do it at end)
};

// A C6 from 2.6.0 on starts the new image only when it is told to; an older one does it at the end of the writing, and does not know the call.
inline bool needs_activate(const std::uint32_t v[3]) { return v[0] > 2 || (v[0] == 2 && v[1] >= 6); }

enum class Step { kIdle, kReading, kChecking, kAsking, kBegin, kWriting, kEnding, kActivating, kDone, kFailed };

inline const char* step_name(Step step) {
  switch (step) {
    case Step::kIdle: return "idle";
    case Step::kReading: return "reading";
    case Step::kChecking: return "checking";
    case Step::kAsking: return "asking";
    case Step::kBegin: return "begin";
    case Step::kWriting: return "writing";
    case Step::kEnding: return "ending";
    case Step::kActivating: return "activating";
    case Step::kDone: return "done";
    case Step::kFailed: return "failed";
  }
  return "idle";
}

struct Progress {
  Step step = Step::kIdle;
  std::size_t sent = 0, total = 0;
  std::string reason;   // when failed: a word of the screen and the web ("radio_bad_hash", "radio_write"...)
};

constexpr std::size_t kChunk = 1024;   // bytes of one write; the library allows more, a smaller one keeps every call short

// What `run` is told along the way (the board stores it for the screen and the web pages).
class Watcher {
 public:
  virtual ~Watcher() = default;
  virtual void at(const Progress& progress) = 0;
};

// The whole update of `data`, the image carried inside the firmware. The image is proved before the link is used at all; once the writing began, a failure closes the session so that the C6
// throws the half image away, and nothing is set to start. Returns the last progress: kDone when the C6 has the new image set to start (the screen then restarts, which resets the
// C6 too), kFailed with the reason otherwise. `chunk` is 0 for kChunk.
inline Progress run(Link& link, const std::uint8_t* data, std::size_t size, const Pinned& pinned, Watcher* watcher, std::size_t chunk = 0) {
  Progress p;
  p.total = size;
  const auto tell = [&] {
    if (watcher != nullptr) watcher->at(p);
  };
  const auto fail = [&](const char* reason) {
    p.step = Step::kFailed;
    p.reason = reason;
    tell();
    return p;
  };
  if (chunk == 0 || chunk > kChunk) chunk = kChunk;
  p.step = Step::kChecking;
  tell();
  const ImageError error = check_image(data, size, pinned);
  if (error != ImageError::kNone) return fail(image_error_word(error));
  p.step = Step::kAsking;
  tell();
  std::uint32_t running[3] = {0, 0, 0};
  // nothing is sent unless the C6 says what it runs and the image is newer than that: an equal or an older image is never written
  if (!link.version(running)) return fail("radio_card_unknown");
  if (!semver::is_newer(pinned.version, std::to_string(running[0]) + "." + std::to_string(running[1]) + "." + std::to_string(running[2]))) return fail("radio_not_needed");
  p.step = Step::kBegin;
  tell();
  if (!link.begin()) return fail("radio_begin");
  p.step = Step::kWriting;
  tell();
  while (p.sent < size) {
    const std::size_t now = size - p.sent < chunk ? size - p.sent : chunk;
    if (!link.write(data + p.sent, now)) {
      link.end();   // the C6 drops what it got: an image that does not check is never set to start
      return fail("radio_write");
    }
    p.sent += now;
    tell();
  }
  p.step = Step::kEnding;
  tell();
  if (!link.end()) return fail("radio_end");
  if (needs_activate(running)) {
    p.step = Step::kActivating;
    tell();
    if (!link.activate()) return fail("radio_activate");
  }
  p.step = Step::kDone;
  tell();
  return p;
}

}  // namespace armor::solarhmi::radio
