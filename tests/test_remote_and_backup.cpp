// ARMOR-NODE-SOLAR-HMI host tests: the backup Wi-Fi network, the public address of the server and its password, and the firmware asked from the server.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <string>

#include "check.hpp"
#include "panel_console.hpp"
#include "server_route.hpp"
#include "server_update.hpp"
#include "web_config.hpp"
#include "wifi_fallback.hpp"

using namespace armor::solarhmi;

int main() {
  const std::string pin(64, 'a'), other(64, 'b');
  {   // the backup network
    using wififallback::Action;
    wififallback::Watch none(false);
    CHECK(none.look(0, false) == Action::kNone && none.look(1000000, false) == Action::kNone);
    wififallback::Watch w(true);
    CHECK(w.look(0, false) == Action::kNone && w.look(29999, false) == Action::kNone);
    CHECK(w.look(30000, false) == Action::kJoinBackup && w.network() == wififallback::Network::kBackup);
    CHECK(w.look(32000, true) == Action::kNone);
    CHECK(w.look(91999, true) == Action::kNone && w.look(92000, true) == Action::kLookForMain);
    CHECK(w.looked(93000, false) == Action::kNone);
    CHECK(w.look(152000, true) == Action::kLookForMain);
    CHECK(w.looked(153000, true) == Action::kJoinMain && w.network() == wififallback::Network::kMain);
    // seen and not joined (a changed password): back to the backup one, and the main one is looked for less often
    CHECK(w.look(183000, false) == Action::kJoinBackup);
    CHECK(w.look(184000, true) == Action::kNone);
    CHECK(w.look(244000, true) == Action::kNone && w.look(304000, true) == Action::kLookForMain);
    // neither answers: each turn waits longer, never more than five minutes
    wififallback::Watch lost(true);
    std::uint64_t now = 0, last = 0, longest = 0;
    int moves = 0;
    for (; now < 3600000; now += 1000) {
      if (lost.look(now, false) == Action::kNone) continue;
      if (now - last > longest) longest = now - last;
      last = now;
      ++moves;
    }
    CHECK(moves < 40 && longest <= wififallback::kJoinWaitMaxMs);
  }
  {   // the public address: off by default, and the password only goes to a proved destination
    PanelConfig c;
    CHECK(!c.public_on && !route::public_usable(c));
    CHECK(screen_set(c, "server.host", "192.168.1.10") && screen_set(c, "server.password", "house-secret") && screen_set(c, "server.public", "on"));
    CHECK(std::string(route::public_refusal(c)) == "no_host");
    CHECK(screen_set(c, "server.public.host", "home.example.org"));
    CHECK(std::string(route::public_refusal(c)) == "needs_password");   // a house server over plain HTTP proves nothing
    CHECK(screen_set(c, "server.fingerprint", pin) && route::public_usable(c));
    route::Endpoint out = route::outside(c);
    CHECK(out.tls && out.remote && out.port == 443 && out.fingerprint == pin && out.password == "house-secret");
    CHECK(screen_set(c, "server.public.fingerprint", other) && std::string(route::public_refusal(c)) == "needs_password");   // another certificate
    CHECK(screen_set(c, "server.public.password", "outside-secret") && route::public_usable(c));
    out = route::outside(c);
    CHECK(out.fingerprint == other && out.password == "outside-secret");
    // another destination forgets the password of the old one
    CHECK(screen_set(c, "server.public.host", "elsewhere.example.org") && c.public_password.empty());
    CHECK(screen_set(c, "server.public.password", "outside-secret") && screen_set(c, "server.public.port", "8443") && c.public_password.empty());
    CHECK(screen_set(c, "server.public.password", "outside-secret") && screen_set(c, "server.public.port", "8443") && !c.public_password.empty());
    CHECK(!screen_set(c, "server.public.host", "bad host/"));
    CHECK(screen_value(c, "server.public.password") == "*" && config_summary(c, false).find("outside-secret") == std::string::npos);
    // kept and read back
    const PanelConfig read = read_config(config_json(c));
    CHECK(read.public_on && read.public_host == c.public_host && read.public_port == 8443 && read.public_password == "outside-secret" && read.public_fingerprint == other);
    CHECK(read_config("{}").public_on == false && read_config("{}").public_port == 443);
  }
  {   // a browser: a password sent with a new destination is kept, an old one is not carried over, and the switch of the battery orders goes off
    PanelConfig c;
    c.web_edit = true;
    c.battery_orders = true;
    auto change = web::apply_change(c, "{\"values\":{\"server.public.password\":\"s1\",\"server.public.host\":\"a.example.org\"}}", 0);
    CHECK(change.status == 200 && c.public_password == "s1" && !c.battery_orders && change.restart);
    change = web::apply_change(c, "{\"values\":{\"server.public.host\":\"b.example.org\"}}", 0);
    CHECK(change.status == 200 && c.public_password.empty());
    change = web::apply_change(c, "{\"values\":{\"wifi2.ssid\":\"spare\",\"wifi2.password\":\"spare-secret\"}}", 0);
    CHECK(change.status == 200 && c.ssid2 == "spare" && c.wifi_password2 == "spare-secret" && change.restart);
    CHECK(web::config_values_json(c).find("spare-secret") == std::string::npos);
  }
  {   // only silence moves the screen to the public address, and the house one is tried again
    route::Chooser off(false);
    for (int i = 0; i < 10; ++i) off.ended(i * 1000, false);
    CHECK(!off.on_public());
    route::Chooser c(true);
    CHECK(!c.next_is_public(0));
    c.ended(0, true);
    c.ended(1000, false);
    CHECK(!c.on_public());
    c.ended(2000, false);
    CHECK(c.on_public() && c.next_is_public(3000));
    c.ended(3000, true);
    CHECK(c.on_public());
    CHECK(!c.next_is_public(62000));   // a turn for the house
    c.ended(62000, false);
    CHECK(c.on_public() && c.next_is_public(63000));
    c.ended(63000, true);
    CHECK(!c.next_is_public(122000));
    c.ended(122000, true);
    CHECK(!c.on_public());
  }
  {   // the firmware of the server
    using namespace serverupdate;
    CHECK(check_path("jc1060-rev3", "0.2.5") == "/api/v1/panel/firmware?board=jc1060-rev3&current=0.2.5");
    CHECK(check_path("a&b", "0.2.5").empty() && image_path("jc1060-rev3", "../x").empty());
    const std::string signature(128, '1');
    const auto answer = [&signature](const char* version, int size) {
      return std::string("{\"latest\":{\"version\":\"") + version + "\",\"size\":" + std::to_string(size) + ",\"signature\":\"" + signature + "\"}}";
    };
    Offer offer;
    CHECK(read_offer(answer("0.2.6", 200000), "0.2.5", offer).empty() && offer.version == "0.2.6" && offer.size == 200000 && offer.signature == signature);
    CHECK(read_offer(answer("0.2.5", 200000), "0.2.5", offer).empty() && offer.version.empty());
    CHECK(read_offer("{\"update_available\":false}", "0.2.5", offer).empty() && offer.version.empty());
    CHECK(read_offer(answer("0.2.6", 0), "0.2.5", offer) == "bad_answer" && offer.version.empty());
    CHECK(read_offer("no", "0.2.5", offer) == "bad_answer");
    CHECK(status_reason(403) == "server_off" && status_reason(401) == "server_sign_in" && status_reason(0) == "server_no_answer");
  }
  FINISH("test_remote_and_backup");
}
