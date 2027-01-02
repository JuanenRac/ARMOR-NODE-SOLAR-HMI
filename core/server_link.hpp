// ARMOR-NODE-SOLAR-HMI - the reading link to ARMOR-SERVER: the list of GET /api/v1/panel/solar and then each battery with its modules and cells, one device at a time.
// The transport is given by the caller (the account of the wall panel and its session are its business): it answers a GET of a path with a status and a text. Nothing here writes to
// the server, and the firmware does not use it yet: it is tried on a computer against the made-up installation of the simulator.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "bank_history.hpp"
#include "cell_history.hpp"
#include "energy_data.hpp"
#include "history_data.hpp"
#include "notices_data.hpp"
#include "solar_view.hpp"
#include "topology_data.hpp"

namespace armor::solarhmi {

struct HttpAnswer {
  int status = 0;   // 0: nothing came back
  std::string body;
};

using Transport = std::function<HttpAnswer(const std::string& path)>;

// Why the last turn ended: the screen says which, so that a person knows whether to sign in, to turn the option on in the server or to look at the network.
enum class LinkResult {
  kOk,
  kNoServer,      // nothing came back
  kSignIn,        // 401: the session of the panel account is missing or over
  kNotAllowed,    // 403: the option panel.solar is off, or the account may not read
  kRefused,       // any other status
  kBadAnswer,     // an answer that cannot be read
};

constexpr const char* kPanelSolarPath = "/api/v1/panel/solar";

// A name that can be put in a path as it is: the ones the contract allows for a node and a device.
inline bool safe_name(const std::string& name) {
  if (name.empty() || name.size() > 64) return false;
  for (const char c : name)
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) return false;
  return true;
}

inline std::string device_path(const std::string& node, const std::string& device) { return std::string(kPanelSolarPath) + "/devices/" + node + "/" + device; }

constexpr const char* kPanelHistoryPath = "/api/v1/panel/solar/history";
// The battery alarms the server keeps (read only; the screen cannot acknowledge or silence them from here).
constexpr const char* kPanelNoticesPath = "/api/v1/panel/solar/notices";

// The names the server's route for a history takes: a letter or a digit first, then letters, digits, "_" and "-" (the device at most 32 long, the node 64), so a bad name is never asked.
inline bool history_name_ok(const std::string& name, std::size_t longest) {
  if (!safe_name(name) || name.size() > longest) return false;
  return name.front() != '_' && name.front() != '-';
}

// The path of the history of one device for the last `minutes` (thirty days at most: the server gives a wall screen no more). Empty when a name cannot be asked.
inline std::string history_path(const std::string& node, const std::string& device, int minutes) {
  if (!history_name_ok(node, 64) || !history_name_ok(device, 32)) return "";
  const int asked = minutes < 1 ? 1 : minutes > kMaxHistoryMinutes ? kMaxHistoryMinutes : minutes;
  return std::string(kPanelHistoryPath) + "?node=" + node + "&device=" + device + "&minutes=" + std::to_string(asked);
}

inline LinkResult result_of(int status) {
  if (status == 200) return LinkResult::kOk;
  if (status == 0) return LinkResult::kNoServer;
  if (status == 401) return LinkResult::kSignIn;
  if (status == 403) return LinkResult::kNotAllowed;
  return LinkResult::kRefused;
}

// One reading of the history of a device. `out` is only filled when the result is kOk; an answer about another device, or one that cannot be read, is never taken for this one.
inline LinkResult fetch_history(const Transport& transport, const std::string& node, const std::string& device, int minutes, History& out) {
  out = History{};
  const std::string path = history_path(node, device, minutes);
  if (path.empty()) return LinkResult::kRefused;
  const HttpAnswer answer = transport(path);
  const LinkResult result = result_of(answer.status);
  if (result != LinkResult::kOk) return result;
  History read;
  if (read_history(answer.body, read) != HistoryError::kNone) return LinkResult::kBadAnswer;
  if (read.node != node || read.device != device) return LinkResult::kBadAnswer;
  read.minutes = minutes < 1 ? 1 : minutes > kMaxHistoryMinutes ? kMaxHistoryMinutes : minutes;
  out = std::move(read);
  return LinkResult::kOk;
}

// The path of the history of ONE battery of a stack and its cells (the same route, with `module`). Empty when a name or the number cannot be asked.
inline std::string cell_history_path(const std::string& node, const std::string& device, int module, int minutes) {
  const std::string stack = history_path(node, device, minutes);
  if (stack.empty() || module < 1 || module > kMaxModuleNumber) return "";
  return stack + "&module=" + std::to_string(module);
}

// One reading of the history of the cells of a battery. `out` is only filled when the result is kOk; an answer about another device or another battery, or one that cannot be read,
// is never taken for this one.
inline LinkResult fetch_cell_history(const Transport& transport, const std::string& node, const std::string& device, int module, int minutes, CellHistory& out) {
  out = CellHistory{};
  const std::string path = cell_history_path(node, device, module, minutes);
  if (path.empty()) return LinkResult::kRefused;
  const HttpAnswer answer = transport(path);
  const LinkResult result = result_of(answer.status);
  if (result != LinkResult::kOk) return result;
  CellHistory read;
  if (read_cell_history(answer.body, read) != CellHistoryError::kNone) return LinkResult::kBadAnswer;
  if (read.node != node || read.device != device || read.module != module) return LinkResult::kBadAnswer;
  read.minutes = minutes < 1 ? 1 : minutes > kMaxHistoryMinutes ? kMaxHistoryMinutes : minutes;
  out = std::move(read);
  return LinkResult::kOk;
}

// What the page of the charts of the cells is given, as the page of charts is given its history.
struct CellHistoryReply {
  CellHistory history;
  std::uint32_t generation = 0;
  bool kept = false;
  bool loading = false;
  bool failed = false;
  LinkResult result = LinkResult::kOk;
};

// The energy the server has counted for the inverters of the installation (the same answer ARMOR-STUDIO's energy page reads; the panel account may read it while panel.solar is on). The
// route answers the usual span of the step when it is not told one, so nothing of the date is sent.
constexpr const char* kEnergyHistoryPath = "/api/v1/energy/history";
inline std::string energy_path(std::size_t range) {
  if (range >= kEnergyRangeCount) return "";
  return std::string(kEnergyHistoryPath) + "?kind=inverter&subject=total&step=" + energy_ranges()[range].step;
}

// One reading of the energy of a view of the page. `out` is only filled when the result is kOk; an answer for another step, or one that cannot be read, is never taken for this one.
inline LinkResult fetch_energy(const Transport& transport, std::size_t range, EnergyHistory& out) {
  out = EnergyHistory{};
  const std::string path = energy_path(range);
  if (path.empty()) return LinkResult::kRefused;
  const HttpAnswer answer = transport(path);
  const LinkResult result = result_of(answer.status);
  if (result != LinkResult::kOk) return result;
  EnergyHistory read;
  if (read_energy(answer.body, read) != EnergyError::kNone) return LinkResult::kBadAnswer;
  if (read.step != energy_ranges()[range].step) return LinkResult::kBadAnswer;
  read.range = static_cast<int>(range);
  out = std::move(read);
  return LinkResult::kOk;
}

// What the energy page is given, as the page of charts is given its history.
struct EnergyReply {
  EnergyHistory history;
  std::uint32_t generation = 0;
  bool kept = false;
  bool loading = false;
  bool failed = false;
  LinkResult result = LinkResult::kOk;
};

// The history of the whole bank: the history of each stack of the installation, merged (core/bank_history.hpp). One stack that does not answer fails the whole reading: a bank with a
// stack missing would look like a drop.
inline LinkResult fetch_bank(const Transport& transport, const std::vector<std::pair<std::string, std::string>>& stacks, int minutes, History& out) {
  out = History{};
  if (stacks.empty() || stacks.size() > kMaxBankStacks) return LinkResult::kRefused;
  std::vector<History> read;
  for (const auto& stack : stacks) {
    History one;
    const LinkResult result = fetch_history(transport, stack.first, stack.second, minutes, one);
    if (result != LinkResult::kOk) return result;
    read.push_back(std::move(one));
  }
  out = merge_bank(read, minutes < 1 ? 1 : minutes > kMaxHistoryMinutes ? kMaxHistoryMinutes : minutes);
  return LinkResult::kOk;
}

// One reading of the installation of the energy accounting (read only).
inline LinkResult fetch_topology(const Transport& transport, Topology& out) {
  out = Topology{};
  const HttpAnswer answer = transport(kEnergyTopologyPath);
  const LinkResult result = result_of(answer.status);
  if (result != LinkResult::kOk) return result;
  return read_topology(answer.body, out) == TopologyError::kNone ? LinkResult::kOk : LinkResult::kBadAnswer;
}

// What the installation page is given.
struct TopologyReply {
  Topology topology;
  std::uint32_t generation = 0;
  bool kept = false;
  bool loading = false;
  bool failed = false;
  LinkResult result = LinkResult::kOk;
};

// What the page of charts is given: the last history read for the stack it asked for, and how the last attempt went. The page keeps what it was given, so while the same generation is
// still current `history` is left empty (`kept`) and nothing is copied.
struct HistoryReply {
  History history;
  std::uint32_t generation = 0;        // goes up with every history read
  bool kept = false;                   // the caller already holds this generation
  bool loading = false;                // an ask is waiting for its answer
  bool failed = false;                 // the last ask ended with `result` other than kOk
  LinkResult result = LinkResult::kOk;
};

class ServerLink {
 public:
  explicit ServerLink(Transport transport, LinkPolicy policy = {}) : transport_(std::move(transport)), policy_(policy) {}

  // One turn of reading. What is kept only changes when the list is read; a battery whose own answer fails stays without modules and is marked as old, never filled with what was read before.
  LinkResult poll(std::int64_t now_ms) {
    const HttpAnswer list = transport_(kPanelSolarPath);
    const LinkResult listed = result_of(list.status);
    if (listed != LinkResult::kOk) return listed;
    Snapshot next;
    if (read_snapshot(list.body, next) != ReadError::kNone) return LinkResult::kBadAnswer;
    std::size_t asked = 0, lost = 0;   // the details asked for and those the server did not answer
    for (Battery& battery : next.batteries) {
      if (!safe_name(battery.node) || !safe_name(battery.device)) continue;
      ++asked;
      const std::string path = device_path(battery.node, battery.device);
      HttpAnswer one = transport_(path);
      if (one.status == 401) return LinkResult::kSignIn;
      if (one.status != 200) {   // one hiccup of the network is not "the equipment does not answer": it is asked once more
        one = transport_(path);
        if (one.status == 401) return LinkResult::kSignIn;
      }
      if (one.status != 200) ++lost;
      Snapshot detail;
      if (one.status == 200 && read_snapshot(one.body, detail) == ReadError::kNone) {
        bool found = false;
        for (Battery& whole : detail.batteries) {
          if (whole.node != battery.node || whole.device != battery.device) continue;
          battery = std::move(whole);
          found = true;
          break;
        }
        if (found) continue;
      }
      battery.stack.clear();
      battery.stale = true;
    }
    // each inverter on its own too: all its figures, ratings and parallel units. One that does not answer keeps what the list said.
    for (Inverter& inverter : next.inverters) {
      if (!safe_name(inverter.node) || !safe_name(inverter.device)) continue;
      const HttpAnswer one = transport_(device_path(inverter.node, inverter.device));
      ++asked;
      if (one.status == 401) return LinkResult::kSignIn;
      if (one.status != 200) ++lost;
      Snapshot detail;
      if (one.status != 200 || read_snapshot(one.body, detail) != ReadError::kNone) continue;
      for (Inverter& whole : detail.inverters) {
        if (whole.node != inverter.node || whole.device != inverter.device) continue;
        inverter = std::move(whole);
        break;
      }
    }
    // the battery notices of the server: asked after the equipment, so that a server without the route (an older one) or a notice list that cannot be read never costs the equipment. What
    // is not read is "not known" and never "no notices": the old list is not kept.
    Notices notices;
    const HttpAnswer noted = transport_(kPanelNoticesPath);
    if (noted.status == 401) return LinkResult::kSignIn;
    if (noted.status == 200) {
      if (read_notices(noted.body, notices) != NoticesError::kNone) notices = Notices{};
    }
    snapshot_ = std::move(next);
    notices_ = std::move(notices);
    last_answer_ms_ = now_ms;   // the moment of the list, the oldest thing kept
    partial_ = lost > 0 && lost * 2 >= asked;
    return LinkResult::kOk;
  }

  const Snapshot& snapshot() const { return snapshot_; }
  const Notices& notices() const { return notices_; }
  bool partial() const { return partial_; }   // the last good turn lost half of the details or more: the server is not well
  Link link(std::int64_t now_ms) const { return link_of(last_answer_ms_, now_ms, policy_); }

 private:
  Transport transport_;
  LinkPolicy policy_;
  Snapshot snapshot_;
  Notices notices_;
  std::optional<std::int64_t> last_answer_ms_;
  bool partial_ = false;
};

}  // namespace armor::solarhmi
