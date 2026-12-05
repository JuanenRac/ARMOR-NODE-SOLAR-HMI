// ARMOR-NODE-SOLAR-HMI - what a signed-in browser may ask about the settings files of the microSD card: save one, see what one would change, apply it. Only with changes from the web
// allowed; a passphrase is taken over HTTPS alone, so that it never travels in clear. No hardware: the card and the store are given.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

#include "admin_sources.hpp"
#include "config_backup.hpp"
#include "json.hpp"

namespace armor::solarhmi::web {

struct BackupBoard {
  std::function<std::string(const std::string& passphrase)> save;   // "" or why not
  std::function<bool(const std::string& name, std::string& text)> read;
  std::function<bool(const PanelConfig& next)> keep;               // stores the settings
};

struct BackupAnswer {
  int status = 200;
  std::string body;
};

inline BackupAnswer backup_refused(int status, const std::string& why) {
  json::Writer w;
  w.begin_object().field("error", why).end_object();
  return {status, w.str()};
}

// `body` is {"action":"save"|"check"|"apply", "file":name, "passphrase":text}. `config` is replaced only by an applied file that was stored.
inline BackupAnswer backup_order(PanelConfig& config, std::string_view body, std::uint32_t source, bool secure, const BackupBoard& board) {
  if (!config.web_edit) return backup_refused(403, "edit_off");
  json::Value document;
  if (!json::parse(body, document) || !document.is_object()) return backup_refused(400, "invalid");
  const std::string action = document.string_or("action", ""), passphrase = document.string_or("passphrase", "");
  if (!passphrase.empty() && !secure) return backup_refused(403, "https_only");
  if (action == "save") {
    const std::string why = board.save(passphrase);
    if (!why.empty()) return backup_refused(409, why);
    return {200, "{\"ok\":true}"};
  }
  if (action != "check" && action != "apply") return backup_refused(400, "invalid");
  const std::string name = document.string_or("file", "");
  std::string text;
  if (!backup::file_name_ok(name) || !board.read(name, text)) return backup_refused(409, "card");
  const backup::Loaded loaded = backup::load(config, text, passphrase);
  if (!loaded.error.empty()) return backup_refused(422, loaded.error);
  if (loaded.next.web_sources != config.web_sources && !adminsrc::allowed(source, loaded.next.web_sources)) return backup_refused(400, "would_lock_out");
  if (action == "apply") {
    if (!board.keep(loaded.next)) return backup_refused(500, "not_saved");
    config = loaded.next;
    return {200, "{\"ok\":true,\"restart\":true}"};
  }
  json::Writer w;
  w.begin_object().field("ok", true);
  w.key("changed").begin_array();
  for (const std::string& key : loaded.changed) w.string(key);
  w.end_array();
  w.key("secrets").begin_array();
  for (const std::string& key : loaded.secrets_replaced) w.string(key);
  w.end_array().end_object();
  return {200, w.str()};
}

}  // namespace armor::solarhmi::web
