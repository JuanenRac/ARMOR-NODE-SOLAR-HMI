// ARMOR-NODE-SOLAR-HMI host tests - the settings saved to a file and read back: round trip, no secret in clear, wrong passphrase, a changed file, and a file without secrets.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <string>

#include "check.hpp"
#include "config_backup.hpp"
#include "web_config.hpp"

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

  // the export with passwords: off by default, only with the switch of the screen, over HTTPS and with a long enough passphrase; the plain export is always allowed
  PanelConfig gate = installed();
  CHECK(!gate.export_passwords && !read_config("{}").export_passwords);
  CHECK(backup::export_refusal(gate, "", false).empty());
  CHECK(backup::export_refusal(gate, kPhrase, true) == "secrets_off");
  CHECK(console_line(gate, "set sd.passwords on").action == ConsoleAction::kSave && gate.export_passwords && screen_value(gate, "sd.passwords") == "on");
  CHECK(read_config(config_json(gate)).export_passwords);
  CHECK(!web::plain_key("sd.passwords") && !web::secret_key("sd.passwords"));
  CHECK(backup::export_refusal(gate, kPhrase, false) == "https_only");
  CHECK(backup::export_refusal(gate, "short", true) == "short_passphrase");
  CHECK(backup::export_refusal(gate, kPhrase, true).empty());
  // the file made with the passwords never holds them or the passphrase in clear, and the switch never travels in it
  const std::string gated = backup::save(gate, kPhrase, kSalt, kNonce, few, &pbkdf2_block);
  CHECK(!gated.empty() && gated.find("secret-") == std::string::npos && gated.find(kPhrase) == std::string::npos && gated.find("sd.passwords") == std::string::npos);
  CHECK(backup::load(PanelConfig{}, gated, kPhrase).next.password == "server-secret-1");

  // without a passphrase: no secret, and the password of the radio network of the screen that reads it is kept; the one of the server is dropped, as the file moves the screen to another server
  const std::string open = backup::save(source, "", kSalt, kNonce);
  CHECK(!open.empty() && open.find("secret-") == std::string::npos && open.find("\"secrets\"") == std::string::npos);
  PanelConfig other;
  CHECK(screen_set(other, "server.password", "kept-password"));
  other.battery_orders = true;
  backup::Loaded got = backup::load(other, open, "");
  CHECK(got.error.empty() && !got.has_secrets && got.secrets_replaced.size() == 1 && got.secrets_replaced[0] == "server.password" && got.next.password.empty() && got.next.host == "192.0.2.10" && got.next.language == "es");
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

  // not a file of this kind: nothing
  CHECK(nothing(backup::load(PanelConfig{}, "{}", ""), "invalid"));
  CHECK(nothing(backup::load(PanelConfig{}, "not json", ""), "invalid"));
  // a value no setting takes, or a setting that never travels (web.edit): left out and named, the rest is read, the value of now stays
  got = backup::load(PanelConfig{}, replaced(open, "\"language\":\"es\"", "\"language\":\"xx\""), "");
  CHECK(got.error.empty() && got.refused.size() == 1 && got.refused[0] == "language" && got.next.language == "en" && got.next.host == "192.0.2.10");
  got = backup::load(PanelConfig{}, replaced(open, "\"language\"", "\"web.edit\""), "");
  CHECK(got.error.empty() && got.unknown.size() == 1 && got.unknown[0] == "web.edit" && !got.next.web_edit && got.missing.size() == 1 && got.missing[0] == "language");
  FINISH("test_config_backup");
}
