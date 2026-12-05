// ARMOR-NODE-SOLAR-HMI host tests - the web access: off until switched on, its paths and answers, the allowed networks and what the settings keep.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#include <cstdint>
#include <string>

#include "check.hpp"
#include "log_ring.hpp"
#include "web_board.hpp"
#include "panel_config.hpp"
#include "panel_console.hpp"
#include "web_api.hpp"
#include "web_auth.hpp"
#include "web_config.hpp"
#include "web_data.hpp"
#include "web_firmware.hpp"
#include "web_history.hpp"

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
  CHECK(web::about_json(facts).find("\"active\":false") != std::string::npos);
  CHECK(web::about_json(facts).find("\"look_age_s\":-1,\"look_reason\":\"\"") != std::string::npos);   // no look yet
  facts.update_look_age_s = 720;
  facts.update_look_reason = "low_memory";
  CHECK(web::about_json(facts).find("\"look_age_s\":720,\"look_reason\":\"low_memory\"") != std::string::npos);
  facts.progress = {armor::solarhmi::update_progress::Phase::kDownload, 512000, 1024000, false};
  CHECK(web::about_json(facts).find("\"phase\":\"download\",\"percent\":50,\"kb\":500") != std::string::npos);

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

  // the whole of each equipment, named with the words of the screen; what was not told has no row
  Module module;
  module.n = 1;
  module.present = true;
  module.cells_v = {3.31, 3.64};
  module.counters = {{"bat_ov_times", 2.0}};
  snapshot.batteries.front().stack.push_back(module);
  snapshot.batteries.front().soc_percent = 55.0;
  const std::string spanish = web::solar_json(snapshot, Link::kOnline, "es");
  CHECK(armor::json::parse(spanish, document) && document.get("view") != nullptr);
  CHECK(spanish.find("Estado de carga") != std::string::npos && spanish.find("55 %") != std::string::npos);
  CHECK(spanish.find("3.640 V") != std::string::npos && spanish.find("Bat OV Times") != std::string::npos);
  // the lines of the summary of an inverter say "--" for what is not known; everywhere else a figure that was not told has no row
  std::string told = spanish;
  CHECK(told.find("\"brief\":[") != std::string::npos && told.find("\"--\"]") != std::string::npos);
  for (std::size_t at = told.find("\"brief\":["); at != std::string::npos; at = told.find("\"brief\":[")) {
    const std::size_t end = told.find("\"rows\":", at);
    CHECK(end != std::string::npos);
    if (end == std::string::npos) break;
    told.erase(at, end - at);
  }
  CHECK(told.find("\"--\"],[") == std::string::npos);
  CHECK(web::language_of("/api/v1/solar?lang=de") == "de" && web::language_of("/api/v1/solar").empty());
}

// The clock view, the energy flow, the moving icons, the charts and the preparation of firmware of the web access: the same rules as the screen, and nothing that sends.
void parity() {
  Snapshot snapshot;
  snapshot.totals.pv_w = 1500.0;
  snapshot.totals.load_w = 700.0;
  Inverter inverter;
  inverter.node = "n1";
  inverter.device = "inv";
  inverter.mode = "line";
  inverter.reported_mode = "bypass";
  inverter.grid_v = 230.0;
  inverter.out_w = 700.0;
  snapshot.inverters.push_back(inverter);
  armor::json::Value document;
  const std::string live = web::solar_json(snapshot, Link::kOnline, "en");
  CHECK(armor::json::parse(live, document) && document.get("energy") != nullptr);
  CHECK(live.find("\"bypass\":true") != std::string::npos && live.find("\"halo\":\"bypass\"") != std::string::npos && live.find("\"animate\":true") != std::string::npos);
  CHECK(live.find("\"dir\":\"forward\"") != std::string::npos);
  // nothing moves for an old reading
  const std::string old = web::solar_json(snapshot, Link::kStale, "en", false);
  CHECK(old.find("\"dir\":\"forward\"") == std::string::npos && old.find("\"bypass\":false") != std::string::npos && old.find("\"animate\":false") != std::string::npos);

  CHECK(web::route_of("/api/v1/history?i=0") == web::Route::kHistory && web::route_of("/api/v1/firmware") == web::Route::kFirmware);
  const web::HistoryQuery q = web::history_query("/api/v1/history?lang=es&kind=1&i=0&chart=9999&range=7&zoom=9&pan=999");
  CHECK(q.inverter && q.index == 0 && q.chart == 0 && q.range == 0 && q.zoom.level == kMaxZoom);
  std::string node, device;
  CHECK(web::history_subject(snapshot, q, node, device) && node == "n1" && device == "inv");
  CHECK(!web::history_subject(snapshot, web::history_query("/api/v1/history?i=3"), node, device));
  HistoryReply reply;
  const web::HistoryQuery first = web::history_query("/api/v1/history?kind=1&i=0");
  std::string charts = web::history_json(snapshot, first, reply, "en");
  CHECK(armor::json::parse(charts, document) && charts.find("\"loading\":true") != std::string::npos && charts.find("\"plot\":{}") != std::string::npos);
  reply.history.node = "n1";
  reply.history.device = "inv";
  reply.history.minutes = kRangeMinutes[0];
  for (int i = 0; i < 5; ++i) {
    HistoryPoint point;
    point.t_ms = 1000000 + i * 60000;
    point.v[static_cast<std::size_t>(Metric::kPv)] = 100.0 * i;
    reply.history.points.push_back(point);
  }
  charts = web::history_json(snapshot, first, reply, "en");
  CHECK(armor::json::parse(charts, document) && charts.find("\"series\":[") != std::string::npos && charts.find("\"loading\":false") != std::string::npos);

  // firmware: only a file the card lists is read, and nothing is recorded in a demonstration
  int chosen = 0, recorded = 0;
  web::FirmwareBoard board;
  board.list = [] { return fw::Listing{2, {{"/firmware/a.bin", 10}}}; };
  board.reading = [] {
    fw::Reading file;
    file.phase = fw::Phase::kDone;
    file.name = "/firmware/a.bin";
    file.size = 10;
    file.sha256 = std::string(64, 'a');
    return file;
  };
  board.choose = [&chosen](const std::string&) { ++chosen; };
  board.record = [&recorded](const std::string&) {
    ++recorded;
    return true;
  };
  CHECK(web::firmware_order("{\"action\":\"choose\",\"file\":\"/other\"}", false, snapshot, true, board).status == 409 && chosen == 0);
  CHECK(web::firmware_order("{\"action\":\"choose\",\"file\":\"/firmware/a.bin\"}", false, snapshot, true, board).status == 200 && chosen == 1);
  CHECK(web::firmware_order("{\"action\":\"send\",\"file\":\"/firmware/a.bin\"}", false, snapshot, true, board).status == 400);
  CHECK(web::firmware_order("{\"action\":\"record\",\"file\":\"/firmware/a.bin\"}", true, snapshot, false, board).status == 409 && recorded == 0);
  CHECK(web::firmware_order("{\"action\":\"record\",\"file\":\"/firmware/a.bin\"}", false, snapshot, true, board).status == 200 && recorded == 1);
  const std::string page = web::firmware_json(board.list(), board.reading(), snapshot, false, "en");
  CHECK(armor::json::parse(page, document) && page.find("fwp_") == std::string::npos && page.find("SHA-256") != std::string::npos);
}

// HTTP and HTTPS give the same access: one table of endpoints for both, the same paths and pages, HTTP/1.1 only in the handshake, and only the cookie differs.
void http_and_https() {
  // one GET and one POST of "/*": the two servers register exactly this table, so a path exists on both or on neither
  CHECK(web::kEndpointCount == 2);
  CHECK(web::kEndpoints[0].method == web::Method::kGet && std::string(web::kEndpoints[0].uri) == "/*");
  CHECK(web::kEndpoints[1].method == web::Method::kPost && std::string(web::kEndpoints[1].uri) == "/*");
  CHECK(web::kPort == 443 && web::kPlainPort == 80 && web::kPort != web::kPlainPort);
  // what a path means does not depend on how the browser came: the routes and the files are decided by the path alone
  const char* paths[] = {"/", "/index.html", "/app.js", "/text.js", "/style.css", "/api/v1/session", "/api/v1/status", "/api/v1/login", "/api/v1/logout",
                         "/api/v1/solar", "/api/v1/network", "/api/v1/settings", "/api/v1/about", "/api/v1/nothing", "/../x"};
  int files = 0, routes = 0;
  for (const char* path : paths) {
    if (web::asset_of(path) >= 0) ++files;
    if (web::route_of(path) != web::Route::kNotFound) ++routes;
  }
  CHECK(files == 5 && routes == 8);   // the page, its program, its words and its look; and the eight API paths
  // the TLS handshake offers HTTP/1.1 and nothing else: never h2
  CHECK(web::alpn_is_http11_only());
  CHECK(std::string(web::kAlpnProtocols[0]) == "http/1.1" && web::kAlpnProtocols[1] == nullptr);
  for (const char* const* p = web::kAlpnProtocols; *p != nullptr; ++p) CHECK(std::string(*p).find("h2") == std::string::npos);
  // the headers of an answer fit: the security ones, the cookie and the close
  CHECK(web::kMaxResponseHeaders >= 8);
  // the cookie: Secure over HTTPS only, because a browser does not keep it from a plain HTTP address
  const std::string over_https = web::cookie_value("t", 60, true), over_http = web::cookie_value("t", 60, false);
  CHECK(over_https.find("Secure") != std::string::npos);
  CHECK(over_http.find("Secure") == std::string::npos);
  CHECK(over_http.find("HttpOnly") != std::string::npos && over_http.find("SameSite=Strict") != std::string::npos && over_http.find("Max-Age=60") != std::string::npos);
  CHECK(web::cookie_value("t", 60) == over_https);
  // a session made over HTTP is the same session over HTTPS: the token is read from the cookie of either
  CHECK(web::token_of(over_http.substr(0, over_http.find(';'))) == "t" && web::token_of(over_https.substr(0, over_https.find(';'))) == "t");
  // the setting: on by default (with the access on), kept, switched by the console and shown
  CHECK(PanelConfig{}.web_http);
  CHECK(read_config("{}").web_http && !read_config("{\"web_http\":false}").web_http);
  PanelConfig config;
  CHECK(console_line(config, "set web.http off").action == ConsoleAction::kSave);
  CHECK(!config.web_http && screen_value(config, "web.http") == "off");
  CHECK(!read_config(config_json(config)).web_http);
  CHECK(screen_set(config, "web.http", "on") && config.web_http);
  CHECK(web::settings_json(config, web::BoardFacts{}).find("\"web_http\":true") != std::string::npos);
}

// Changes from a browser: off by default, the same checks as the screen, all or nothing, no secret ever given back.
void changes() {
  const std::uint32_t browser = (192u << 24) | (168u << 16) | (1u << 8) | 20u;
  PanelConfig config;
  CHECK(!config.web_edit && !read_config("{}").web_edit);
  CHECK(web::apply_change(config, "{\"values\":{\"language\":\"es\"}}", browser).error == "edit_off");
  CHECK(config.language == "en");
  CHECK(screen_set(config, "web.edit", "on") && config.web_edit && read_config(config_json(config)).web_edit);
  web::Change change = web::apply_change(config, "{\"values\":{\"language\":\"es\",\"screen.brightness\":\"40\"}}", browser);
  CHECK(change.status == 200 && !change.restart && config.language == "es" && config.screen_brightness == 40);
  change = web::apply_change(config, "{\"values\":{\"server.host\":\"armor.local\"}}", browser);
  CHECK(change.status == 200 && change.restart && config.host == "armor.local");
  // all or nothing
  change = web::apply_change(config, "{\"values\":{\"language\":\"fr\",\"server.port\":\"70000\"}}", browser);
  CHECK(change.status == 400 && change.key == "server.port" && config.language == "es");
  CHECK(web::apply_change(config, "{\"values\":{\"screen.brightness\":\"5\"}}", browser).status == 400);
  // what stays at the screen
  for (const char* key : {"web.edit", "pin", "web.password", "web.user", "update", "nothing"})
    CHECK(web::apply_change(config, std::string("{\"values\":{\"") + key + "\":\"on\"}}", browser).status == 400);
  CHECK(web::apply_change(config, "{\"values\":{\"language\":1}}", browser).status == 400);
  CHECK(web::apply_change(config, "{}", browser).status == 400 && web::apply_change(config, "x", browser).status == 400);
  // secrets: empty keeps, "-" clears, and none is written to a page
  const std::string hidden = std::string("kept") + "-value-31";
  CHECK(web::apply_change(config, "{\"values\":{\"wifi.password\":\"" + hidden + "\"}}", browser).restart);
  CHECK(!web::apply_change(config, "{\"values\":{\"wifi.password\":\"\"}}", browser).restart && config.wifi_password == hidden);
  const std::string page = web::config_values_json(config);
  CHECK(page.find(hidden) == std::string::npos && page.find("\"wifi.password\":true") != std::string::npos && page.find("\"edit\":true") != std::string::npos);
  armor::json::Value document;
  CHECK(armor::json::parse(page, document) && document.get("values")->string_or("screen.brightness", "") == "40");
  CHECK(web::apply_change(config, "{\"values\":{\"wifi.password\":\"-\"}}", browser).status == 200 && config.wifi_password.empty());
  // a copy of the settings goes back as a whole
  std::string copy = "{\"values\":{";
  for (const char* key : web::kPlainKeys) copy += std::string("\"") + key + "\":\"" + screen_value(config, key) + "\",";
  copy.back() = '}';
  copy += "}";
  PanelConfig other;
  other.web_edit = true;
  CHECK(web::apply_change(other, copy, browser).status == 200 && other.host == "armor.local" && other.screen_brightness == 40);
  // a list that would shut the browser out is refused
  change = web::apply_change(config, "{\"values\":{\"web.sources\":\"10.0.0.0/8\"}}", browser);
  CHECK(change.error == "would_lock_out" && config.web_sources.empty());
  CHECK(web::apply_change(config, "{\"values\":{\"web.sources\":\"192.168.1.0/24\"}}", browser).status == 200);
  CHECK(web::change_json({400, "refused", "server.port", false}) == "{\"error\":\"refused\",\"key\":\"server.port\"}");
}

// What starts with how much memory, and what the main loop does with the servers.
void states() {
  using web::State;
  using web::Step;
  CHECK(web::plan(false, true, 1000000) == State::kNoNetwork);
  CHECK(web::plan(true, true, web::kStartFloor) == State::kRunning);
  CHECK(web::plan(true, true, web::kStartFloor - 1) == State::kHttpOnlyMemory);
  CHECK(web::plan(true, false, web::kStartFloor - 1) == State::kLowMemory);
  CHECK(web::plan(true, true, 3 * 1024) == State::kLowMemory);   // what a screen out of memory has left
  CHECK(web::step(false, false, false, -1) == Step::kNothing);
  CHECK(web::step(true, false, false, -1) == Step::kStart);
  CHECK(web::step(true, false, true, 5) == Step::kNothing);
  CHECK(web::step(true, false, true, web::kRetryAfterS) == Step::kStart);
  CHECK(web::step(true, true, true, 5000) == Step::kNothing);
  CHECK(web::step(true, true, false, 5) == Step::kStop);
  CHECK(web::step(false, true, true, 5) == Step::kStop);
  CHECK(web::serving(State::kHttpOnlyMemory) && !web::https_up(State::kHttpOnlyMemory) && web::http_up(State::kHttpOnlyMemory, true));
  CHECK(!web::serving(State::kLowMemory) && !web::serving(State::kOff) && !web::http_up(State::kRunning, false));
  for (State state : {State::kOff, State::kHttpOnlyMemory, State::kHttpOnlyFailed, State::kHttpsOnly, State::kNoNetwork, State::kLowMemory, State::kNoCertificate, State::kServerFailed})
    CHECK(std::string(web::state_word(state)).rfind("web_", 0) == 0);
  CHECK(std::string(web::state_word(State::kRunning)).empty());
  CHECK(web::route_of("/api/v1/password") == web::Route::kPassword && web::route_of("/api/v1/restart") == web::Route::kRestart);
  CHECK(web::route_of("/api/v1/update") == web::Route::kInstall && web::route_of("/api/v1/thresholds") == web::Route::kThresholds);
  CHECK(web::route_of("/api/v1/update/check") == web::Route::kCheckNow && web::route_of("/api/v1/update/image") == web::Route::kUpload);
  CHECK(web::route_of("/api/v1/update/other") == web::Route::kNotFound);
}

}  // namespace

int main() {
  changes();
  parity();
  states();
  http_and_https();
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
  CHECK(web::route_of("/api/v1/config") == web::Route::kConfig);
  CHECK(web::route_of("/api/v1/config/x") == web::Route::kNotFound);
  CHECK(web::route_of("/") == web::Route::kNotFound);
  CHECK(web::route_of("/api/v1/solar") == web::Route::kSolar && web::route_of("/api/v1/about") == web::Route::kAbout);
  // the last reports of the checker: a document is put in as it is, anything else is left out, and a kind with no report says so
  CHECK(web::route_of("/api/v1/checker") == web::Route::kChecker && web::route_of("/api/v1/checker?x=1") == web::Route::kChecker);
  {
    armor::json::Value doc;
    CHECK(armor::json::parse(web::checker_json("text of the battery", "{\"kind\":\"battery\",\"score\":91}", "", ""), doc) && doc.is_object());
    CHECK(doc.get("battery") != nullptr && doc.get("battery")->string_or("text", "") == "text of the battery" && doc.get("battery")->get("report") != nullptr);
    CHECK(doc.get("battery")->get("report")->number_or("score", 0) == 91);
    CHECK(doc.get("inverter") != nullptr && doc.get("inverter")->string_or("text", "x").empty() && doc.get("inverter")->get("report") == nullptr);
    CHECK(armor::json::parse(web::checker_json("a", "not a document", "b", "[1]"), doc) && doc.get("battery")->get("report") == nullptr && doc.get("inverter")->get("report") == nullptr);
    CHECK(armor::json::parse(web::checker_json(std::string("line one") + char(10) + "line \"two\"", "", "", ""), doc) && doc.get("battery")->string_or("text", "") == std::string("line one") + char(10) + "line \"two\"");
  }
  CHECK(web::asset_of("/") == 0 && web::asset_of("/app.js?v=1") == 1 && web::asset_of("/text.js") == 2 && web::asset_of("/style.css") == 3);
  CHECK(web::asset_of("/../secret") == -1 && web::asset_of("/api/v1/solar") == -1);
  pages();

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
  {   // the board pages
    CHECK(web::route_of("/api/v1/board") == web::Route::kBoard && web::route_of("/api/v1/log?from=9") == web::Route::kLog);
    CHECK(web::route_of("/api/v1/coredump") == web::Route::kDump && web::route_of("/api/v1/coredump/info") == web::Route::kDumpInfo);
    CHECK(web::route_of("/api/v1/coredump/erase") == web::Route::kDumpErase && web::route_of("/api/v1/factory-reset") == web::Route::kFactoryReset);
    CHECK(web::log_from("/api/v1/log") == 0u && web::log_from("/api/v1/log?from=1234") == 1234u && web::log_from("/api/v1/log?from=99999999999") == 0u);
    CHECK(std::string(web::radio_verdict(3, 1, 0, 3, 1, 0)) == "match" && std::string(web::radio_verdict(3, 1, 0, 3, 1, 2)) == "patch");
    CHECK(std::string(web::radio_verdict(3, 1, 0, 3, 0, 0)) == "minor" && std::string(web::radio_verdict(3, 1, 0, 2, 1, 0)) == "major");
    web::Board board;
    const std::string said = web::board_json(board);
    CHECK(said.find("\"temperature_c\":null") != std::string::npos && said.find("\"state\":\"none\"") != std::string::npos);
    CHECK(armor::solarhmi::logring::without_passwords("network \"x\" with password abc123; nothing is erased\n") == "network \"x\" with password ***; nothing is erased\n");
    CHECK(armor::solarhmi::logring::without_passwords("password one\npassword two") == "password ***\npassword ***");
    armor::solarhmi::logring::Ring<16> ring;
    std::uint32_t next = 0;
    ring.append("first\n", 6);
    CHECK(ring.read(0, next, 100) == "first\n" && next == 6u);
    ring.append("second line\nthird\n", 18);
    CHECK(ring.read(0, next, 100) == "third\n" && next == 24u);   // what was lost starts at a whole line
    CHECK(ring.read(next, next, 100).empty());
  }
  FINISH("test_web");
}
