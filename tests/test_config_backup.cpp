// ARMOR-NODE-SOLAR-HMI host tests - the settings saved to a file and read back: round trip, no secret in clear, wrong passphrase, a changed file, and a file without secrets.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#include <string>

#include "check.hpp"
#include "config_backup.hpp"
#include "web_backup.hpp"

using namespace armor::solarhmi;

namespace {
constexpr std::uint8_t kSalt[backup::kSaltBytes] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
constexpr std::uint8_t kNonce[armor::seal::kNonceBytes] = {9, 8, 7, 6, 5, 4, 3, 2, 1, 0, 1, 2};
const char* const kPhrase = "a long passphrase";

PanelConfig installed() {
  PanelConfig c;
  CHECK(screen_set(c, "server.host", "192.0.2.10"));
  CHECK(screen_set(c, "server.user", "wall"));
  CHECK(screen_set(c, "server.password", "server-secret-1"));
  CHECK(screen_set(c, "wifi.ssid", "house"));
  CHECK(screen_set(c, "wifi.password", "radio-secret-2"));
  CHECK(screen_set(c, "language", "es"));
  return c;
}

std::string replaced(std::string text, const std::string& from, const std::string& to) {
  const std::size_t at = text.find(from);
  CHECK(at != std::string::npos);
  if (at != std::string::npos) text.replace(at, from.size(), to);
  return text;
}
}  // namespace

int main() {
  const PanelConfig source = installed();
  const std::uint32_t few = backup::kLeastIterations;

  // without a passphrase: no secret, and the passwords of the screen that reads it are kept
  const std::string open = backup::save(source, "", kSalt, kNonce);
  CHECK(!open.empty() && open.find("secret-") == std::string::npos && open.find("\"secrets\"") == std::string::npos);
  PanelConfig other;
  CHECK(screen_set(other, "server.password", "kept-password"));
  other.battery_orders = true;
  backup::Loaded got = backup::load(other, open, "");
  CHECK(got.error.empty() && !got.has_secrets && got.secrets_replaced.empty() && got.next.password == "kept-password" && got.next.host == "192.0.2.10" && got.next.language == "es");
  CHECK(!got.changed.empty() && !got.next.battery_orders);

  // a short passphrase saves nothing
  CHECK(backup::save(source, "short", kSalt, kNonce, few).empty());

  // round trip with the secrets, which are nowhere in clear
  const std::string sealed = backup::save(source, kPhrase, kSalt, kNonce, few);
  CHECK(!sealed.empty() && sealed.find("secret-") == std::string::npos && sealed.find(kPhrase) == std::string::npos);
  got = backup::load(PanelConfig{}, sealed, kPhrase);
  CHECK(got.error.empty() && got.has_secrets && got.next.password == "server-secret-1" && got.next.wifi_password == "radio-secret-2");
  CHECK(got.secrets_replaced.size() == 2 && got.secrets_replaced[0] == "server.password");
  // what is already held is not listed as replaced
  got = backup::load(source, sealed, kPhrase);
  CHECK(got.error.empty() && got.changed.empty() && got.secrets_replaced.empty());

  // wrong or missing passphrase, a changed plain value, changed secrets: nothing is loaded
  const auto nothing = [](const backup::Loaded& l, const char* why) { return l.error == why && l.next.host.empty() && l.next.password.empty() && l.changed.empty() && l.secrets_replaced.empty(); };
  CHECK(nothing(backup::load(PanelConfig{}, sealed, "another passphrase"), "wrong_passphrase"));
  CHECK(nothing(backup::load(PanelConfig{}, sealed, ""), "needs_passphrase"));
  CHECK(nothing(backup::load(PanelConfig{}, replaced(sealed, "192.0.2.10", "192.0.2.66"), kPhrase), "wrong_passphrase"));
  const std::size_t data = sealed.find("\"data\":\"") + 8;
  std::string flipped = sealed;
  flipped[data] = flipped[data] == '0' ? '1' : '0';
  CHECK(nothing(backup::load(PanelConfig{}, flipped, kPhrase), "wrong_passphrase"));

  // not a file of this kind, or a value no setting takes
  CHECK(nothing(backup::load(PanelConfig{}, "{}", ""), "invalid"));
  CHECK(nothing(backup::load(PanelConfig{}, "not json", ""), "invalid"));
  CHECK(nothing(backup::load(PanelConfig{}, replaced(open, "\"language\":\"es\"", "\"language\":\"xx\""), ""), "refused"));
  CHECK(nothing(backup::load(PanelConfig{}, replaced(open, "\"language\"", "\"web.edit\""), ""), "refused"));
  // from a browser: nothing without changes allowed, no passphrase over plain HTTP, and a file is applied only when it was stored
  CHECK(backup::file_name_ok("screen-01.json") && !backup::file_name_ok("../a.json") && !backup::file_name_ok("a.bin"));
  PanelConfig held;
  bool stored = true;
  web::BackupBoard board;
  board.save = [](const std::string&) { return std::string(); };
  board.read = [&sealed](const std::string&, std::string& text) {
    text = sealed;
    return true;
  };
  board.keep = [&stored](const PanelConfig&) { return stored; };
  const std::string apply = std::string("{\"action\":\"apply\",\"file\":\"screen-01.json\",\"passphrase\":\"") + kPhrase + "\"}";
  CHECK(web::backup_order(held, apply, 0, true, board).status == 403);
  held.web_edit = true;
  CHECK(web::backup_order(held, apply, 0, false, board).body.find("https_only") != std::string::npos && held.host.empty());
  CHECK(web::backup_order(held, "{\"action\":\"save\"}", 0, false, board).status == 200);
  stored = false;
  CHECK(web::backup_order(held, apply, 0, true, board).status == 500 && held.host.empty());
  stored = true;
  const web::BackupAnswer seen = web::backup_order(held, replaced(apply, "apply", "check"), 0, true, board);
  CHECK(seen.status == 200 && seen.body.find("server.password") != std::string::npos && seen.body.find("secret-") == std::string::npos && held.host.empty());
  CHECK(web::backup_order(held, apply, 0, true, board).status == 200 && held.host == "192.0.2.10");
  FINISH("test_config_backup");
}
