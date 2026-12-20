// ARMOR-NODE-SOLAR-HMI - reading the QR of a battery label with the front camera: what a code read means for the batteries the screen knows, the steps of the scan view (with its
// time limit), the grey picture made from the camera's raw frame, the exposure that follows the light, and the hand-over of pictures and codes from the camera task to the drawing task.
// The code itself (ARMOR-BAT:<brand>:<serial>) is read by core/battery_code.hpp, the same one that writes the labels; nothing here parses it again.
// Pure: tested on a computer (tests/test_scan_model.cpp). main/camera.cpp drives the sensor, main/scan_ui.cpp draws the view.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "battery_code.hpp"
#include "solar_data.hpp"

namespace armor::solarhmi::scan {

// The frame of the sensor (OV02C10, RAW 1288 x 728) and the grey picture made of it: one grey point for each square of four raw points, so 644 x 364.
constexpr int kSensorWidth = 1288, kSensorHeight = 728;
constexpr int kGreyWidth = kSensorWidth / 2, kGreyHeight = kSensorHeight / 2;
constexpr std::size_t kGreyBytes = static_cast<std::size_t>(kGreyWidth) * kGreyHeight;
// How long the view looks for a label before it gives up and turns the camera off.
constexpr std::int64_t kTimeoutMs = 60000;

// ---- what a code read means -------------------------------------------------------------------------------------------------------------------------

enum class Outcome { kFound, kUnknown, kForeign };

struct Match {
  Outcome outcome = Outcome::kForeign;
  std::size_t battery = 0;   // the stack, as Snapshot::batteries counts them (kFound only)
  int module = 0;            // the number of the battery in it (Module::n, kFound only)
  std::string brand, serial; // as the label says them (kFound and kUnknown)
};

namespace detail {
// Two names of a maker are the same when their letters and digits are, case aside: "Pylontech", "pylontech" and "PYLON-TECH" are one maker; the label may carry an id made of the name.
inline std::string folded(std::string_view name) {
  std::string out;
  for (const char raw : name) {
    char c = raw;
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) out += c;
  }
  return out;
}
// A text read from a code, made safe to draw: anything but printable ASCII (a control byte, a byte that is not text) shows as '?'.
inline std::string shown(std::string_view text) {
  std::string out(text);
  for (char& c : out)
    if (static_cast<unsigned char>(c) < 0x20 || static_cast<unsigned char>(c) > 0x7E) c = '?';
  return out;
}
}  // namespace detail

// The maker the screen knows for a battery of a stack: its own, else the one of the stack. "" when the screen knows none.
inline std::string maker_of(const Battery& stack, const Module& module) { return module.maker.name.empty() ? stack.maker.name : module.maker.name; }

// What a scanned text is. A label whose serial is one of the batteries the screen shows, with the same maker, is found; when the screen does not know the maker of that battery the
// serial alone decides, provided no other battery has it. Any other label of a battery is unknown here (the serials only come to an account that may order a battery), and a text
// that is not a battery label at all is foreign.
inline Match match(std::string_view text, const std::vector<Battery>& stacks) {
  Match result;
  const std::optional<battery_code::BatteryCode> code = battery_code::decode(text);
  if (!code) return result;
  result.outcome = Outcome::kUnknown;
  result.brand = detail::shown(code->brand);
  result.serial = detail::shown(code->serial);
  const std::string brand = detail::folded(code->brand);
  // "unknown" is what a label says when the maker was not known at the time it was printed: it names no maker, so the serial alone decides, provided one battery has it
  const bool no_brand = brand == "unknown";
  int same_serial = 0;
  std::size_t only_battery = 0;
  int only_module = 0;
  int without_maker = 0;
  std::size_t loose_battery = 0;
  int loose_module = 0;
  for (std::size_t b = 0; b < stacks.size(); ++b) {
    for (const Module& module : stacks[b].stack) {
      if (module.serial.empty() || module.serial != code->serial) continue;
      ++same_serial;
      only_battery = b;
      only_module = module.n;
      const std::string maker = detail::folded(maker_of(stacks[b], module));
      if (!maker.empty() && maker == brand) {
        result.outcome = Outcome::kFound;
        result.battery = b;
        result.module = module.n;
        return result;
      }
      if (maker.empty()) {
        ++without_maker;
        loose_battery = b;
        loose_module = module.n;
      }
    }
  }
  if (no_brand && same_serial == 1) {
    result.outcome = Outcome::kFound;
    result.battery = only_battery;
    result.module = only_module;
    return result;
  }
  if (without_maker == 1) {
    result.outcome = Outcome::kFound;
    result.battery = loose_battery;
    result.module = loose_module;
  }
  return result;
}

// ---- the steps of the view ------------------------------------------------------------------------------------------------------------------------

enum class Stage {
  kStarting,   // the camera was asked to start
  kLooking,    // pictures come; no label read yet, or the last one was not one of ours (see last())
  kFound,      // a battery of the screen: the view closes and its page opens
  kTimedOut,   // nothing found in time: the camera is off, the person may look again
  kFailed,     // the camera did not start or stopped: it is off
  kClosed,     // left by the person
};

// The view, step by step. The clock is given in milliseconds from any fixed start. A label of an unknown battery or a foreign code is told while the view keeps looking, so that
// another label can be shown at once; only a battery of the screen, the time limit, a failure or the person end it.
class Session {
 public:
  void start(std::int64_t now_ms) {
    stage_ = Stage::kStarting;
    deadline_ = now_ms + kTimeoutMs;
    last_ = Match{};
    told_ = false;
    reason_.clear();
  }
  void camera_running() {
    if (stage_ == Stage::kStarting) stage_ = Stage::kLooking;
  }
  void camera_failed(std::string reason) {
    if (!camera_wanted()) return;
    stage_ = Stage::kFailed;
    reason_ = std::move(reason);
  }
  // A text the decoder read. Returns what it is; the same unknown or foreign text read again changes nothing.
  const Match& read(std::string_view text, const std::vector<Battery>& stacks, std::int64_t now_ms) {
    if (stage_ != Stage::kLooking && stage_ != Stage::kStarting) return last_;
    if (now_ms >= deadline_) {
      stage_ = Stage::kTimedOut;
      return last_;
    }
    last_ = match(text, stacks);
    told_ = true;
    if (last_.outcome == Outcome::kFound) stage_ = Stage::kFound;
    else stage_ = Stage::kLooking;
    return last_;
  }
  void tick(std::int64_t now_ms) {
    if ((stage_ == Stage::kStarting || stage_ == Stage::kLooking) && now_ms >= deadline_) stage_ = Stage::kTimedOut;
  }
  // After the time limit or a failure: look again, with the whole time again.
  bool again(std::int64_t now_ms) {
    if (stage_ != Stage::kTimedOut && stage_ != Stage::kFailed) return false;
    start(now_ms);
    return true;
  }
  void close() { stage_ = Stage::kClosed; }

  Stage stage() const { return stage_; }
  // Whether the camera should be on now.
  bool camera_wanted() const { return stage_ == Stage::kStarting || stage_ == Stage::kLooking; }
  // The last code read and what it was (told only after a read: `told`).
  const Match& last() const { return last_; }
  bool told() const { return told_; }
  const std::string& reason() const { return reason_; }
  // Whole seconds left before the time limit, rounded up; 0 once it is reached.
  int seconds_left(std::int64_t now_ms) const {
    if (!camera_wanted() || now_ms >= deadline_) return 0;
    return static_cast<int>((deadline_ - now_ms + 999) / 1000);
  }

 private:
  Stage stage_ = Stage::kClosed;
  std::int64_t deadline_ = 0;
  Match last_;
  bool told_ = false;
  std::string reason_;
};

// ---- the picture ------------------------------------------------------------------------------------------------------------------------------------

// The grey picture of a raw (Bayer, 8 bits) frame of `width` x `height`: each grey point is the mean of a square of four raw points, which hold one red, two green and one blue in
// any of the four Bayer orders, so the order does not matter. `mirror` turns it left to right (the preview: the camera looks at the person). `out` holds (width/2) x (height/2).
inline void bayer_to_grey(const std::uint8_t* raw, int width, int height, std::uint8_t* out, bool mirror) {
  const int w = width / 2, h = height / 2;
  for (int y = 0; y < h; ++y) {
    const std::uint8_t* top = raw + static_cast<std::size_t>(2 * y) * static_cast<std::size_t>(width);
    const std::uint8_t* bottom = top + width;
    std::uint8_t* row = out + static_cast<std::size_t>(y) * static_cast<std::size_t>(w);
    for (int x = 0; x < w; ++x) {
      const unsigned sum = static_cast<unsigned>(top[2 * x]) + top[2 * x + 1] + bottom[2 * x] + bottom[2 * x + 1];
      row[mirror ? w - 1 - x : x] = static_cast<std::uint8_t>(sum / 4);
    }
  }
}

// The same picture turned left to right, into another buffer.
inline void mirrored(const std::uint8_t* grey, int width, int height, std::uint8_t* out) {
  for (int y = 0; y < height; ++y) {
    const std::uint8_t* from = grey + static_cast<std::size_t>(y) * static_cast<std::size_t>(width);
    std::uint8_t* to = out + static_cast<std::size_t>(y) * static_cast<std::size_t>(width);
    for (int x = 0; x < width; ++x) to[width - 1 - x] = from[x];
  }
}

// The mean brightness (0..255) of the middle of a grey picture, where the label is held; one point in four is enough.
inline int middle_mean(const std::uint8_t* grey, int width, int height) {
  const int x0 = width / 4, x1 = width - width / 4, y0 = height / 4, y1 = height - height / 4;
  unsigned long sum = 0, count = 0;
  for (int y = y0; y < y1; y += 2)
    for (int x = x0; x < x1; x += 2) {
      sum += grey[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)];
      ++count;
    }
  return count == 0 ? 0 : static_cast<int>(sum / count);
}

// ---- the exposure -----------------------------------------------------------------------------------------------------------------------------------

// What the sensor is told: the exposure in lines of the frame and the step of its gain table (0: no gain). A QR wants black and white apart, not colour: the middle of the picture is
// kept near a mean grey, the exposure first (less noise) and the gain only when the exposure is at its longest; going down, the gain goes first.
struct Exposure {
  int lines = 0;
  int gain = 0;
};
struct ExposureLimits {
  int min_lines = 8, max_lines = 1149;   // OV02C10 at 1288 x 728: 1164 lines a frame, the exposure stops 15 short of it
  int max_gain = 159;                    // the last step of its gain table
  int target = 110, band = 30;           // the mean wanted, and how far from it nothing is changed
};

inline Exposure next_exposure(Exposure now, int mean, const ExposureLimits& limits = ExposureLimits{}) {
  Exposure next{std::clamp(now.lines, limits.min_lines, limits.max_lines), std::clamp(now.gain, 0, limits.max_gain)};
  if (mean < limits.target - limits.band) {
    if (next.lines < limits.max_lines) {
      const int wanted = mean <= 0 ? next.lines * 2 : next.lines * limits.target / mean;
      next.lines = std::clamp(std::max(wanted, next.lines + 1), limits.min_lines, std::min(limits.max_lines, next.lines * 2));
    } else {
      next.gain = std::min(limits.max_gain, next.gain + 8);
    }
  } else if (mean > limits.target + limits.band) {
    if (next.gain > 0) {
      next.gain = std::max(0, next.gain - 8);
    } else {
      const int wanted = next.lines * limits.target / std::max(mean, 1);
      next.lines = std::clamp(std::min(wanted, next.lines - 1), std::max(limits.min_lines, next.lines / 2), limits.max_lines);
    }
  }
  return next;
}

// ---- the hand-over between the camera task and the drawing task -------------------------------------------------------------------------------------

// The camera task posts each preview picture and each text the decoder reads; the drawing task copies the newest picture when it has not shown it yet, and takes each text once.
// A picture is copied under the lock, so neither side ever sees half of one. Texts not taken yet are kept up to kKeptTexts (the oldest goes first).
class Mailbox {
 public:
  static constexpr std::size_t kKeptTexts = 4;

  void post_picture(const std::uint8_t* grey, int width, int height) {
    std::lock_guard<std::mutex> guard(lock_);
    width_ = width;
    height_ = height;
    picture_.assign(grey, grey + static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
    ++number_;
  }
  // Copies the newest picture when its number is not `known` and its size is the one asked; `known` becomes its number.
  bool take_picture(std::uint32_t& known, std::uint8_t* out, int width, int height) {
    std::lock_guard<std::mutex> guard(lock_);
    if (number_ == 0 || number_ == known || width != width_ || height != height_) return false;
    std::copy(picture_.begin(), picture_.end(), out);
    known = number_;
    return true;
  }
  void post_text(std::string text) {
    std::lock_guard<std::mutex> guard(lock_);
    if (texts_.size() >= kKeptTexts) texts_.erase(texts_.begin());
    texts_.push_back(std::move(text));
  }
  bool take_text(std::string& out) {
    std::lock_guard<std::mutex> guard(lock_);
    if (texts_.empty()) return false;
    out = std::move(texts_.front());
    texts_.erase(texts_.begin());
    return true;
  }
  // Everything forgotten and its memory given back (the view is left).
  void clear() {
    std::lock_guard<std::mutex> guard(lock_);
    std::vector<std::uint8_t>().swap(picture_);
    std::vector<std::string>().swap(texts_);
    width_ = height_ = 0;
    number_ = 0;
  }

 private:
  std::mutex lock_;
  std::vector<std::uint8_t> picture_;
  std::vector<std::string> texts_;
  int width_ = 0, height_ = 0;
  std::uint32_t number_ = 0;
};

}  // namespace armor::solarhmi::scan
