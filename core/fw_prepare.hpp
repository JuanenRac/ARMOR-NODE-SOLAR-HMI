// ARMOR-NODE-SOLAR-HMI - preparing a firmware update of a battery or an inverter WITHOUT SENDING ANYTHING: the description that comes with a file (<name>.armor-fw.json), what is
// installed, whether the file fits the equipment and the line of the record. The same format and the same checks as ARMOR-STUDIO. There is nothing here, and nothing in the screen,
// that sends a firmware file to a battery, an inverter, a node or the server. No hardware.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "json.hpp"
#include "sd_path.hpp"
#include "solar_data.hpp"

namespace armor::solarhmi::fw {

constexpr std::size_t kMaxFirmware = 32u * 1024u * 1024u;
constexpr std::size_t kMaxManifest = 64u * 1024u;
constexpr std::size_t kMaxFiles = 64;   // files of one folder shown, and folders of one folder shown (the page scrolls)
constexpr const char* kSuffix = ".armor-fw.json";
constexpr const char* kRecordName = "armor-fw-record.txt";

struct Manifest {
  std::string kind;   // "battery" or "inverter"
  std::vector<std::string> models, chips;
  std::string version, sha256;
  std::uint64_t size = 0;
};

namespace detail {
inline bool words(const json::Value& value, std::size_t most, std::vector<std::string>& out) {
  if (!value.is_array() || value.items.empty() || value.items.size() > most) return false;
  for (const json::Value& item : value.items) {
    if (!item.is_string() || item.text.empty() || item.text.size() > 80) return false;
    out.push_back(item.text);
  }
  return true;
}
}  // namespace detail

// An unknown key or a wrong type refuses all of it: nothing is guessed.
inline bool parse_manifest(std::string_view text, Manifest& out) {
  out = Manifest{};
  json::Value doc;
  if (text.size() > kMaxManifest || !json::parse(text, doc) || !doc.is_object()) return false;
  for (const std::string& name : doc.names)
    if (name != "schema" && name != "kind" && name != "models" && name != "chips" && name != "version" && name != "size" && name != "sha256") return false;
  const json::Value* schema = doc.get("schema");
  const json::Value* models = doc.get("models");
  const json::Value* chips = doc.get("chips");
  const json::Value* size = doc.get("size");
  Manifest m;
  m.kind = doc.string_or("kind", "");
  if (schema == nullptr || !schema->is_number() || schema->number != 1) return false;
  if (m.kind != "battery" && m.kind != "inverter") return false;
  if (models == nullptr || !detail::words(*models, 64, m.models)) return false;
  if (chips != nullptr && (m.kind != "battery" || !detail::words(*chips, 8, m.chips))) return false;
  m.version = doc.string_or("version", "");
  if (m.version.find_first_not_of(" \t\r\n") == std::string::npos || m.version.size() > 80) return false;
  if (size == nullptr || !size->is_number() || size->number != std::floor(size->number) || size->number < 1 || size->number > static_cast<double>(kMaxFirmware)) return false;
  m.size = static_cast<std::uint64_t>(size->number);
  m.sha256 = doc.string_or("sha256", "");
  if (m.sha256.size() != 64 || m.sha256.find_first_not_of("0123456789abcdef") != std::string::npos) return false;
  out = std::move(m);
  return true;
}

// Whether a name of the card is offered as a firmware file: not a description, not an unfinished upload, not the record, not hidden.
inline bool offered(std::string_view name) {
  const auto ends = [name](std::string_view tail) { return name.size() >= tail.size() && name.substr(name.size() - tail.size()) == tail; };
  return !name.empty() && name.front() != '.' && !ends(kSuffix) && !ends(".part") && name != kRecordName;
}

// The names the description of a file may have: "file.bin.armor-fw.json" first, then "file.armor-fw.json".
inline std::vector<std::string> manifest_names(const std::string& file) {
  std::vector<std::string> out{file + kSuffix};
  const std::size_t slash = file.find_last_of('/'), dot = file.find_last_of('.');
  if (dot != std::string::npos && dot > (slash == std::string::npos ? 0 : slash + 1)) out.push_back(file.substr(0, dot) + kSuffix);
  return out;
}

// What was read of the chosen file.
enum class Phase { kIdle, kReading, kDone, kFailed };
enum class Description { kNone, kValid, kBad };
struct Reading {
  Phase phase = Phase::kIdle;
  std::string name;          // the path on the card, "/firmware/x.bin"
  std::uint64_t size = 0;
  std::string sha256;
  Description description = Description::kNone;
  Manifest manifest;         // only with kValid
};

// The files of the card that may be chosen. state: 0 the card is off, 1 no card (or busy), 2 listed.
struct File {
  std::string name;   // the path on the card
  std::uint64_t size = 0;
};
struct Listing {
  int state = 0;
  bool busy = false;                  // the card is taken by a download, a copy or a delete: nothing was looked at
  std::string folder;                 // the folder shown: "" for the card itself, "/firmware", "/firmware/US5000"
  std::vector<std::string> folders;   // the names of its folders, to go into
  std::vector<File> files;
};

// The folder above `folder` ("" is the card itself and has none).
inline std::string parent(const std::string& folder) {
  const std::size_t slash = folder.find_last_of('/');
  return slash == std::string::npos || slash == 0 ? std::string() : folder.substr(0, slash);
}

// Whether a folder may be shown: the card itself, or a clean path that FAT can hold.
inline bool folder_ok(const std::string& folder) { return folder.empty() || sdpath::clean(folder); }

// What one folder of the card gave while the list was made: written to the log, so that a list that comes out empty says why.
struct FolderCount {
  std::size_t seen = 0;        // entries read from the folder
  std::size_t folders = 0;     // of them, folders (never offered)
  std::size_t refused = 0;     // names that are not offered: descriptions, unfinished uploads, the record, hidden, or a path FAT cannot hold
  std::size_t unreadable = 0;  // files whose size could not be read
  std::size_t offered = 0;     // added to the list
  std::size_t over = 0;        // left out because the list was full
};

// One entry of `folder` ("" for the card itself, or "/firmware") as the directory gave it. `size_known` is false when its size could not be read.
// The type comes from the directory itself, so that a folder is told apart without asking the card again.
// A folder is kept in `folders` (when given) to be gone into: not hidden, not the folder Windows keeps on every card, a path FAT can hold.
inline void take_entry(const std::string& folder, std::string_view entry, bool is_folder, bool size_known, std::uint64_t size, std::vector<File>& out, FolderCount& count,
                       std::vector<std::string>* folders = nullptr) {
  ++count.seen;
  if (is_folder) {
    ++count.folders;
    if (folders != nullptr && !entry.empty() && entry.front() != '.' && entry != "System Volume Information" && sdpath::clean(folder + "/" + std::string(entry)) &&
        folders->size() < kMaxFiles)
      folders->emplace_back(entry);
    return;
  }
  const std::string name = folder + "/" + std::string(entry);
  if (!offered(entry) || !sdpath::clean(name)) {
    ++count.refused;
    return;
  }
  if (!size_known) {
    ++count.unreadable;
    return;
  }
  if (out.size() >= kMaxFiles) {
    ++count.over;
    return;
  }
  out.push_back({name, size});
  ++count.offered;
}

// One thing that has firmware: an inverter, or one battery of a stack. No serial number is carried.
struct Equipment {
  std::string kind, id, model, version, chip;
  bool fresh = false;
};

// The name a description gives a chip, from the value a node's message became (core/device_facts.hpp: "@x_chip_older"...). "" when it is not one of them.
inline std::string chip_name(const Facts& facts) {
  for (const Fact& one : facts) {
    if (one.word != "x_chip") continue;
    if (one.value == "@x_chip_older") return "STM32F107";
    if (one.value == "@x_chip_newer") return "N32G455VEL7";
    if (one.value == "@x_chip_tm4c123") return "TM4C123BH6PZI7";
    if (one.value == "@x_chip_unknown") return "unknown";
    return one.value.empty() || one.value.front() == '@' ? std::string() : one.value;
  }
  return "";
}

inline std::string fact(const Facts& facts, std::string_view word) {
  for (const Fact& one : facts)
    if (one.word == word && !one.value.empty() && one.value.front() != '@') return one.value;
  return "";
}

// A demonstration is never a recent real reading.
inline std::vector<Equipment> inventory(const Snapshot& snapshot, bool live) {
  std::vector<Equipment> rows;
  for (const Inverter& i : snapshot.inverters)
    rows.push_back({"inverter", i.node + "/" + i.device, fact(i.facts, "x_declared_model"), fact(i.facts, "x_firmware"), "", live && !i.stale && !i.example});
  for (const Battery& b : snapshot.batteries)
    for (const Module& m : b.stack) {
      if (!m.present) continue;
      std::string version = fact(m.facts, "x_main_firmware");
      if (version.empty()) version = fact(m.facts, "x_firmware");
      rows.push_back({"battery", b.node + "/" + b.device + "/" + std::to_string(m.n), m.model.empty() ? fact(b.facts, "x_declared_model") : m.model, version, chip_name(m.facts),
                      live && !b.stale && !b.example && !m.absent});
    }
  return rows;
}

enum class Result { kPass, kFail, kUnknown };
struct Check {
  const char* id = "";   // "size", "hash", "kind", "model", "chip", "version", "fresh"
  Result result = Result::kUnknown;
};

inline std::string plain(std::string_view text) {
  std::string out;
  for (char c : text) {
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) out += c;
  }
  return out;
}

// "unknown" never counts as a pass.
inline std::vector<Check> compatibility(const Reading& file, const Equipment& row) {
  const bool have = file.description == Description::kValid;
  const Manifest& m = file.manifest;
  const auto said = [](bool known, bool good) { return !known ? Result::kUnknown : good ? Result::kPass : Result::kFail; };
  bool model = false, chip = false;
  for (const std::string& one : m.models) model = model || plain(one) == plain(row.model);
  // a description may name the chip or say it as the node does ("older", "newer")
  for (const std::string& one : m.chips)
    chip = chip || plain(one) == plain(row.chip) || (one == "older" && row.chip == "STM32F107") || (one == "newer" && row.chip == "N32G455VEL7") || (one == "tm4c123" && row.chip == "TM4C123BH6PZI7");
  std::vector<Check> checks{{"size", said(have, m.size == file.size)}, {"hash", said(have, m.sha256 == file.sha256)}, {"kind", said(have, m.kind == row.kind)},
                            {"model", said(have && !row.model.empty(), model)}};
  if (have && !m.chips.empty()) checks.push_back({"chip", said(!row.chip.empty() && row.chip != "unknown", chip)});
  checks.push_back({"version", said(have && !row.version.empty(), m.version != row.version)});
  checks.push_back({"fresh", row.fresh ? Result::kPass : Result::kFail});
  return checks;
}

// Every check passes. It still cannot be sent: there is no way to.
inline bool prepared(const std::vector<Check>& checks) {
  for (const Check& check : checks)
    if (check.result != Result::kPass) return false;
  return !checks.empty();
}

inline const char* result_name(Result result) { return result == Result::kPass ? "pass" : result == Result::kFail ? "fail" : "unknown"; }

// One line of the record kept on the card: what the file is and what each piece of equipment of its kind said. The screen puts the time in front.
inline std::string record_line(const Reading& file, const std::vector<Equipment>& rows) {
  json::Writer out;
  out.begin_object().field("file", file.name).field("size", static_cast<long long>(file.size)).field("sha256", file.sha256);
  out.field("description", file.description == Description::kValid ? "valid" : file.description == Description::kBad ? "bad" : "none");
  if (file.description == Description::kValid) out.field("kind", file.manifest.kind).field("version", file.manifest.version);
  out.field("sent", false).key("equipment").begin_array();
  for (const Equipment& row : rows) {
    if (file.description == Description::kValid && row.kind != file.manifest.kind) continue;
    const std::vector<Check> checks = compatibility(file, row);
    out.begin_object().field("id", row.id).field("prepared", prepared(checks));
    out.key("checks").begin_object();
    for (const Check& check : checks) out.field(check.id, result_name(check.result));
    out.end_object().end_object();
  }
  out.end_array().end_object();
  return out.str();
}

}  // namespace armor::solarhmi::fw
