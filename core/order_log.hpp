// ARMOR-NODE-SOLAR-HMI - the history of the orders the screen sent to the server: one line for every order that ended (or was dropped before it left), kept in flash across restarts.
// A line holds what was asked (the operation, the node, the port, the last characters of the serial number), how it ended and the short reason the server or the node gave. It never holds
// a PIN, a password, a token nor a whole serial number. The newest lines replace the oldest ones; nothing is erased from the screen. Pure: tested on a computer.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "json.hpp"

namespace armor::solarhmi::order {

struct LogEntry {
  std::int64_t wall_s = 0;       // the wall clock when it ended (0: the clock was not set)
  std::uint32_t uptime_s = 0;    // seconds since the start, to order the lines when the clock was not set
  std::string op;                // "clear_stats" or "fault_clear"
  std::string node;
  int port = 0;
  std::string serial_tail;       // the last characters of the serial number
  std::string result;            // done, partial, failed, refused, not_sent, unknown
  std::string code;              // the short reason, or ""
};

class OrderLog {
 public:
  static constexpr std::size_t kMost = 40;

  // True when the line was kept; a line is cut to what is safe to keep and show.
  bool add(LogEntry entry) {
    entry.op = clean(entry.op, 24);
    entry.node = clean(entry.node, 64);
    entry.serial_tail = tail(entry.serial_tail);
    entry.result = clean(entry.result, 16);
    entry.code = clean(entry.code, 48);
    if (entry.result.empty() || entry.port < 0 || entry.port > 10) return false;
    entries_.push_back(std::move(entry));
    if (entries_.size() > kMost) entries_.erase(entries_.begin(), entries_.begin() + static_cast<std::ptrdiff_t>(entries_.size() - kMost));
    dirty_ = true;
    return true;
  }

  std::size_t size() const { return entries_.size(); }
  // 0 is the newest.
  const LogEntry* newest(std::size_t index) const { return index < entries_.size() ? &entries_[entries_.size() - 1 - index] : nullptr; }

  // Whether something was added since the last time the caller wrote the log; `saved` clears it.
  bool dirty() const { return dirty_; }
  void saved() { dirty_ = false; }

  std::string to_json() const {
    json::Writer w;
    w.begin_object().field("v", 1).key("orders").begin_array();
    for (const LogEntry& e : entries_)
      w.begin_object().field("t", static_cast<long long>(e.wall_s)).field("up", static_cast<long long>(e.uptime_s)).field("op", e.op).field("node", e.node).field("port", e.port)
          .field("serial", e.serial_tail).field("result", e.result).field("code", e.code).end_object();
    w.end_array().end_object();
    return w.str();
  }

  // False (and nothing changed) when the text is not a log of this kind; lines that cannot be kept are left out.
  bool from_json(std::string_view text) {
    json::Value document;
    if (!json::parse(text, document) || !document.is_object()) return false;
    const json::Value* list = document.get("orders");
    if (list == nullptr || !list->is_array()) return false;
    OrderLog next;
    for (const json::Value& item : list->items) {
      if (!item.is_object()) continue;
      LogEntry e;
      e.wall_s = item.integer_or("t", 0, 0, 1LL << 40);
      e.uptime_s = static_cast<std::uint32_t>(item.integer_or("up", 0, 0, 0xFFFFFFFFLL));
      e.op = item.string_or("op", "");
      e.node = item.string_or("node", "");
      e.port = static_cast<int>(item.integer_or("port", 0, 0, 10));
      e.serial_tail = item.string_or("serial", "");
      e.result = item.string_or("result", "");
      e.code = item.string_or("code", "");
      next.add(std::move(e));
    }
    next.dirty_ = false;
    *this = std::move(next);
    return true;
  }

 private:
  // Letters, digits, dash, underscore and dot only: whatever came from the network is never kept as it came.
  static std::string clean(const std::string& text, std::size_t most) {
    std::string out;
    for (const char c : text) {
      if (out.size() >= most) break;
      if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.') out.push_back(c);
    }
    return out;
  }
  static std::string tail(const std::string& serial) {
    const std::string cleaned = clean(serial, 64);
    return cleaned.size() > 4 ? cleaned.substr(cleaned.size() - 4) : cleaned;
  }

  std::vector<LogEntry> entries_;
  bool dirty_ = false;
};

}  // namespace armor::solarhmi::order
