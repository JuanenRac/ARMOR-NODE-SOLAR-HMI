// ARMOR-NODE-SOLAR-HMI - the update of the firmware of the radio chip (ESP32-C6) from the screen, over the same SDIO link it uses for the Wi-Fi: whether the screen warns and offers it,
// the proof of the image before a single byte is sent, and the steps of the update itself against a link that can be a double in the tests. Nothing here starts by itself: a person asks
// for it, on the glass or in the web pages, and confirms it. Pure: tested on a computer.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
//
// The image is the one of solar_wifi/radio_c6, built for the ESP32-C6 of this board with the same esp_hosted as the screen. Its size, SHA-256 and version are fixed in core/radio_image.hpp
// when the screen is built (tools/pin_radio_image.py), and the build of the screen carries that very file (solar_wifi/CMakeLists.txt stops when it differs); the screen still proves the bytes before the radio is touched.
// The update writes the slot of the C6 that does not run; the C6 starts from it only after the whole image was written and checked by the C6 itself. A cut before that leaves the C6
// with the firmware it had.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

#include "hmac_sha256.hpp"

namespace armor::solarhmi::radio {

// The image the screen may send, as fixed by the build. size 0: no image was fixed, and the update is not offered.
struct Pinned {
  const char* version = "";   // "3.1.0": what the C6 says of itself after the update, and the version inside the image
  std::size_t size = 0;
  const char* sha256 = "";    // 64 lowercase hexadecimal digits
  const char* file = "";      // the name of the image in solar_wifi/radio_c6/prebuilt, embedded in the Wi-Fi build
};

// ---- the warning and the offer ----

// The verdict of core/web_board.hpp (radio_verdict and the states before it) that the screen warns about on its own: another major version speaks another protocol.
inline bool should_warn(const std::string& state) { return state == "major"; }

// Whether the button is offered: a build with the radio and an image fixed, and a C6 that does not already say the version of that image. A C6 that did not say its version (or
// whose radio was not started) may be updated too: the update asks it again first.
inline bool may_offer(const std::string& state, const std::string& coprocessor, const Pinned& pinned) {
  if (pinned.size == 0 || state == "none") return false;
  return coprocessor != pinned.version;
}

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
  const bool known = link.version(running);
  if (known && std::to_string(running[0]) + "." + std::to_string(running[1]) + "." + std::to_string(running[2]) == pinned.version) return fail("radio_not_needed");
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
  // a C6 that did not say its version is asked to start the image anyway: one that does not know the call has already set it at the end
  if (!known || needs_activate(running)) {
    p.step = Step::kActivating;
    tell();
    if (!link.activate() && known) return fail("radio_activate");
  }
  p.step = Step::kDone;
  tell();
  return p;
}

}  // namespace armor::solarhmi::radio
