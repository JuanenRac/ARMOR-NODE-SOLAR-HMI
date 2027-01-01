// ARMOR-NODE-SOLAR-HMI host tests - settings exported to the card taken back: which folders are offered, what a file would change (values before and after, only the names of the
// passwords), when a restart is needed, the token that ties a preview to its apply, and what a browser may send.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <algorithm>
#include <cstdio>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "config_import.hpp"

using namespace armor::solarhmi;

namespace {
constexpr std::uint8_t kSalt[backup::kSaltBytes] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
constexpr std::uint8_t kNonce[armor::seal::kNonceBytes] = {9, 8, 7, 6, 5, 4, 3, 2, 1, 0, 1, 2};
const char* const kPhrase = "a long passphrase";

PanelConfig exported() {
  PanelConfig c;
  CHECK(screen_set(c, "server.host", "192.0.2.10"));
  CHECK(screen_set(c, "server.user", "wall"));
  CHECK(screen_set(c, "server.password", "server-secret-1"));
  CHECK(screen_set(c, "wifi.password", "radio-secret-2"));
  CHECK(screen_set(c, "language", "es"));
  return c;
}

// A derivation that is not PBKDF2: a file sealed with the real one cannot be opened with it.
armor::hash::Digest wrong_derive(std::string_view, const std::uint8_t*, std::size_t, std::uint32_t) { return armor::hash::Digest{}; }

bool has_line(const restore::Preview& p, const std::string& key, const std::string& before, const std::string& after) {
  for (const restore::Line& line : p.lines)
    if (line.key == key) return line.before == before && line.after == after;
  return false;
}
}  // namespace

// Every plain setting away from its default, so that a round trip that loses one shows.
PanelConfig every_setting() {
  PanelConfig c;
  const char* const pairs[][2] = {
      {"server.host", "192.0.2.10"}, {"server.port", "18443"}, {"server.tls", "on"}, {"server.fingerprint", "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"},
      {"server.user", "wall"}, {"link", "on"}, {"wifi", "on"}, {"wifi.ssid", "house"}, {"eth.dhcp", "off"}, {"eth.ip", "192.168.1.50"}, {"eth.mask", "255.255.255.0"},
      {"eth.gw", "192.168.1.1"}, {"eth.dns", "192.168.1.2"}, {"wifi.dhcp", "off"}, {"wifi.ip", "192.168.2.50"}, {"wifi.mask", "255.255.255.0"}, {"wifi.gw", "192.168.2.1"},
      {"wifi.dns", "192.168.2.2"}, {"language", "pt"}, {"screen.off", "600"}, {"screen.brightness", "60"}, {"screen.animations", "off"}, {"time.zone", "Europe/Lisbon"},
      {"time.ntp", "ntp.example.org"}, {"update.check", "off"}, {"watchdog", "off"}, {"watchdog.seconds", "60"}, {"rescue", "on"}, {"rescue.seconds", "600"}, {"web", "on"},
      {"web.http", "off"}, {"web.sources", "192.168.1.0/24"}, {"server.public", "on"}, {"server.public.host", "home.example.org"}, {"server.public.port", "8443"},
      {"server.public.fingerprint", "abcdef0123456789abcdef0123456789abcdef0123456789abcdef0123456789"}, {"wifi2.ssid", "spare"}, {"battery", "on"}, {"battery.capacity", "3000"}, {"battery.low", "10"}, {"battery.calibration", "1050"}, {"battery.curve", "3300:0,4200:100"},
      {"sound", "off"}, {"sound.voice", "on"}, {"sound.volume", "30"}, {"can.ack", "on"},
      {"wifi.prefer", "backup"},
      {"alarm.cell_high", "3500"}, {"alarm.cell_low", "3000"}, {"alarm.spread", "120"}, {"alarm.temp_high", "50"}, {"alarm.temp_low", "5"}, {"alarm.soc_low", "25"}, {"alarm.forget", "120"},
      {"wifi.powersave", "on"}, {"wifi.ht20", "off"}, {"wifi.bars", "-90,-80,-70,-60"}, {"wifi.hysteresis", "4"}, {"link.backoff", "30"}, {"sound.repeat", "on"}, {"view.bank", "on"},
      {"view.topology", "on"}, {"service.voltage", "800"}, {"service.reminder", "30"}, {"service.minutes", "90"},
      {"server.password", "server-secret-1"}, {"wifi.password", "radio-secret-2"}, {"wifi2.password", "spare-secret-3"}, {"server.public.password", "outside-secret-4"}};
  for (const auto& pair : pairs) {
    const bool taken = screen_set(c, pair[0], pair[1]);
    if (!taken) std::printf("  not taken: %s = %s\n", pair[0], pair[1]);
    CHECK(taken);
  }
  return c;
}

// The table of the settings that the first version with the export (0.1.7) wrote, in its order (core/web_config.hpp of that version); 0.1.8 and 0.1.9 wrote the same.
const char* const kTable017[] = {"server.host", "server.port", "server.tls", "server.fingerprint", "server.user", "link", "wifi", "wifi.ssid", "eth.dhcp", "eth.ip", "eth.mask",
                                 "eth.gw", "eth.dns", "wifi.dhcp", "wifi.ip", "wifi.mask", "wifi.gw", "wifi.dns", "language", "screen.off", "screen.brightness", "screen.animations",
                                 "time.zone", "time.ntp", "update.check", "watchdog", "watchdog.seconds", "rescue", "rescue.seconds", "web", "web.http", "web.sources"};

// A file as that version wrote it, rebuilt by hand from its code: no passphrase on the screen, so no secrets; `table` and `extra` stand for another version's table.
std::string file_of(const PanelConfig& c, const std::vector<std::string>& table, const std::vector<std::pair<std::string, std::string>>& extra = {}) {
  armor::json::Writer w;
  w.begin_object().field("format", backup::kFormat).field("version", 1).key("values").begin_object();
  for (const std::string& key : table) w.field(key, screen_value(c, key));
  for (const auto& [key, value] : extra) w.field(key, value);
  w.end_object().end_object();
  return w.str();
}

// The same with its passwords sealed, as save() does, over the table given.
std::string sealed_file_of(const PanelConfig& c, const std::vector<std::string>& table, const std::vector<std::pair<std::string, std::string>>& extra) {
  const std::string plain = file_of(c, table, extra);
  armor::json::Value parsed;
  CHECK(armor::json::parse(plain, parsed));
  const armor::json::Value* values = parsed.get("values");
  const std::uint32_t iterations = backup::kLeastIterations;
  const std::string salt_hex = armor::hash::to_hex(kSalt, backup::kSaltBytes);
  armor::json::Writer secrets;
  secrets.begin_object().field("server.password", c.password).field("wifi.password", c.wifi_password).end_object();
  const armor::seal::Key key = backup::detail::key_of(kPhrase, std::string(reinterpret_cast<const char*>(kSalt), backup::kSaltBytes), iterations);
  const std::string sealed = armor::seal::encrypt(key, kNonce, backup::detail::bound_text(iterations, salt_hex, *values), secrets.str());
  std::string out = plain.substr(0, plain.size() - 1);
  out += ",\"secrets\":{\"kdf\":\"pbkdf2-sha256\",\"cipher\":\"chacha20-poly1305\",\"iterations\":" + std::to_string(iterations) + ",\"salt\":\"" + salt_hex + "\",\"nonce\":\"" +
         armor::hash::to_hex(kNonce, armor::seal::kNonceBytes) + "\",\"data\":\"" + armor::hash::to_hex(reinterpret_cast<const std::uint8_t*>(sealed.data()), sealed.size()) + "\"}}";
  return out;
}

// Setting by setting: what a preview would leave is what the file holds.
bool same_as(const PanelConfig& got, const PanelConfig& want, const std::vector<std::string>& table) {
  bool all = true;
  for (const std::string& key : table)
    if (screen_value(got, key) != screen_value(want, key)) {
      std::printf("  differs: %s (%s, wanted %s)\n", key.c_str(), screen_value(got, key).c_str(), screen_value(want, key).c_str());
      all = false;
    }
  return all;
}

void compatibility() {
  const std::vector<std::string> old_table(std::begin(kTable017), std::end(kTable017));
  const std::vector<std::string> now_table(std::begin(web::kPlainKeys), std::end(web::kPlainKeys));
  const PanelConfig every = every_setting();
  for (const std::string& key : now_table) CHECK(screen_value(every, key) != screen_value(PanelConfig{}, key));   // none left at its default
  // the export of today writes the table of 0.1.7 (and maybe more after it): a file of today is a file of that version
  CHECK(now_table.size() >= old_table.size());
  for (std::size_t i = 0; i < old_table.size(); ++i) CHECK(i < now_table.size() && now_table[i] == old_table[i]);
  CHECK(backup::save(every, "", kSalt, kNonce) == file_of(every, now_table));
  {   // limits that are checked against each other are taken whatever order they come in
    PanelConfig low = PanelConfig{};
    CHECK(screen_set(low, "alarm.temp_low", "10"));
    CHECK(screen_set(low, "alarm.temp_high", "20"));
    PanelConfig high = PanelConfig{};
    CHECK(screen_set(high, "alarm.temp_high", "70"));
    CHECK(screen_set(high, "alarm.temp_low", "20"));
    const restore::Preview up = restore::preview(low, file_of(high, now_table), "");
    CHECK(up.error.empty() && up.refused.empty() && up.next.alarm_temp_high_c == 70 && up.next.alarm_temp_low_c == 20);
  }

  // a file of 0.1.7 to 0.1.9 into a screen of today, both ways: from every setting to the defaults and back; nothing refused, nothing left out
  for (const bool from_defaults : {false, true}) {
    const PanelConfig source = from_defaults ? PanelConfig{} : every;
    const PanelConfig screen = from_defaults ? every : PanelConfig{};
    const restore::Preview p = restore::preview(screen, file_of(source, old_table), "");
    CHECK(p.error.empty() && p.unknown.empty() && p.refused.empty());
    CHECK(p.missing.size() == now_table.size() - old_table.size());
    CHECK(p.lines.size() == old_table.size());
    CHECK(same_as(p.next, source, old_table));
    CHECK(p.next.wifi_password == screen.wifi_password);   // no secrets in that file: the password of the radio network stays
    CHECK(p.next.password == (from_defaults ? std::string() : screen.password));   // the one of the server goes with the server it was for
  }
  // the export of today, export then import, setting by setting, with and without the passwords
  restore::Preview p = restore::preview(PanelConfig{}, backup::save(every, "", kSalt, kNonce), "");
  CHECK(p.error.empty() && p.unknown.empty() && p.refused.empty() && p.missing.empty() && same_as(p.next, every, now_table) && p.next.password.empty());
  p = restore::preview(PanelConfig{}, backup::save(every, kPhrase, kSalt, kNonce, backup::kLeastIterations), kPhrase);
  CHECK(p.error.empty() && same_as(p.next, every, now_table) && p.next.password == every.password && p.next.wifi_password == every.wifi_password);

  // a version with another table (a setting since gone, one not yet there) and a value this version refuses: the rest is taken, each left out is named, the value of now stays
  std::vector<std::string> other_table(old_table.begin(), old_table.end());
  other_table.erase(std::find(other_table.begin(), other_table.end(), "web.sources"));
  const std::vector<std::pair<std::string, std::string>> extra = {{"screen.theme", "dark"}, {"web.edit", "on"}};
  std::string odd = file_of(every, other_table, extra);
  const std::string zone = "\"time.zone\":\"Europe/Lisbon\"";
  odd.replace(odd.find(zone), zone.size(), "\"time.zone\":\"Nowhere/Never\"");
  p = restore::preview(PanelConfig{}, odd, "");
  CHECK(p.error.empty() && p.unknown.size() == 2 && p.unknown[0] == "screen.theme" && p.unknown[1] == "web.edit" && !p.next.web_edit);
  CHECK(p.refused.size() == 1 && p.refused[0] == "time.zone" && p.next.time_zone == PanelConfig{}.time_zone);
  CHECK(std::find(p.missing.begin(), p.missing.end(), "web.sources") != p.missing.end() && p.next.web_sources.empty());
  CHECK(p.next.host == "192.0.2.10" && p.next.language == "pt");
  const std::string said = restore::preview_json(p);
  CHECK(said.find("\"unknown\":[\"screen.theme\",\"web.edit\"]") != std::string::npos && said.find("\"refused\":[\"time.zone\"]") != std::string::npos);
  // the same table sealed with passwords: it opens (what is authenticated is the file as written), and a changed value still does not
  const std::string odd_sealed = sealed_file_of(every, other_table, extra);
  p = restore::preview(PanelConfig{}, odd_sealed, kPhrase);
  CHECK(p.error.empty() && p.has_secrets && p.next.password == every.password && p.unknown.size() == 2);
  std::string tampered = odd_sealed;
  tampered.replace(tampered.find("\"house\""), 7, "\"hovse\"");
  CHECK(restore::preview(PanelConfig{}, tampered, kPhrase).error == "wrong_passphrase");
  // a file that changes nothing still names what it left out
  p = restore::preview(every, file_of(every, old_table, {{"screen.theme", "dark"}}), "");
  CHECK(p.error == "unchanged" && p.unknown.size() == 1 && restore::preview_json(p).find("screen.theme") != std::string::npos);
}

int main() {
  // the folders offered: only names an export makes, each once, the newest first, never a path
  CHECK(restore::folder_ok("20261210-101500") && restore::folder_ok("up-42") && restore::folder_ok("20261210-101500-2"));
  for (const char* bad : {"", ".", "..", "../x", "a/b", "a\\b", ".hidden", "with space", "x:y", "dos?"}) CHECK(!restore::folder_ok(bad));
  CHECK(!restore::folder_ok(std::string(49, 'a')) && restore::folder_ok(std::string(48, 'a')));
  const std::vector<std::string> listed = restore::offered({"20251201-080000", "../etc", "up-7", "up-100", "20261210-101500", "20261210-101500", ".x", "20261210-101500-2", "other"});
  CHECK(listed.size() == 6 && listed[0] == "20261210-101500-2" && listed[1] == "20261210-101500" && listed[2] == "20251201-080000" && listed[3] == "up-100" && listed[4] == "up-7" &&
        listed[5] == "other");
  std::vector<std::string> many;
  for (int i = 0; i < 100; ++i) many.push_back("f" + std::to_string(100 + i));
  CHECK(restore::offered(many).size() == restore::kMaxListed && restore::offered(many).front() == "f199");
  CHECK(restore::folders_json({"a", "b"}) == "{\"folders\":[\"a\",\"b\"]}");

  // a file without passwords against a screen that holds others: each change with its values, the passwords kept, a restart because the server changes
  const PanelConfig source = exported();
  const std::string open = backup::save(source, "", kSalt, kNonce);
  PanelConfig screen;
  CHECK(screen_set(screen, "server.password", "kept-password"));
  screen.battery_orders = true;
  restore::Preview p = restore::preview(screen, open, "");
  CHECK(p.error.empty() && !p.has_secrets && p.secrets.size() == 1 && p.restart && p.orders_off && !p.token.empty());
  CHECK(has_line(p, "server.host", "", "192.0.2.10") && has_line(p, "server.user", "", "wall") && has_line(p, "language", "en", "es"));
  CHECK(p.next.password.empty() && p.secrets.size() == 1 && p.secrets[0] == "server.password" && !p.next.battery_orders && p.base.battery_orders && restore::same_settings(p.base, screen));
  const std::string shown = restore::preview_json(p);
  CHECK(shown.find("kept-password") == std::string::npos && shown.find("\"before\":\"en\"") != std::string::npos && shown.find("\"token\":\"" + p.token + "\"") != std::string::npos);

  // the same server in the file keeps the password; another user on the same address loses it too
  PanelConfig same_server = source;
  CHECK(screen_set(same_server, "server.password", "kept-password"));
  CHECK(screen_set(same_server, "language", "de"));
  restore::Preview kept_pw = restore::preview(same_server, open, "");
  CHECK(kept_pw.error.empty() && kept_pw.next.password == "kept-password" && kept_pw.secrets.empty());
  PanelConfig other_user = same_server;
  CHECK(screen_set(other_user, "server.user", "someone-else"));
  restore::Preview other_pw = restore::preview(other_user, open, "");
  CHECK(other_pw.error.empty() && other_pw.next.password.empty() && other_pw.secrets.size() == 1);

  // only settings used at once: no restart, the switch of the orders stays
  PanelConfig near = source;
  CHECK(screen_set(near, "language", "de") && screen_set(near, "screen.brightness", "40"));
  near.battery_orders = true;
  p = restore::preview(near, open, "");
  CHECK(p.error.empty() && !p.restart && !p.orders_off && p.lines.size() == 2 && has_line(p, "screen.brightness", "40", "80"));
  // the same settings: nothing to apply
  p = restore::preview(source, open, "");
  CHECK(p.error == "unchanged" && p.lines.empty());

  // with passwords: the passphrase is asked, a wrong one or a wrong derivation opens nothing, the right one names the passwords and never shows them
  const std::string sealed = backup::save(source, kPhrase, kSalt, kNonce, backup::kLeastIterations);
  CHECK(restore::preview(PanelConfig{}, sealed, "").error == "needs_passphrase");
  CHECK(restore::preview(PanelConfig{}, sealed, "").has_secrets);
  CHECK(restore::preview(PanelConfig{}, sealed, "another passphrase").error == "wrong_passphrase");
  CHECK(restore::preview(PanelConfig{}, sealed, kPhrase, &wrong_derive).error == "wrong_passphrase");
  p = restore::preview(PanelConfig{}, sealed, kPhrase);
  CHECK(p.error.empty() && p.has_secrets && p.restart && p.secrets.size() == 2 && p.secrets[0] == "server.password" && p.secrets[1] == "wifi.password");
  CHECK(p.next.password == "server-secret-1" && p.next.wifi_password == "radio-secret-2");
  const std::string with_secrets = restore::preview_json(p);
  CHECK(with_secrets.find("secret-1") == std::string::npos && with_secrets.find("secret-2") == std::string::npos && with_secrets.find("\"server.password\"") != std::string::npos);
  // an error answers no change and keeps the settings of now
  p = restore::preview(source, "{\"format\":\"something else\"}", "");
  CHECK(p.error == "invalid" && p.lines.empty() && p.token.empty() && restore::same_settings(p.next, source));
  CHECK(restore::preview_json(p) == "{\"error\":\"invalid\",\"has_secrets\":false}");

  // the token: another file, a changed setting or a changed password gives another one; the same of both gives the same
  const std::string token = restore::token_of(screen, open);
  CHECK(token.size() == 64 && token == restore::token_of(screen, open));
  CHECK(token != restore::token_of(screen, open + " "));
  PanelConfig moved = screen;
  CHECK(screen_set(moved, "screen.off", "60"));
  CHECK(token != restore::token_of(moved, open) && !restore::same_settings(moved, screen));
  PanelConfig other_password = screen;
  other_password.wifi_password = "changed";
  CHECK(token != restore::token_of(other_password, open) && !restore::same_settings(other_password, screen));
  PanelConfig orders = screen;
  orders.battery_orders = false;
  CHECK(token != restore::token_of(orders, open));
  CHECK(token.find("kept-password") == std::string::npos);

  // what a browser sends: a folder with a good name or the text of a file, not both and not neither
  restore::Request r = restore::request_of("{\"folder\":\"20261210-101500\",\"passphrase\":\"p\",\"token\":\"t\"}");
  CHECK(r.valid && r.folder == "20261210-101500" && r.passphrase == "p" && r.token == "t" && r.text.empty());
  CHECK(restore::request_of("{\"text\":\"{}\"}").valid);
  CHECK(!restore::request_of("{\"folder\":\"a\",\"text\":\"{}\"}").valid);
  CHECK(!restore::request_of("{}").valid && !restore::request_of("not json").valid);
  CHECK(!restore::request_of("{\"folder\":\"../../x\"}").valid);
  CHECK(!restore::request_of("{\"text\":\"" + std::string(backup::kMaxFile + 1, 'a') + "\"}").valid);
  CHECK(!restore::request_of("{\"text\":\"x\",\"passphrase\":\"" + std::string(backup::kMaxPassphrase + 1, 'a') + "\"}").valid);
  // a passphrase is refused over plain HTTP, as for the export; a file without passwords goes either way
  CHECK(restore::request_refusal(r, false) == "https_only");
  CHECK(restore::request_refusal(r, true).empty());
  CHECK(restore::request_refusal(restore::request_of("{\"text\":\"{}\"}"), false).empty());
  compatibility();
  FINISH("test_config_import");
}
