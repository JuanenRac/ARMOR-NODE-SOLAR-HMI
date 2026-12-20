// ARMOR-NODE-SOLAR-HMI - what the screen reads of the battery notices the server keeps: the answer of GET /api/v1/panel/solar/notices (the battery alarms whose cause has not ended, the most
// serious first, at most 32, with how many there are and how many are not listed), and the words that tell one. Read only: nothing here acknowledges or silences a notice. Nothing here draws.
// A notice the server says is `silenced` or `known` is shown quietly (no colour of alarm); one that is `new` is the one a person should look at.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "json.hpp"
#include "screen_text.hpp"

namespace armor::solarhmi {

// The most notices one answer may hold (the server gives 32 at most): a guard.
constexpr std::size_t kMaxNotices = 32;

enum class NoticeQuiet { kNew, kKnown, kSilenced };

struct Notice {
  std::string code;        // the server's code, as `solar_battery_low`
  std::string severity;    // critical, high or warning
  std::string equipment;   // "node/device"
  int module = 0;          // 0: the notice is not about one battery module
  bool acknowledged = false;
  NoticeQuiet quiet = NoticeQuiet::kNew;
};

struct Notices {
  std::vector<Notice> list;    // the most serious first, as the server sends them
  std::size_t count = 0;       // how many open notices the server says there are (the listed ones and the others)
  std::size_t omitted = 0;     // how many are not listed
  bool known = false;          // an answer was read (false: the server was not asked or did not answer, which is not "no notices")
  std::size_t skipped = 0;     // entries that could not be read
};

enum class NoticesError { kNone, kTooBig, kNotJson, kShape };

namespace detail {

inline bool plain_text(const std::string& text, std::size_t longest) {
  if (text.empty() || text.size() > longest) return false;
  for (const char c : text)
    if (static_cast<unsigned char>(c) < 0x20 || static_cast<unsigned char>(c) == 0x7F) return false;
  return true;
}

inline std::size_t count_in(const json::Value& object, std::string_view name) {
  const json::Value* member = object.get(name);
  if (member == nullptr || !member->is_number() || !(member->number >= 0) || member->number > 1e6) return 0;
  return static_cast<std::size_t>(member->number);
}

}  // namespace detail

// Reads one answer. On any error `out` is left empty and not known: half an answer is never shown. An entry that is not an object, has no code or no source is skipped (and counted);
// beyond the limit the rest are counted as not listed.
inline NoticesError read_notices(std::string_view text, Notices& out) {
  out = Notices{};
  if (text.size() > json::kMaxText) return NoticesError::kTooBig;
  json::Value document;
  if (!json::parse(text, document)) return NoticesError::kNotJson;
  const json::Value* items = document.get("notices");
  if (!document.is_object() || items == nullptr || !items->is_array()) return NoticesError::kShape;
  for (const json::Value& item : items->items) {
    if (out.list.size() >= kMaxNotices) { ++out.skipped; continue; }
    const json::Value* source = item.is_object() ? item.get("source") : nullptr;
    Notice notice;
    notice.code = item.is_object() ? item.string_or("code", "") : "";
    notice.severity = item.is_object() ? item.string_or("severity", "") : "";
    notice.equipment = source != nullptr && source->is_object() ? source->string_or("id", "") : "";
    if (!detail::plain_text(notice.code, 64) || !detail::plain_text(notice.equipment, 100)) { ++out.skipped; continue; }
    const double module = item.number_or("module", 0);
    notice.module = module >= 1 && module <= 32 ? static_cast<int>(module) : 0;
    notice.acknowledged = item.bool_or("acknowledged", false);
    const std::string quiet = item.string_or("quiet", "new");
    notice.quiet = quiet == "silenced" ? NoticeQuiet::kSilenced : quiet == "known" ? NoticeQuiet::kKnown : NoticeQuiet::kNew;
    out.list.push_back(std::move(notice));
  }
  out.count = detail::count_in(document, "count");
  if (out.count < out.list.size()) out.count = out.list.size();
  out.omitted = detail::count_in(document, "omitted");
  out.known = true;
  return NoticesError::kNone;
}

// A fault of the battery's electronics is never discreet: silencing its battery does not quieten it.
inline bool notice_electronics_fault(const Notice& notice) { return notice.code == "solar_battery_fault"; }

// Whether a line calls for attention: new, or a fault of the electronics, and nobody has acknowledged it.
inline bool notice_loud(const Notice& notice) { return !notice.acknowledged && (notice.quiet == NoticeQuiet::kNew || notice_electronics_fault(notice)); }

// How many notices call for a look: those that are new and not acknowledged (the ones the server calls known or silenced are listed but quiet).
inline std::size_t notices_new(const Notices& notices) {
  std::size_t count = 0;
  for (const Notice& notice : notices.list)
    if (notice_loud(notice)) ++count;
  return count;
}

// The key of the text of a server code (core/screen_text.hpp); a code the screen has no words for is told as "a battery notice".
inline const char* notice_key(std::string_view code) {
  struct Pair { const char* code; const char* key; };
  static const Pair pairs[] = {{"solar_battery_alarm", "battery_alarm"},    {"solar_battery_low", "charge_low"},          {"solar_cells_unbalanced", "spread_high"},
                               {"solar_battery_hot", "temp_out"},           {"solar_battery_cold", "temp_out"},          {"solar_battery_overvoltage", "nc_overvoltage"},
                               {"solar_cell_soh_abnormal", "nc_cell_abnormal"}, {"solar_module_overcurrent", "nc_overcurrent"}, {"solar_counter_rose", "nc_counter"},
                               {"solar_battery_worn", "nc_worn"},           {"solar_battery_fault", "nc_fault"},
                               {"solar_cells_balancing_long", "nc_balancing"}};
  for (const Pair& pair : pairs)
    if (code == pair.code) return pair.key;
  return "nc_other";
}

// "bank1 · Battery 3" (the equipment without its node, and the module when there is one).
inline std::string notice_where(const Notice& notice, std::string_view language) {
  const std::size_t slash = notice.equipment.find('/');
  std::string out = slash == std::string::npos ? notice.equipment : notice.equipment.substr(slash + 1);
  if (notice.module > 0) out += " \xC2\xB7 " + std::string(text::word("module", language)) + " " + std::to_string(notice.module);
  return out;
}

inline std::string notice_what(const Notice& notice, std::string_view language) { return std::string(text::word(notice_key(notice.code), language)); }

// The word of how loudly it is told: new, known or silenced.
inline std::string notice_mark(const Notice& notice, std::string_view language) {
  const char* key = notice_electronics_fault(notice) ? "notice_new" : notice.quiet == NoticeQuiet::kSilenced ? "notice_silenced" : notice.quiet == NoticeQuiet::kKnown ? "notice_known" : "notice_new";
  return std::string(text::word(key, language));
}

// "Battery notices of the server: 3 (1 not shown)".
inline std::string notices_title(const Notices& notices, std::string_view language) {
  std::string out = text::fill(text::word("notices_title", language), std::to_string(notices.count));
  if (notices.omitted > 0) out += " \xC2\xB7 " + text::fill(text::word("notices_more", language), std::to_string(notices.omitted));
  return out;
}

}  // namespace armor::solarhmi
