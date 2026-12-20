// ARMOR-NODE-SOLAR-HMI - preparing a firmware update from the web access: the page of the screen (core/fw_prepare.hpp) with the same words and the same one-folder-at-a-time view of the card.
// A browser may choose a file of the card and write the line of the record; there is no order that sends a file to a battery, an inverter, a node or the server, here or anywhere else.
// No hardware: the card is given.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "fw_prepare.hpp"
#include "json.hpp"
#include "screen_text.hpp"
#include "solar_data.hpp"
#include "web_history.hpp"

namespace armor::solarhmi::web {

constexpr const char* kFirmwareFolder = "/firmware";   // where the page starts, as the page of the screen does

struct FirmwareBoard {
  std::function<fw::Listing(const std::string& folder)> list;
  std::function<fw::Reading()> reading;
  std::function<void(const std::string& name)> choose;
  std::function<bool(const std::string& line)> record;
};

// The folder asked for in "?folder=/firmware/US5000": none given is the starting folder, "/" is the card itself ("" for the list); the list refuses what FAT cannot hold.
inline std::string firmware_folder(std::string_view uri) {
  const std::string asked = query_value(uri, "folder");
  if (asked.empty()) return kFirmwareFolder;
  return asked == "/" ? std::string() : asked;
}

// What the browser is told of a folder: "/" for the card itself.
inline std::string firmware_shown(const std::string& folder) { return folder.empty() ? std::string("/") : folder; }

inline std::string firmware_leaf(const std::string& path) {
  const std::size_t slash = path.find_last_of('/');
  return slash == std::string::npos ? path : path.substr(slash + 1);
}

// The answer of the page. `live`: the readings are real and the server answers (never in a demonstration).
inline std::string firmware_json(const fw::Listing& listing, const fw::Reading& file, const Snapshot& snapshot, bool live, std::string_view language) {
  const std::string_view lang = text::effective_language(language);
  const auto word = [lang](std::string_view key) { return std::string(text::word(key, lang)); };
  json::Writer w;
  w.begin_object().field("nothing_sent", word("fwp_nothing_sent"));
  w.field("note", listing.state == 0 ? word("fwp_card_off") : listing.state == 1 ? word("fwp_card_none") : listing.files.empty() && listing.folders.empty() ? word("fwp_no_files") : std::string());
  // one folder at a time, like the page of the screen: where it is, the way up (none on the card itself), its folders and then its files
  w.field("folder", firmware_shown(listing.folder));
  w.key("up");
  if (listing.state == 2 && !listing.folder.empty()) w.string(firmware_shown(fw::parent(listing.folder)));
  else w.null();
  w.key("folders").begin_array();
  for (const std::string& name : listing.folders) w.begin_object().field("name", name).field("path", listing.folder + "/" + name).end_object();
  w.end_array();
  w.key("files").begin_array();
  for (const fw::File& one : listing.files) w.begin_object().field("name", firmware_leaf(one.name)).field("path", one.name).end_object();
  w.end_array();
  w.key("words").begin_object().field("pick", word("fwp_pick")).field("record", word("fwp_record")).field("simulate", word("fwp_simulate")).field("banner", word("fwp_sim_banner"))
      .field("up", word("fwp_up")).end_object();
  w.key("steps").begin_array();
  for (const char* step : {"fwp_sim_check", "fwp_sim_prepare", "fwp_sim_transfer", "fwp_sim_verify", "fwp_sim_end"}) w.string(word(step));
  w.end_array();
  const bool done = file.phase == fw::Phase::kDone;
  w.field("chosen", file.name).field("reading", file.phase == fw::Phase::kReading);
  w.field("state", file.phase == fw::Phase::kReading ? word("fwp_reading") : file.phase == fw::Phase::kFailed ? word("fwp_failed") : std::string());
  w.key("lines").begin_array();
  const bool described = done && file.description == fw::Description::kValid;
  if (done) {
    w.string(word("fwp_size") + ": " + std::to_string(file.size) + " B");
    w.string("SHA-256: " + file.sha256);
    if (described) {
      std::string models;
      for (const std::string& model : file.manifest.models) models += (models.empty() ? "" : ", ") + model;
      w.string(word("fwp_description") + ": " + word(file.manifest.kind == "battery" ? "nav_batteries" : "nav_inverters") + " - " + word("version") + " " + file.manifest.version + " - " + models);
    } else {
      w.string(word(file.description == fw::Description::kBad ? "fwp_bad_description" : "fwp_no_description"));
    }
  }
  w.end_array();
  w.key("equipment").begin_array();
  std::size_t shown = 0;
  if (done) {
    for (const fw::Equipment& row : fw::inventory(snapshot, live)) {
      if (described && row.kind != file.manifest.kind) continue;
      if (++shown > 24) break;
      const std::vector<fw::Check> checks = fw::compatibility(file, row);
      std::string failed, unknown;
      for (const fw::Check& check : checks) {
        if (check.result == fw::Result::kPass) continue;
        std::string& list = check.result == fw::Result::kFail ? failed : unknown;
        list += (list.empty() ? "" : ", ") + word(std::string("fwp_check_") + check.id);
      }
      std::string verdict = word(fw::prepared(checks) ? "fwp_prepared" : "fwp_not_prepared");
      if (!failed.empty()) verdict += " - " + word("fwp_fails") + ": " + failed;
      if (!unknown.empty()) verdict += " - " + word("fwp_unknown") + ": " + unknown;
      w.begin_object().field("title", row.id + "   " + (row.model.empty() ? std::string("--") : row.model) + "   " + word("fwp_installed") + ": " + (row.version.empty() ? std::string("--") : row.version))
          .field("verdict", verdict).field("prepared", fw::prepared(checks)).end_object();
    }
  }
  w.end_array();
  w.field("empty", done && shown == 0 ? word("fwp_no_equipment") : std::string()).end_object();
  return w.str();
}

struct FirmwareAnswer {
  int status = 200;
  std::string body;
};

// `body` is {"action":"choose"|"record", "file":path}. Only a file the card lists in its own folder can be read; in a demonstration nothing is recorded.
inline FirmwareAnswer firmware_order(std::string_view body, bool demo, const Snapshot& snapshot, bool live, const FirmwareBoard& board) {
  const auto refused = [](int status, const char* why) {
    json::Writer w;
    w.begin_object().field("error", why).end_object();
    return FirmwareAnswer{status, w.str()};
  };
  json::Value document;
  if (!json::parse(body, document) || !document.is_object()) return refused(400, "invalid");
  const std::string action = document.string_or("action", ""), name = document.string_or("file", "");
  if (action == "choose") {
    bool listed = false;
    const fw::Listing card = board.list(fw::parent(name));   // kept: a range over a member of a temporary would dangle
    for (const fw::File& one : card.files) listed = listed || one.name == name;
    if (!listed) return refused(409, "card");
    board.choose(name);
    return {200, "{\"ok\":true}"};
  }
  if (action != "record") return refused(400, "invalid");
  if (demo) return refused(409, "fw_demo");
  const fw::Reading file = board.reading();
  if (file.phase != fw::Phase::kDone || file.name != name || !board.record(fw::record_line(file, fw::inventory(snapshot, live)))) return refused(409, "fw_not_recorded");
  return {200, "{\"ok\":true}"};
}

}  // namespace armor::solarhmi::web
