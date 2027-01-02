// ARMOR-NODE-SOLAR-HMI host tests - the web access: off until switched on, its paths and answers, the allowed networks and what the settings keep.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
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
  // the label of each module (panel/labels.js): the brand id of its maker, what it says of itself, where it answers, and the chip by its name, never older or newer
  snapshot.batteries.front().maker = Maker{"Pylontech", false};
  Module& labelled = snapshot.batteries.front().stack.front();
  labelled.serial = "PPTBH0201234";
  labelled.firmware = "V2.8";
  labelled.chip = "newer";
  labelled.console_port = 2;
  const std::string with_label = web::solar_json(snapshot, Link::kOnline, "en");
  CHECK(with_label.find("\"label\":{\"brand\":\"pylontech\",\"maker\":\"Pylontech\",\"model\":\"\",\"serial\":\"PPTBH0201234\",\"firmware\":\"V2.8\",\"chip\":\"N32G455VEL7\",\"port\":2,\"address\":1}") != std::string::npos);
  CHECK(with_label.find("\"label\":{\"brand\":\"pylontech\",\"maker\":\"Pylontech\",\"model\":\"\",\"serial\":\"\",\"firmware\":\"\",\"chip\":\"\",\"port\":0,\"address\":0}") != std::string::npos);
  CHECK(web::view::chip_label("older") == "STM32F107" && web::view::chip_label("tm4c123") == "TM4C123BH6PZ" && web::view::chip_label("unknown").empty() && web::view::chip_label("X1") == "X1");
}

// The member `name` of a JSON object that must be there; a missing one is a failed check and an empty value.
const armor::json::Value& member(const armor::json::Value& object, const char* name) {
  static const armor::json::Value none;
  const armor::json::Value* found = object.get(name);
  CHECK(found != nullptr);
  return found != nullptr ? *found : none;
}

// The clock view and the moving marks of the web access: the rules of the screen (core/flow_model.hpp), and a mark that stands still when the reading is old or the animations are off.
void marks() {
  Snapshot snapshot;
  snapshot.totals.pv_w = 1500.0;
  snapshot.totals.load_w = 700.0;
  snapshot.totals.battery_w = 800.0;
  snapshot.totals.soc_percent = 64.0;
  Inverter inverter;
  inverter.node = "n1";
  inverter.device = "inv";
  inverter.mode = "line";
  inverter.reported_mode = "bypass";
  inverter.grid_v = 230.0;
  inverter.out_w = 700.0;
  inverter.pv_a = 6.0;
  snapshot.inverters.push_back(inverter);
  Battery charging, discharging, old;
  charging.node = discharging.node = old.node = "n1";
  charging.device = "b1";
  discharging.device = "b2";
  old.device = "b3";
  charging.soc_percent = 50.0;
  charging.current_a = 12.0;
  discharging.soc_percent = 40.0;
  discharging.current_a = -12.0;
  old.soc_percent = 30.0;
  old.current_a = 12.0;
  old.stale = true;
  snapshot.batteries = {charging, discharging, old};

  armor::json::Value document;
  CHECK(armor::json::parse(web::solar_json(snapshot, Link::kOnline, "en"), document) && document.is_object());
  const armor::json::Value& energy = member(document, "energy");
  CHECK(energy.bool_or("animate", false) && energy.bool_or("live", false));
  // the panels and the house move forward at a speed, the battery charges; the bypass of the inverter is told and drawn in the colour of a warning
  for (const char* name : {"panels", "home", "battery"}) {
    CHECK(member(energy, name).string_or("dir", "") == "forward" && member(energy, name).number_or("ms", 0) > 0);
  }
  CHECK(energy.bool_or("bypass", false) && energy.string_or("mode_tint", "") == "warn" && energy.string_or("supply", "x").empty() && !energy.string_or("bypass_word", "").empty());
  CHECK(energy.string_or("soc", "") == "64 %" && energy.number_or("soc_percent", -1) == 64 && !energy.bool_or("soc_low", true) && energy.bool_or("grid_present", false));
  const armor::json::Value& inverters = member(energy, "inverters");
  CHECK(inverters.items.size() == 1 && inverters.items.front().bool_or("working", false) && inverters.items.front().string_or("halo", "") == "bypass");
  CHECK(inverters.items.front().number_or("pv1_ms", 0) > 0 && inverters.items.front().number_or("pv2_ms", -1) == 0);   // one panel input: one light
  // a battery fills while it charges, empties while it discharges and stands still when its reading is old
  const armor::json::Value& batteries = member(energy, "batteries");
  CHECK(batteries.items.size() == 3);
  if (batteries.items.size() == 3) {
    CHECK(batteries.items[0].string_or("dir", "") == "forward" && batteries.items[0].number_or("soc_percent", -1) == 50 && batteries.items[0].number_or("ms", 0) > 0);
    CHECK(batteries.items[1].string_or("dir", "") == "backward" && batteries.items[1].number_or("ms", 0) > 0);
    CHECK(batteries.items[2].string_or("dir", "x").empty() && batteries.items[2].number_or("ms", -1) == 0);
  }
  for (const char* name : {"panels", "home", "grid", "batteries", "inverters"}) CHECK(member(member(energy, "words"), name).is_string() && !member(member(energy, "words"), name).text.empty());

  // the setting `screen.animations` off: the same marks, the board tells it and the page stops them
  armor::json::Value still;
  CHECK(armor::json::parse(web::solar_json(snapshot, Link::kOnline, "en", false), still) && !member(member(still, "energy"), "animate").boolean);
  // an old reading moves nothing and is not drawn as live
  armor::json::Value old_link;
  CHECK(armor::json::parse(web::solar_json(snapshot, Link::kStale, "en"), old_link));
  const armor::json::Value& frozen = member(old_link, "energy");
  CHECK(!frozen.bool_or("live", true) && !frozen.bool_or("bypass", true) && frozen.string_or("mode_tint", "") == "warn");
  for (const char* name : {"panels", "home", "battery"}) CHECK(member(frozen, name).string_or("dir", "x").empty() && member(frozen, name).number_or("ms", -1) == 0);
  for (const armor::json::Value& one : member(frozen, "batteries").items) CHECK(one.string_or("dir", "x").empty());

  // a fault is a red halo and nothing turns; a second panel input has its own light; a different language words the clock view
  snapshot.inverters.front().reported_mode.clear();
  snapshot.inverters.front().mode = "fault";
  snapshot.inverters.front().pv2_v = 300.0;
  snapshot.inverters.front().pv2_a = 4.0;
  armor::json::Value fault;
  CHECK(armor::json::parse(web::solar_json(snapshot, Link::kOnline, "es"), fault));
  const armor::json::Value& faulty = member(fault, "energy");
  CHECK(faulty.string_or("mode_tint", "") == "bad" && !faulty.bool_or("bypass", true));
  const armor::json::Value& faulty_inverters = member(faulty, "inverters");
  CHECK(faulty_inverters.items.size() == 1 && !faulty_inverters.items.front().bool_or("working", true) && faulty_inverters.items.front().string_or("halo", "") == "fault");
  CHECK(faulty_inverters.items.front().number_or("pv2_ms", 0) > 0);
  CHECK(energy.string_or("battery_word", "") == "charging" && faulty.string_or("battery_word", "") == "cargando");
}

// Preparing a firmware update from the web access: one folder of the card at a time, only a file the card lists in its own folder is read, nothing is recorded in a demonstration and
// nothing is ever sent.
void firmware() {
  CHECK(web::route_of("/api/v1/firmware") == web::Route::kFirmware && web::route_of("/api/v1/firmware?folder=%2F") == web::Route::kFirmware && web::route_of("/api/v1/firmware/x") == web::Route::kNotFound);
  CHECK(web::firmware_folder("/api/v1/firmware") == "/firmware" && web::firmware_folder("/api/v1/firmware?lang=en") == "/firmware" && web::firmware_folder("/api/v1/firmware?folder=") == "/firmware");
  CHECK(web::firmware_folder("/api/v1/firmware?folder=%2F").empty() && web::firmware_folder("/api/v1/firmware?folder=/").empty());
  CHECK(web::firmware_folder("/api/v1/firmware?lang=en&folder=%2Ffirmware%2FUS5000") == "/firmware/US5000");

  Snapshot snapshot;
  int chosen = 0, recorded = 0;
  std::string chosen_name;
  web::FirmwareBoard board;
  board.list = [](const std::string& folder) {
    fw::Listing card;
    card.state = 2;
    card.folder = folder;
    if (folder == "/firmware") card.folders.push_back("US5000");
    if (folder == "/firmware/US5000") {
      fw::File one;
      one.name = "/firmware/US5000/a.bin";
      one.size = 10;
      card.files.push_back(one);
    }
    return card;
  };
  board.reading = [] {
    fw::Reading file;
    file.phase = fw::Phase::kDone;
    file.name = "/firmware/US5000/a.bin";
    file.size = 10;
    file.sha256 = std::string(64, 'a');
    return file;
  };
  board.choose = [&chosen, &chosen_name](const std::string& name) {
    ++chosen;
    chosen_name = name;
  };
  board.record = [&recorded](const std::string&) {
    ++recorded;
    return true;
  };
  const auto order = [&](const std::string& body, bool demo) { return web::firmware_order(body, demo, snapshot, true, board); };
  // only a file that the folder it is in lists can be read: not another path, not a folder that lists nothing
  CHECK(order("{\"action\":\"choose\",\"file\":\"/other\"}", false).status == 409 && order("{\"action\":\"choose\",\"file\":\"/firmware/b.bin\"}", false).status == 409);
  CHECK(order("{\"action\":\"choose\",\"file\":\"/firmware/US5000/zzz.bin\"}", false).status == 409 && order("{\"action\":\"choose\",\"file\":\"\"}", false).status == 409 && chosen == 0);
  CHECK(order("{\"action\":\"choose\",\"file\":\"/firmware/US5000/a.bin\"}", false).status == 200 && chosen == 1 && chosen_name == "/firmware/US5000/a.bin");
  // no other order exists: a word that is not "choose" or "record" is refused, as is what is not an object
  CHECK(order("{\"action\":\"send\",\"file\":\"/firmware/US5000/a.bin\"}", false).status == 400 && order("{\"action\":\"install\"}", false).status == 400);
  CHECK(order("[1]", false).status == 400 && order("nonsense", false).status == 400 && order("{}", false).status == 400 && chosen == 1);
  // the record: not in a demonstration, not for a file that is not the one read, otherwise one line
  const web::FirmwareAnswer demo = order("{\"action\":\"record\",\"file\":\"/firmware/US5000/a.bin\"}", true);
  CHECK(demo.status == 409 && demo.body.find("fw_demo") != std::string::npos && recorded == 0);
  CHECK(order("{\"action\":\"record\",\"file\":\"/firmware/other.bin\"}", false).status == 409 && recorded == 0);
  CHECK(order("{\"action\":\"record\",\"file\":\"/firmware/US5000/a.bin\"}", false).status == 200 && recorded == 1);

  // the page: where it is, the way up, the folders and the files with their paths; the card itself has no way up
  armor::json::Value page;
  const std::string start = web::firmware_json(board.list("/firmware"), fw::Reading{}, snapshot, true, "en");
  CHECK(armor::json::parse(start, page) && start.find("fwp_") == std::string::npos);
  CHECK(member(page, "folder").is_string() && page.string_or("folder", "") == "/firmware" && page.string_or("up", "") == "/" && page.string_or("note", "x").empty());
  const armor::json::Value& folders = member(page, "folders");
  CHECK(folders.items.size() == 1 && folders.items.front().string_or("name", "") == "US5000" && folders.items.front().string_or("path", "") == "/firmware/US5000");
  armor::json::Value inside;
  const std::string deeper = web::firmware_json(board.list("/firmware/US5000"), board.reading(), snapshot, true, "en");
  CHECK(armor::json::parse(deeper, inside) && inside.string_or("up", "") == "/firmware" && inside.string_or("chosen", "") == "/firmware/US5000/a.bin");
  const armor::json::Value& files = member(inside, "files");
  CHECK(files.items.size() == 1 && files.items.front().string_or("name", "") == "a.bin" && files.items.front().string_or("path", "") == "/firmware/US5000/a.bin");
  CHECK(deeper.find("SHA-256: ") != std::string::npos && member(inside, "equipment").items.empty() && !inside.string_or("empty", "").empty());
  armor::json::Value root;
  CHECK(armor::json::parse(web::firmware_json(board.list(""), fw::Reading{}, snapshot, true, "en"), root) && root.string_or("folder", "") == "/" && !member(root, "up").is_string());
  // no card, or a card that is busy: only why is said
  fw::Listing off;
  armor::json::Value none;
  const std::string off_page = web::firmware_json(off, fw::Reading{}, snapshot, true, "de");
  CHECK(armor::json::parse(off_page, none) && !none.string_or("note", "").empty() && member(none, "files").items.empty() && member(none, "folders").items.empty());
  off.state = 1;
  CHECK(web::firmware_json(off, fw::Reading{}, snapshot, true, "de") != off_page);
}

// Every route that changes something asks for a session and for the switch, route by route.
void permissions() {
  using web::Denial;
  using web::Route;
  int guarded = 0;
  for (int i = 0; i <= static_cast<int>(Route::kNotFound); ++i) {
    const Route route = static_cast<Route>(i);
    if (!web::changes_something(route)) {
      CHECK(web::post_denial(route, true, true) == Denial::kNoSuch);
      continue;
    }
    ++guarded;
    CHECK(web::post_denial(route, true, true) == Denial::kNone);
    if (route == Route::kPush) continue;   // its own gate
    CHECK(web::post_denial(route, false, true) == Denial::kNotSignedIn && web::post_denial(route, false, false) == Denial::kNotSignedIn);
    CHECK(web::post_denial(route, true, false) == Denial::kEditOff);
  }
  CHECK(guarded == 23);
  for (const char* path : {"/api/v1/password", "/api/v1/restart", "/api/v1/factory-reset"}) CHECK(web::changes_something(web::route_of(path)) || web::route_of(path) == Route::kNotFound);
  CHECK(!web::changes_something(Route::kSolar) && !web::changes_something(Route::kStatus));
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
  // each scheme reads its own cookie: a Secure cookie left from HTTPS cannot hide the session of a plain HTTP sign-in (a browser does not let HTTP replace it)
  CHECK(web::token_of(over_http.substr(0, over_http.find(';')), false) == "t" && web::token_of(over_https.substr(0, over_https.find(';'))) == "t");
  CHECK(over_http.rfind("armor_session_http=", 0) == 0 && over_https.rfind("armor_session_tls=", 0) == 0);
  CHECK(web::token_of("armor_session_tls=old; armor_session_http=new", false) == "new" && web::token_of("armor_session_tls=old; armor_session_http=new") == "old");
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
  {   // the low and the high temperature limits sent in the order that refuses the first one are both taken
    PanelConfig limits;
    CHECK(screen_set(limits, "alarm.temp_low", "10"));
    CHECK(screen_set(limits, "alarm.temp_high", "20"));
    limits.web_edit = true;
    const web::Change both = web::apply_change(limits, "{\"values\":{\"alarm.temp_low\":\"20\",\"alarm.temp_high\":\"70\"}}", browser);
    CHECK(both.error.empty() && both.restart && limits.alarm_temp_low_c == 20 && limits.alarm_temp_high_c == 70);
    const web::Change never = web::apply_change(limits, "{\"values\":{\"alarm.temp_low\":\"15\",\"alarm.temp_high\":\"500\"}}", browser);
    CHECK(never.status == 400 && never.key == "alarm.temp_high" && limits.alarm_temp_low_c == 20);
  }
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
  marks();
  firmware();
  states();
  permissions();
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
