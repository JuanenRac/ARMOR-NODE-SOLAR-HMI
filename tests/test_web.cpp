// ARMOR-NODE-SOLAR-HMI host tests - the web access: off until switched on, its paths and answers, the allowed networks and what the settings keep.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#include <cstdint>
#include <string>

#include "check.hpp"
#include "panel_config.hpp"
#include "panel_console.hpp"
#include "web_api.hpp"
#include "web_auth.hpp"
#include "web_data.hpp"
#include "web_edit.hpp"

using namespace armor::solarhmi;

namespace {

// A stand-in for the password hash of the board.
std::string hash_for_test(std::string_view text, std::string_view salt) { return std::string(salt) + ":" + std::to_string(std::string(text).size()) + std::string(text.rbegin(), text.rend()); }

std::string login_body(const std::string& user, const std::string& word) { return "{\"user\":\"" + user + "\",\"password\":\"" + word + "\"}"; }

void sign_in() {
  armor::auth::UserStore users;
  web::Gate gate;
  const std::string good = std::string("good") + "-words-1";   // put together here: no ready-made password in the sources
  const std::string token(64, 'a');
  CHECK(web::account_name(users).empty());
  // no account yet: nobody signs in, and the web cannot make one
  CHECK(gate.login(users, 1, login_body("admin", good), token, 0, hash_for_test).error == "setup_required");
  CHECK(!web::set_account(users, "ad", good, "salt", hash_for_test));
  CHECK(!web::set_account(users, "admin", "short", "salt", hash_for_test));
  CHECK(users.empty());
  CHECK(web::set_account(users, "admin", good, "salt", hash_for_test));
  CHECK(web::set_account(users, "owner", good, "salt2", hash_for_test));   // one account: the new one replaces it
  CHECK(users.users().size() == 1 && web::account_name(users) == "owner");

  CHECK(gate.login(users, 1, "not json", token, 0, hash_for_test).status == 400);
  CHECK(gate.login(users, 1, std::string(web::kMaxBody + 1, ' '), token, 0, hash_for_test).status == 400);
  CHECK(gate.login(users, 1, login_body("owner", good), "short", 0, hash_for_test).status == 500);
  const web::LoginAnswer in = gate.login(users, 1, login_body("owner", good), token, 1000, hash_for_test);
  CHECK(in.status == 200 && in.token == token && in.error.empty());
  CHECK(gate.who(token, 2000) == "owner");
  CHECK(gate.who(std::string(64, 'b'), 2000).empty());
  CHECK(gate.who(token, 2000 + armor::auth::kSessionIdleMs + 1).empty());   // idle too long
  CHECK(gate.login(users, 1, login_body("owner", good), token, 5000, hash_for_test).status == 200);
  gate.logout(token);
  CHECK(gate.who(token, 5001).empty());
  CHECK(gate.login(users, 1, login_body("owner", good), token, 6000, hash_for_test).status == 200);
  gate.end_all();
  CHECK(gate.who(token, 6001).empty());

  // five wrong ones and the address waits, even with the right one
  for (int i = 0; i < 5; ++i) CHECK(gate.login(users, 7, login_body("owner", "wrong-words"), token, 10000, hash_for_test).status == 401);
  const web::LoginAnswer wait = gate.login(users, 7, login_body("owner", good), token, 10001, hash_for_test);
  CHECK(wait.status == 429 && wait.wait_s > 0);
  CHECK(web::wait_json(wait).find("\"wait_s\":") != std::string::npos);
  // the account is guarded too, from another address
  CHECK(gate.login(users, 8, login_body("owner", good), token, 10002, hash_for_test).status == 429);

  // the cookie
  CHECK(web::token_of("a=1; armor_session_tls=abc; b=2") == "abc");
  CHECK(web::token_of("armor_session_tls=xyz") == "xyz");
  CHECK(web::token_of("armor_session=abc").empty());
  CHECK(web::token_of("").empty());
  const std::string cookie = web::cookie_value(token, web::kCookieSeconds);
  CHECK(cookie.find("HttpOnly") != std::string::npos && cookie.find("Secure") != std::string::npos && cookie.find("SameSite=Strict") != std::string::npos);

  // the console
  PanelConfig config;
  const ConsoleResult made = console_line(config, "web account owner some words here");
  CHECK(made.action == ConsoleAction::kWebAccount && made.argument == "owner some words here" && made.answer.empty());
  CHECK(console_line(config, "web forget").action == ConsoleAction::kWebForget);
  CHECK(console_line(config, "web account").action == ConsoleAction::kNone);
}

// No page is ever told a secret; a figure the equipment does not give is null, never zero.
void pages() {
  PanelConfig config;
  const std::string hidden = std::string("hidden") + "-value-77";
  config.password = hidden;
  config.wifi_password = hidden;
  config.user = "panel";
  web::BoardFacts facts;
  facts.ethernet_address = "192.168.1.60";
  facts.about = {{"about_version", "0.0.7"}};
  const std::string settings = web::settings_json(config, facts), network = web::network_json(config, facts);
  CHECK(settings.find(hidden) == std::string::npos && network.find(hidden) == std::string::npos);
  CHECK(settings.find("\"password_set\":true") != std::string::npos);
  CHECK(network.find("\"wifi_password_set\":true") != std::string::npos);
  CHECK(network.find("192.168.1.60") != std::string::npos);
  CHECK(web::about_json(facts).find("about_version") != std::string::npos);

  Snapshot snapshot;
  snapshot.totals.pv_w = 1500.0;
  Battery battery;
  battery.node = "node \"one\"";
  snapshot.batteries.push_back(battery);
  snapshot.inverters.push_back(Inverter{});
  const std::string solar = web::solar_json(snapshot, Link::kStale);
  CHECK(solar.find("\"link\":\"stale\"") != std::string::npos);
  CHECK(solar.find("\"load_w\":null") != std::string::npos);
  CHECK(solar.find("node \\\"one\\\"") != std::string::npos);
  armor::json::Value document;
  CHECK(armor::json::parse(solar, document) && document.is_object());
}

// A change is taken whole or not at all, a copy holds no password, and nobody locks themselves out.
void changes() {
  const std::uint32_t browser = 0xC0A80132u;   // 192.168.1.50
  PanelConfig config;
  const std::string hidden = std::string("hidden") + "-value-78";
  config.password = hidden;
  web::EditAnswer answer = web::apply_edit(config, "{\"set\":{\"server.host\":\"panel.lan\",\"server.password\":\"\",\"eth.dhcp\":\"off\"}}", browser);
  CHECK(answer.ok && config.host == "panel.lan" && config.password == hidden && !config.ethernet.dhcp);
  answer = web::apply_edit(config, "{\"set\":{\"server.host\":\"other.lan\",\"server.port\":\"none\"}}", browser);
  CHECK(!answer.ok && answer.error == "value_refused" && answer.key == "server.port" && config.host == "panel.lan");
  CHECK(web::apply_edit(config, "{\"set\":{\"update\":\"on\"}}", browser).error == "unknown_key");
  CHECK(web::apply_edit(config, "{\"set\":{\"pin\":\"1234\"}}", browser).error == "unknown_key");
  CHECK(web::apply_edit(config, "{\"set\":{\"link\":true}}", browser).error == "value_refused");
  CHECK(web::apply_edit(config, "{\"set\":{}}", browser).error == "invalid");
  CHECK(web::apply_edit(config, "[]", browser).error == "invalid");
  CHECK(web::apply_edit(config, std::string(web::kMaxEdit + 1, ' '), browser).error == "invalid");
  CHECK(web::apply_edit(config, "{\"set\":{\"web.sources\":\"10.0.0.0/8\"}}", browser).error == "would_lock_out");
  CHECK(web::apply_edit(config, "{\"set\":{\"web.sources\":\"192.168.1.0/24\"}}", browser).ok);
  CHECK(config.web_sources == "192.168.1.0/24");

  const std::string copy = web::backup_json(config);
  CHECK(copy.find(hidden) == std::string::npos && copy.find("password") == std::string::npos);
  PanelConfig restored;
  restored.password = hidden;
  CHECK(web::apply_edit(restored, copy, browser).ok);
  CHECK(restored.host == "panel.lan" && !restored.ethernet.dhcp && restored.web_sources == config.web_sources && restored.password == hidden);
  CHECK(web::edit_json({true, "", ""}).find("restart_required") != std::string::npos);
  CHECK(web::edit_json({false, "value_refused", "link"}) == "{\"error\":\"value_refused\",\"key\":\"link\"}");
  CHECK(web::route_of("/api/v1/backup") == web::Route::kBackup && web::route_of("/api/v1/update/install") == web::Route::kInstall && web::route_of("/api/v1/restart") == web::Route::kRestart);
}

}  // namespace

int main() {
  // off by default, also for the settings of an older image
  CHECK(!PanelConfig{}.web_on);
  CHECK(!read_config("{\"host\":\"a\"}").web_on);
  CHECK(read_config("{}").web_sources.empty());

  // the console and the keyboard of the screen switch it and check the list
  PanelConfig config;
  CHECK(console_line(config, "set web on").action == ConsoleAction::kSave);
  CHECK(config.web_on);
  CHECK(console_line(config, "set web.sources 192.168.0.0/24, 10.0.0.7").action == ConsoleAction::kSave);
  CHECK(console_line(config, "set web.sources anywhere").action == ConsoleAction::kNone);
  CHECK(config.web_sources == "192.168.0.0/24, 10.0.0.7");
  CHECK(screen_value(config, "web") == "on");
  CHECK(screen_value(config, "web.sources") == config.web_sources);
  const PanelConfig again = read_config(config_json(config));
  CHECK(again.web_on && again.web_sources == config.web_sources);
  CHECK(screen_set(config, "web.sources", ""));
  CHECK(config.web_sources.empty());
  CHECK(screen_set(config, "web", "off"));
  CHECK(!config.web_on);

  // a stored list that cannot be read switches the access off instead of opening it to everybody
  const PanelConfig broken = read_config("{\"web_on\":true,\"web_sources\":\"anywhere\"}");
  CHECK(!broken.web_on && broken.web_sources.empty());

  // the paths
  CHECK(web::route_of("/api/v1/session") == web::Route::kSession);
  CHECK(web::route_of("/api/v1/status?x=1") == web::Route::kStatus);
  CHECK(web::route_of("/api/v1/config") == web::Route::kNotFound);
  CHECK(web::route_of("/") == web::Route::kNotFound);
  CHECK(web::route_of("/api/v1/solar") == web::Route::kSolar && web::route_of("/api/v1/about") == web::Route::kAbout);
  CHECK(web::asset_of("/") == 0 && web::asset_of("/app.js?v=1") == 1 && web::asset_of("/text.js") == 2 && web::asset_of("/style.css") == 3);
  CHECK(web::asset_of("/../secret") == -1 && web::asset_of("/api/v1/solar") == -1);
  pages();
  changes();

  // the answers say no address, no name of a network and no secret
  const std::string session = web::session_json("0.0.7", "es", "", false);
  CHECK(session.find("\"authenticated\":false") != std::string::npos);
  CHECK(session.find("\"language\":\"es\"") != std::string::npos);
  CHECK(session.find("\"setup\":true") != std::string::npos);
  CHECK(web::session_json("0.0.7", "es", "ana", true).find("\"authenticated\":true") != std::string::npos);
  CHECK(web::route_of("/api/v1/login") == web::Route::kLogin && web::route_of("/api/v1/logout") == web::Route::kLogout);
  sign_in();
  web::Status status;
  status.version = "0.0.7";
  status.link = "reading";
  status.internal_free = 150000;
  const std::string text = web::status_json(status);
  CHECK(text.find("\"internal_free\":150000") != std::string::npos);
  CHECK(text.find("password") == std::string::npos);
  CHECK(web::error_json("busy") == "{\"error\":\"busy\"}");

  // memory
  CHECK(!web::may_start(web::kStartFloor - 1));
  CHECK(web::may_start(web::kStartFloor));
  CHECK(!web::may_serve(web::kServeFloor - 1));
  CHECK(web::may_serve(web::kServeFloor));

  // the certificate: its name and its fingerprint as a browser writes it
  const std::uint8_t mac[6] = {0x01, 0x02, 0x03, 0x0a, 0xbc, 0xff};
  CHECK(web::certificate_name(mac) == "armor-solar-hmi-0abcff");
  const std::string hex = std::string(32, 'a') + std::string(32, '1');
  CHECK(web::fingerprint_line(hex, 0) == "AA:AA:AA:AA:AA:AA:AA:AA:AA:AA:AA:AA:AA:AA:AA:AA");
  CHECK(web::fingerprint_line(hex, 1).substr(0, 6) == "11:11:");
  CHECK(web::fingerprint_line("abc", 0).empty());
  CHECK(web::fingerprint_line(hex, 2).empty());
  FINISH("test_web");
}
