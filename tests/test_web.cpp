// ARMOR-NODE-SOLAR-HMI host tests - the web access: off until switched on, its paths and answers, the allowed networks and what the settings keep.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#include <cstdint>
#include <string>

#include "check.hpp"
#include "panel_config.hpp"
#include "panel_console.hpp"
#include "web_api.hpp"

using namespace armor::solarhmi;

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

  // the answers say no address, no name of a network and no secret
  const std::string session = web::session_json("0.0.7", "es");
  CHECK(session.find("\"authenticated\":false") != std::string::npos);
  CHECK(session.find("\"language\":\"es\"") != std::string::npos);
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
