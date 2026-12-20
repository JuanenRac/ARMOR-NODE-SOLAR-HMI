// ARMOR-NODE-SOLAR-HMI - taking back a settings file exported to the microSD card (core/config_backup.hpp), at the screen or from a signed-in browser: which folders of the card
// are exports, what the file would change (each plain setting before and after, only the NAMES of the passwords), whether a restart is needed and a token that ties what was shown
// to what is applied. Nothing is applied here: the caller saves `next` as a whole, or nothing. No hardware: tested on a computer.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "config_backup.hpp"
#include "hmac_sha256.hpp"
#include "json.hpp"
#include "panel_config.hpp"
#include "panel_console.hpp"
#include "sd_path.hpp"
#include "web_config.hpp"

namespace armor::solarhmi::restore {

constexpr const char* kSettingsFile = "settings.json";   // the name an export gives the settings inside its folder
constexpr std::size_t kMaxListed = 40;                    // folders offered at once, the newest first

// The name of a folder of /armor-export that may be offered: one plain name of the card (no path), the ones the export makes ("20261210-101500", "up-42", "...-2").
inline bool folder_ok(std::string_view name) {
  if (!sdpath::name_ok(name) || name.size() > 48 || name.front() == '.') return false;
  for (const char c : name)
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '-' || c == '_')) return false;
  return true;
}

// Whether `a` comes before `b` in the list: the folders named by the date ("20261210-101500", "...-2" for a second one in the same second) the newest first, then those named
// by the seconds since a start without the clock ("up-42") the highest first, then any other name.
inline bool newer(const std::string& a, const std::string& b) {
  const auto rank = [](const std::string& name) { return !name.empty() && name[0] >= '0' && name[0] <= '9' ? 0 : name.rfind("up-", 0) == 0 ? 1 : 2; };
  if (rank(a) != rank(b)) return rank(a) < rank(b);
  if (rank(a) == 1 && a.size() != b.size()) return a.size() > b.size();   // up-100 after up-99
  return a > b;
}

// The folders to offer, from the names read on the card: only good names, each once, the newest first (newer), at most kMaxListed.
inline std::vector<std::string> offered(std::vector<std::string> names) {
  names.erase(std::remove_if(names.begin(), names.end(), [](const std::string& name) { return !folder_ok(name); }), names.end());
  std::sort(names.begin(), names.end(), newer);
  names.erase(std::unique(names.begin(), names.end()), names.end());
  if (names.size() > kMaxListed) names.resize(kMaxListed);
  return names;
}

// Whether two sets of settings are the same in everything a file may carry, the passwords included.
inline bool same_settings(const PanelConfig& a, const PanelConfig& b) {
  for (const char* key : web::kPlainKeys)
    if (screen_value(a, key) != screen_value(b, key)) return false;
  return a.password == b.password && a.wifi_password == b.wifi_password && a.wifi_password2 == b.wifi_password2 && a.public_password == b.public_password && a.battery_orders == b.battery_orders;
}

// What ties a preview to its apply: the settings of the screen when the preview was made and the text of the file. A change made in between (at the screen, from another
// browser) or another file gives another token, and the apply is refused.
inline std::string token_of(const PanelConfig& current, std::string_view text) {
  std::string bound = "armor-solar-hmi-import:1\n";
  for (const char* key : web::kPlainKeys) bound += std::string(key) + "=" + screen_value(current, key) + "\n";
  // the passwords only as a digest: the token is shown to a browser
  bound += "secrets=" + hash::to_hex(hash::sha256(current.password + "\n" + current.wifi_password + "\n" + current.wifi_password2 + "\n" + current.public_password)) + "\n";
  bound += current.battery_orders ? "orders=on\n" : "orders=off\n";
  bound += "file=" + hash::to_hex(hash::sha256(text)) + "\n";
  return hash::to_hex(hash::sha256(bound));
}

struct Line {
  std::string key, before, after;   // a plain setting as the screen shows it
};

struct Preview {
  std::string error;                  // "" or the error of backup::load ("invalid", "needs_passphrase", "wrong_passphrase"), or "unchanged"
  std::string key;
  bool has_secrets = false;
  std::vector<Line> lines;            // the plain settings that change
  std::vector<std::string> secrets;   // the NAMES of the passwords that change
  std::vector<std::string> unknown, refused, missing;   // left out, keeping the value of now (backup::Loaded): said beside the changes
  bool restart = false;               // something only used after a restart changes
  bool orders_off = false;            // the switch of the battery orders goes off (another server or account)
  std::string token;
  PanelConfig base, next;             // the settings it was made against and the settings it would leave
};

// Reads `text` against `current` (`derive`: see backup::Derive). "unchanged": a good file that changes nothing. On an error `next` is `current`.
inline Preview preview(const PanelConfig& current, std::string_view text, std::string_view passphrase, backup::Derive derive = &pbkdf2_block) {
  Preview out;
  out.base = current;
  out.next = current;
  const backup::Loaded loaded = backup::load(current, text, passphrase, derive);
  out.has_secrets = loaded.has_secrets;
  if (!loaded.error.empty()) {
    out.error = loaded.error;
    out.key = loaded.key;
    return out;
  }
  for (const std::string& key : loaded.changed) {
    out.lines.push_back({key, screen_value(current, key), screen_value(loaded.next, key)});
    if (!web::applies_at_once(key)) out.restart = true;
  }
  out.secrets = loaded.secrets_replaced;
  out.unknown = loaded.unknown;
  out.refused = loaded.refused;
  out.missing = loaded.missing;
  if (!out.secrets.empty()) out.restart = true;
  out.orders_off = current.battery_orders && !loaded.next.battery_orders;
  out.next = loaded.next;
  out.token = token_of(current, text);
  if (out.lines.empty() && out.secrets.empty()) out.error = "unchanged";
  return out;
}

// The answer of a preview to a browser: the values of the plain settings (which a signed-in browser reads anyway), the names of the passwords, never their values.
// A file that changes nothing still says what it left out.
inline std::string preview_json(const Preview& preview) {
  json::Writer w;
  w.begin_object();
  const auto names = [&w](const char* field, const std::vector<std::string>& list) {
    w.key(field).begin_array();
    for (const std::string& name : list) w.string(name);
    w.end_array();
  };
  const auto left_out = [&preview, &names] {
    names("unknown", preview.unknown);
    names("refused", preview.refused);
    names("missing", preview.missing);
  };
  if (!preview.error.empty()) {
    w.field("error", preview.error);
    if (!preview.key.empty()) w.field("key", preview.key);
    w.field("has_secrets", preview.has_secrets);
    if (preview.error == "unchanged") left_out();
    w.end_object();
    return w.str();
  }
  w.field("ok", true).field("has_secrets", preview.has_secrets).field("restart", preview.restart).field("orders_off", preview.orders_off).field("token", preview.token);
  w.key("changes").begin_array();
  for (const Line& line : preview.lines) w.begin_object().field("key", line.key).field("before", line.before).field("after", line.after).end_object();
  w.end_array();
  names("secrets", preview.secrets);
  left_out();
  w.end_object();
  return w.str();
}

// The folders of an export as a browser receives them.
inline std::string folders_json(const std::vector<std::string>& folders) {
  json::Writer w;
  w.begin_object().key("folders").begin_array();
  for (const std::string& folder : folders) w.string(folder);
  w.end_array().end_object();
  return w.str();
}

// What a browser sends to see or apply a file: the name of a folder of /armor-export or the text of a file it read itself, the passphrase and, to apply, the token of the preview.
struct Request {
  std::string folder, text, passphrase, token;
  bool valid = false;   // exactly one of folder and text, and a folder with a good name
};
inline Request request_of(std::string_view body) {
  Request out;
  json::Value document;
  if (!json::parse(body, document) || !document.is_object()) return out;
  out.folder = document.string_or("folder", "");
  out.text = document.string_or("text", "");
  out.passphrase = document.string_or("passphrase", "");
  out.token = document.string_or("token", "");
  out.valid = out.folder.empty() != out.text.empty() && (out.folder.empty() || folder_ok(out.folder)) && out.text.size() <= backup::kMaxFile &&
              out.passphrase.size() <= backup::kMaxPassphrase;
  return out;
}

// Whether the board takes that request: "" when it does. A passphrase only travels over HTTPS (`secure`), as for the export that carries passwords; without one anything goes.
inline std::string request_refusal(const Request& asked, bool secure) { return !asked.passphrase.empty() && !secure ? "https_only" : ""; }

}  // namespace armor::solarhmi::restore
