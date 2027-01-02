// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// The settings of the screen, the lines of its serial console and its session in the server.
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "panel_config.hpp"
#include "panel_console.hpp"
#include "panel_session.hpp"
#include "secret_seal.hpp"
#include "screen_text.hpp"
#include "update_policy.hpp"

using namespace armor::solarhmi;

namespace {

void test_config() {
  const PanelConfig empty;
  CHECK(!empty.link_on && !empty.wifi_on && !empty.update_on && !empty.server_ready());
  PanelConfig config;
  config.host = "armor.local";
  config.port = 8443;
  config.tls = true;
  config.fingerprint = std::string(64, 'a');
  config.user = "wall";
  config.password = "a password with spaces";
  config.language = "pt";
  config.link_on = true;
  config.ssid = "home";
  config.wifi_password = "secret";
  const PanelConfig back = read_config(config_json(config));
  CHECK(back.host == config.host && back.port == 8443 && back.tls && back.fingerprint == config.fingerprint);
  CHECK(back.user == "wall" && back.password == config.password && back.language == "pt" && back.link_on && !back.wifi_on && back.server_ready());
  CHECK(back.ssid == "home" && back.wifi_password == "secret" && !back.update_on);
  CHECK(read_config("not json").host.empty());
  const PanelConfig bad = read_config("{\"host\":\"a/b\",\"port\":99999,\"language\":\"xx\",\"fingerprint\":\"12\"}");
  CHECK(bad.host.empty() && bad.port == 18080 && bad.language == "en" && bad.fingerprint.empty());
}

void test_screen_off_and_check() {
  const PanelConfig empty;
  CHECK(empty.screen_off_s == 300 && empty.update_check);   // the defaults: five minutes, a daily look for a newer image
  // a document written by an older image has neither field: the defaults apply
  const PanelConfig old = read_config("{\"host\":\"armor.local\",\"language\":\"es\"}");
  CHECK(old.screen_off_s == 300 && old.update_check && old.host == "armor.local");
  PanelConfig config;
  CHECK(console_line(config, "set screen.off 90").action == ConsoleAction::kSave && config.screen_off_s == 90);
  CHECK(console_line(config, "set screen.off 0").action == ConsoleAction::kSave && config.screen_off_s == 0);
  CHECK(console_line(config, "set screen.off 86400").action == ConsoleAction::kSave && config.screen_off_s == 86400);
  CHECK(console_line(config, "set screen.off 86401").action == ConsoleAction::kNone && config.screen_off_s == 86400);   // more than a day: refused
  CHECK(console_line(config, "set screen.off -5").action == ConsoleAction::kNone && console_line(config, "set screen.off abc").action == ConsoleAction::kNone);
  CHECK(console_line(config, "set update.check off").action == ConsoleAction::kSave && !config.update_check);
  const PanelConfig back = read_config(config_json(config));
  CHECK(back.screen_off_s == 86400 && !back.update_check);
  CHECK(screen_value(config, "screen.off") == "86400" && screen_value(config, "update.check") == "off");
  CHECK(screen_set(config, "screen.off", "120") && config.screen_off_s == 120);
  CHECK(screen_set(config, "update.check", "on") && config.update_check);
  CHECK(!screen_set(config, "update", "on"));   // the switch of the console's update command is not to be touched from the glass
}

// watchdog.guard: on and 30 s until it is told otherwise; read, written, set from the console and from the glass, refused out of range
void test_watchdog_setting() {
  PanelConfig config;
  CHECK(config.watchdog_guard && config.watchdog_s == 30);
  CHECK(read_config("{}").watchdog_guard && read_config("{}").watchdog_s == 30);   // a document of an older image (no value saved) gets the guard: it is on by default
  CHECK(!read_config("{\"watchdog_guard\":false}").watchdog_guard);               // a saved off stays off
  CHECK(console_line(config, "set watchdog off").action == ConsoleAction::kSave && !config.watchdog_guard);
  CHECK(console_line(config, "set watchdog on").action == ConsoleAction::kSave && config.watchdog_guard);
  CHECK(console_line(config, "set watchdog.seconds 45").action == ConsoleAction::kSave && config.watchdog_s == 45);
  CHECK(console_line(config, "set watchdog.seconds 9").action != ConsoleAction::kSave && config.watchdog_s == 45);
  CHECK(console_line(config, "set watchdog.seconds 121").action != ConsoleAction::kSave && config.watchdog_s == 45);
  CHECK(console_line(config, "set watchdog.seconds abc").action != ConsoleAction::kSave && config.watchdog_s == 45);
  CHECK(console_line(config, "set watchdog maybe").action != ConsoleAction::kSave && config.watchdog_guard);
  const PanelConfig back = read_config(config_json(config));
  CHECK(back.watchdog_guard && back.watchdog_s == 45);
  CHECK(read_config("{\"watchdog_guard\":true,\"watchdog_s\":5}").watchdog_s == 30);      // out of range: the default
  CHECK(read_config("{\"watchdog_guard\":true,\"watchdog_s\":500}").watchdog_s == 30);
  CHECK(screen_value(config, "watchdog") == "on" && screen_value(config, "watchdog.seconds") == "45");
  CHECK(screen_set(config, "watchdog", "off") && !config.watchdog_guard);
  CHECK(config_summary(config, false).find("watchdog off after 45 s") != std::string::npos);
}

// rescue.on: off and 300 s until it is told otherwise; read, written, set from the console and from the glass, refused out of range
void test_rescue_setting() {
  PanelConfig config;
  CHECK(!config.rescue_on && config.rescue_s == 300);
  CHECK(!read_config("{}").rescue_on && read_config("{}").rescue_s == 300);   // a document of an older image keeps it off
  CHECK(console_line(config, "set rescue on").action == ConsoleAction::kSave && config.rescue_on);
  CHECK(console_line(config, "set rescue.seconds 600").action == ConsoleAction::kSave && config.rescue_s == 600);
  CHECK(console_line(config, "set rescue.seconds 119").action != ConsoleAction::kSave && config.rescue_s == 600);
  CHECK(console_line(config, "set rescue.seconds 3601").action != ConsoleAction::kSave && config.rescue_s == 600);
  CHECK(console_line(config, "set rescue.seconds abc").action != ConsoleAction::kSave && config.rescue_s == 600);
  CHECK(console_line(config, "set rescue maybe").action != ConsoleAction::kSave && config.rescue_on);
  const PanelConfig back = read_config(config_json(config));
  CHECK(back.rescue_on && back.rescue_s == 600);
  CHECK(read_config("{\"rescue_on\":true,\"rescue_s\":5}").rescue_s == 300);        // out of range: the default
  CHECK(read_config("{\"rescue_on\":true,\"rescue_s\":9999}").rescue_s == 300);
  CHECK(screen_value(config, "rescue") == "on" && screen_value(config, "rescue.seconds") == "600");
  CHECK(screen_set(config, "rescue", "off") && !config.rescue_on);
  CHECK(config_summary(config, false).find("rescue network off after 600 s") != std::string::npos);
}

void test_addresses() {
  std::uint32_t v = 0;
  CHECK(ipv4_value("192.168.0.50", v) && v == 0xC0A80032u);
  CHECK(!ipv4_value("192.168.0", v) && !ipv4_value("192.168.0.256", v) && !ipv4_value("192.168.0.1.5", v) && !ipv4_value("a.b.c.d", v) && !ipv4_value("", v));
  CHECK(!ipv4_value("1..2.3", v) && !ipv4_value("1.2.3.4 ", v) && !ipv4_value(".1.2.3", v) && !ipv4_value("1.2.3.", v) && !ipv4_value("1.2.3.-4", v));
  CHECK(netmask_value("255.255.255.0", v) && netmask_value("255.255.252.0", v) && netmask_value("255.0.0.0", v));
  CHECK(!netmask_value("255.0.255.0", v) && !netmask_value("0.0.0.0", v) && !netmask_value("255.255.255.255", v) && !netmask_value("0.255.255.255", v));
  IpSettings s;
  CHECK(!fixed_usable(s));   // DHCP: nothing fixed
  s.dhcp = false;
  s.ip = "192.168.0.50";
  s.mask = "255.255.255.0";
  CHECK(fixed_usable(s));
  s.gateway = "192.168.0.1";
  s.dns = "8.8.8.8";
  CHECK(fixed_usable(s));
  s.gateway = "192.168.1.1";
  CHECK(!fixed_usable(s));   // the gateway is not in the subnet
  s.gateway = "192.168.0.50";
  CHECK(!fixed_usable(s));   // the gateway cannot be the address itself
  s.gateway = "";
  s.ip = "192.168.0.0";
  CHECK(!fixed_usable(s));
  s.ip = "192.168.0.255";
  CHECK(!fixed_usable(s));   // the network address and the broadcast one are not for a screen
  s.ip = "192.168.0.50";
  s.dns = "nope";
  CHECK(!fixed_usable(s));
  PanelConfig c;
  CHECK(c.ethernet.dhcp && c.wifi_net.dhcp);   // DHCP until said otherwise
  CHECK(console_line(c, "set eth.dhcp off").action == ConsoleAction::kSave && !c.ethernet.dhcp);
  CHECK(console_line(c, "set eth.ip 192.168.0.50").action == ConsoleAction::kSave && c.ethernet.ip == "192.168.0.50");
  CHECK(console_line(c, "set eth.ip 300.1.1.1").action == ConsoleAction::kNone && c.ethernet.ip == "192.168.0.50");
  CHECK(console_line(c, "set eth.mask 255.255.255.0").action == ConsoleAction::kSave && c.ethernet.mask == "255.255.255.0");
  CHECK(console_line(c, "set eth.mask 255.0.255.0").action == ConsoleAction::kNone);
  CHECK(console_line(c, "set eth.dns 1.1.1.1").action == ConsoleAction::kSave && c.ethernet.dns == "1.1.1.1");
  CHECK(console_line(c, "set eth.color red").action == ConsoleAction::kNone);
  CHECK(console_line(c, "set wifi.gw 192.168.0.1").action == ConsoleAction::kSave && c.wifi_net.gateway == "192.168.0.1");
  CHECK(console_line(c, "set wifi.gw -").action == ConsoleAction::kSave && c.wifi_net.gateway.empty());
  CHECK(console_line(c, "set wifi.ssid home").action == ConsoleAction::kSave && c.ssid == "home");   // the name of the network is not an address
  CHECK(screen_value(c, "eth.ip") == "192.168.0.50" && screen_value(c, "eth.dhcp") == "off" && screen_value(c, "wifi.dhcp") == "on" && screen_value(c, "wifi.ssid") == "home");
  CHECK(screen_set(c, "wifi.ip", "") && c.wifi_net.ip.empty());   // an empty text clears it
  const PanelConfig back = read_config(config_json(c));
  CHECK(!back.ethernet.dhcp && back.ethernet.ip == "192.168.0.50" && back.ethernet.mask == "255.255.255.0" && back.ethernet.dns == "1.1.1.1" && back.wifi_net.dhcp);
  const PanelConfig damaged = read_config("{\"eth_dhcp\":false,\"eth_ip\":\"999.1.1.1\",\"eth_mask\":\"255.0.255.0\",\"wifi_dns\":\"x\"}");
  CHECK(!damaged.ethernet.dhcp && damaged.ethernet.ip.empty() && damaged.ethernet.mask.empty() && damaged.wifi_net.dns.empty());   // what is not an address is not kept
  CHECK(!fixed_usable(damaged.ethernet));   // so a damaged fixed address falls back to DHCP
  CHECK(read_config("{}").ethernet.dhcp);   // an older document: DHCP
}

void test_time() {
  const PanelConfig empty;
  CHECK(empty.time_zone == "Europe/Madrid" && empty.ntp == "pool.ntp.org");
  PanelConfig c;
  CHECK(console_line(c, "set time.zone Asia/Tokyo").action == ConsoleAction::kSave && c.time_zone == "Asia/Tokyo");
  CHECK(console_line(c, "set time.zone Nowhere/City").action == ConsoleAction::kNone && c.time_zone == "Asia/Tokyo");   // only the zones of the list
  CHECK(console_line(c, "set time.ntp time.example.org").action == ConsoleAction::kSave && c.ntp == "time.example.org");
  CHECK(console_line(c, "set time.ntp bad/host").action == ConsoleAction::kNone && c.ntp == "time.example.org");
  CHECK(screen_value(c, "time.zone") == "Asia/Tokyo" && screen_value(c, "time.ntp") == "time.example.org");
  CHECK(screen_set(c, "time.zone", "Europe/Lisbon") && c.time_zone == "Europe/Lisbon");
  const PanelConfig back = read_config(config_json(c));
  CHECK(back.time_zone == "Europe/Lisbon" && back.ntp == "time.example.org");
  const PanelConfig damaged = read_config("{\"time_zone\":\"Mars/Base\",\"ntp\":\"a/b\"}");
  CHECK(damaged.time_zone == "Europe/Madrid" && damaged.ntp == "pool.ntp.org");   // what is not a zone or a host is not kept
  CHECK(read_config("{}").time_zone == "Europe/Madrid");   // an older document
  CHECK(tz::find("Europe/Madrid").posix == "CET-1CEST,M3.5.0,M10.5.0/3" && tz::find("nope").id == "Europe/Madrid");
  for (std::size_t i = 0; i < tz::kZones.size(); ++i) {
    CHECK(!tz::kZones[i].label.empty() && !tz::kZones[i].posix.empty() && tz::known(tz::kZones[i].id));
    for (std::size_t j = i + 1; j < tz::kZones.size(); ++j) CHECK(tz::kZones[i].id != tz::kZones[j].id);   // every id once
  }
  CHECK(tz::known(tz::kDefaultZone));
}

void test_pin_record() {
  PinGate gate;
  Salt salt{};
  salt[0] = 7;
  CHECK(gate.set_pin("4821", salt, 0));
  PinRecord back;
  CHECK(read_pin(pin_json(gate.record()), back));
  CHECK(back.set && back.salt == salt && back.digest == gate.record().digest && back.iterations == gate.record().iterations);
  PinGate restored;
  restored.restore(back, 0);
  CHECK(restored.enter("4821", 1) == PinResult::kOk);
  CHECK(read_pin(pin_json(PinRecord{}), back) && !back.set);
  CHECK(!read_pin("{\"set\":true,\"iterations\":10,\"pin_salt\":\"00\",\"pin_hash\":\"00\"}", back));
  CHECK(!read_pin("", back));
}

void test_console() {
  PanelConfig config;
  CHECK(console_line(config, "set server.host 192.168.1.10").action == ConsoleAction::kSave);
  CHECK(console_line(config, "set server.port 8443").action == ConsoleAction::kSave);
  CHECK(console_line(config, "set server.tls on").action == ConsoleAction::kSave);
  CHECK(console_line(config, "set server.user wall\r\n").action == ConsoleAction::kSave);
  const ConsoleResult password = console_line(config, "set server.password two words");
  CHECK(password.action == ConsoleAction::kSave && password.answer.find("two words") == std::string::npos);
  CHECK(config.host == "192.168.1.10" && config.port == 8443 && config.tls && config.user == "wall" && config.password == "two words");
  CHECK(config_summary(config, false).find("two words") == std::string::npos);
  for (const char* wrong : {"set server.host a/b", "set server.port 0", "set server.port 70000", "set server.tls yes", "set language xx", "set server.fingerprint 12", "set nothing 1", "set link"}) {
    const PanelConfig before = config;
    CHECK(console_line(config, wrong).action == ConsoleAction::kNone);
    CHECK(config_json(before) == config_json(config));
  }
  CHECK(console_line(config, "update http://host/app.bin").action == ConsoleAction::kNone);   // off by default
  CHECK(console_line(config, "set update on").action == ConsoleAction::kSave);
  CHECK(console_line(config, "update ftp://host/app.bin").action == ConsoleAction::kNone);
  const ConsoleResult update = console_line(config, "update http://host/app.bin");
  CHECK(update.action == ConsoleAction::kUpdate && update.argument == "http://host/app.bin");
  const ConsoleResult pin = console_line(config, "pin set 4821");
  CHECK(pin.action == ConsoleAction::kSetPin && pin.argument == "4821" && pin.answer.empty());
  CHECK(console_line(config, "pin forget").action == ConsoleAction::kForgetPin);
  CHECK(console_line(config, "pin").action == ConsoleAction::kNone);
  CHECK(console_line(config, std::string(400, 'x')).action == ConsoleAction::kNone);
  CHECK(console_line(config, "   ").answer.empty());
  CHECK(console_line(config, "forget").action == ConsoleAction::kForgetAll && config.host.empty());
}

void test_session() {
  int sign_ins = 0, reads = 0;
  bool accept = false, expired = false;
  PanelSession session(
      [&](bool post, const std::string& path, const std::string& body, const std::string& cookie) {
        RawAnswer answer;
        if (post) {
          ++sign_ins;
          CHECK(path == kSessionPath && body.find("\"username\":\"wall\"") != std::string::npos && cookie.empty());
          answer.status = accept ? 201 : 401;
          if (accept) answer.cookie = "armor=1";
          return answer;
        }
        ++reads;
        CHECK(cookie == "armor=1");
        answer.status = expired ? 401 : 200;
        expired = false;
        return answer;
      },
      "wall", "secret");
  CHECK(session.get("/x", 0).status == 401 && sign_ins == 1 && reads == 0);
  CHECK(session.get("/x", 1000).status == 401 && sign_ins == 1);                       // it waits
  CHECK(session.waiting_ms(1000) == kSignInWaitMs - 1000);
  CHECK(session.get("/x", kSignInWaitMs).status == 401 && sign_ins == 2);
  CHECK(session.waiting_ms(kSignInWaitMs) == 2 * kSignInWaitMs);                         // and longer each time
  accept = true;
  CHECK(session.get("/x", 10 * kSignInWaitMs).status == 200 && sign_ins == 3 && reads == 1 && session.signed_in());
  expired = true;
  CHECK(session.get("/x", 10 * kSignInWaitMs + 1).status == 200 && sign_ins == 4 && reads == 3);   // a session that ended is opened again once

  PanelSession silent([](bool, const std::string&, const std::string&, const std::string&) { return RawAnswer{}; }, "wall", "secret");
  CHECK(silent.get("/x", 0).status == 0);
  CHECK(silent.waiting_ms(0) == 0);   // nothing answered: the next turn tries again
}

void test_update() {
  CHECK(board_name(false, false) == "jc1060-rev1-newpanel" && board_name(true, true) == "jc1060-rev3-oldpanel");
  CHECK(board_name(false, false, true) == "jc1060-rev1-newpanel-wifi");
  CHECK(board_name(true, false, true) == "jc1060-rev3-newpanel-wifi");
  {
    PanelConfig c;
    CHECK(setup_allowed(false, false, false) && !setup_allowed(true, false, false) && !setup_allowed(false, false, true) && setup_allowed(true, true, true));
    // a server set up and no PIN: the first PIN is offered; with a PIN, or while the setup is open, it is not
    CHECK(offer_new_pin(false, false, true) && !offer_new_pin(true, false, true) && !offer_new_pin(false, false, false) && !offer_new_pin(false, true, true) && !offer_new_pin(true, true, true));
    CHECK(screen_set(c, "server.host", "armor.lan") && screen_value(c, "server.host") == "armor.lan" && !screen_set(c, "server.host", "a b"));
    CHECK(screen_set(c, "server.password", "secret") && screen_value(c, "server.password") == "*");
    CHECK(screen_set(c, "server.password", "") && screen_value(c, "server.password").empty() && !screen_set(c, "update", "on") && !screen_set(c, "server.port", ""));
    CHECK(screen_set(c, "link", "on") && screen_value(c, "link") == "on");
  }
  const std::string hash(64, 'a');
  CHECK(published_hash(std::string(64, 'A') + "  app.bin\n") == hash);
  CHECK(published_hash(hash) == hash);
  CHECK(published_hash("abc").empty() && published_hash(hash + "f").empty() && published_hash(std::string(64, 'g')).empty());
  ImageFacts facts{"armor_solar_hmi", "armor_solar_hmi", "jc1060-rev1-newpanel", "0.0.9", "0.0.3", hash, hash, std::string(128, '0')};
  CHECK(refusal(facts) == "bad_signature");                 // nobody but the owner of the key can make a signature that passes
  {   // an image a browser sends: no published hash is needed, the signature and every other check are
    ImageFacts sent = facts;
    sent.published.clear();
    CHECK(upload_refusal(sent) == "bad_signature");
    sent.signature.clear();
    CHECK(upload_refusal(sent) == "no_signature");
    sent.signature = std::string(128, '0');
    sent.version = sent.running_version;
    CHECK(upload_refusal(sent) == "not_newer");
    sent.project = "armor_solar";
    CHECK(upload_refusal(sent) == "other_program");
  }
  facts.version = "0.0.3";
  CHECK(refusal(facts) == "not_newer");
  facts.version = "0.0.9";
  facts.project = "armor_hmi";
  CHECK(refusal(facts) == "other_program");
  facts.project = "armor_solar_hmi";
  facts.hash = std::string(64, 'b');
  CHECK(refusal(facts) == "hash_differs");
  facts.published.clear();
  CHECK(refusal(facts) == "no_published_hash");
  // the screen says "no_published_hash" in words, and tells it apart from a hash file that was not there or an answer that never came
  CHECK(text::reason_text(refusal(facts), "en") == "hash file unreadable");
  CHECK(text::reason_text("hash_missing", "en") != text::reason_text("no_published_hash", "en"));
  CHECK(text::reason_text("no_answer", "en") != text::reason_text("no_published_hash", "en"));
}

}  // namespace

int main() {
  test_config();
  test_screen_off_and_check();
  test_watchdog_setting();
  test_rescue_setting();
  test_addresses();
  test_time();
  test_pin_record();
  test_console();
  test_session();
  test_update();
  // ---- the switch of the orders to a battery ----
  {
    PanelConfig orders;
    CHECK(!orders.battery_orders);
    CHECK(!read_config("{}").battery_orders);
    CHECK(!screen_set(orders, "battery.orders", "on") && !orders.battery_orders);
    CHECK(console_line(orders, "set battery.orders on").action == ConsoleAction::kNone && !orders.battery_orders);
    CHECK(!set_battery_orders(orders, true, false, false));   // no PIN
    CHECK(!set_battery_orders(orders, true, true, false));    // PIN not typed
    CHECK(!set_battery_orders(orders, true, false, true));
    CHECK(set_battery_orders(orders, true, true, true) && orders.battery_orders);
    CHECK(read_config(config_json(orders)).battery_orders);
    CHECK(config_summary(orders, true).find("battery orders on") != std::string::npos);
    CHECK(set_battery_orders(orders, false, false, false) && !orders.battery_orders);   // turning it off asks for nothing
  }

  // the longest configuration that can be typed, sealed as the flash keeps it, fits in one stored value
  {
    PanelConfig full;
    const std::string host(kMaxHost, 'h'), quoted(kMaxPassword, '"');
    full.host = full.public_host = full.ntp = host;
    full.port = full.public_port = 65535;
    full.fingerprint = full.public_fingerprint = std::string(64, 'f');
    full.user = std::string(kMaxUser, 'u');
    full.password = full.public_password = quoted;
    full.ssid = full.ssid2 = std::string(kMaxSsid, 's');
    full.wifi_password = full.wifi_password2 = std::string(kMaxWifiPassword, '"');
    full.web_sources = std::string(120, '1');
    full.battery_curve = std::string(160, '1');
    full.ethernet = full.wifi_net = IpSettings{false, "255.255.255.255", "255.255.255.255", "255.255.255.255", "255.255.255.255"};
    const armor::seal::Key key{};
    const std::string stored = armor::seal::seal_json(key, config_json(full), [](std::uint8_t* nonce) {
      for (std::size_t i = 0; i < armor::seal::kNonceBytes; ++i) nonce[i] = static_cast<std::uint8_t>(i);
    });
    CHECK(stored.size() > 2048);   // what the former limit refused
    CHECK(stored.size() < kMaxStoredText);
  }
  // a value that cannot be saved does not stay set
  {
    PanelConfig config;
    config.host = "armor.local";
    CHECK(apply_setting(config, "server.host", "other.local", [](const PanelConfig&) { return false; }) == Applied::kNotSaved && config.host == "armor.local");
    CHECK(apply_setting(config, "server.port", "x", [](const PanelConfig&) { return true; }) == Applied::kRefused && config.port == 18080);
    CHECK(apply_setting(config, "server.host", "other.local", [](const PanelConfig&) { return true; }) == Applied::kApplied && config.host == "other.local");
  }

  // turning the battery orders off holds even when it cannot be saved; turning them on does not
  {
    PanelConfig config;
    config.battery_orders = true;
    int stopped = 0;
    const auto fails = [](const PanelConfig&) { return false; };
    CHECK(keep_battery_orders(config, false, false, false, fails, [&] { ++stopped; }) == Applied::kNotSaved && !config.battery_orders && stopped == 1);
    CHECK(keep_battery_orders(config, true, true, true, fails, [&] { ++stopped; }) == Applied::kNotSaved && !config.battery_orders);
    CHECK(keep_battery_orders(config, true, true, false, fails, [&] { ++stopped; }) == Applied::kRefused);
    const auto saves = [](const PanelConfig&) { return true; };
    CHECK(keep_battery_orders(config, true, true, true, saves, [&] { ++stopped; }) == Applied::kApplied);
    CHECK(config.battery_orders && stopped == 1);
  }

  // the saved settings carry their version; a text saved before it had one is read as it was
  {
    PanelConfig saved;
    saved.host = "server.lan";
    const std::string now = config_json(saved);
    CHECK(now.find("\"v\":" + std::to_string(kSettingsVersion)) != std::string::npos);
    CHECK(read_config(now).host == "server.lan");
    CHECK(read_config("{\"host\":\"old.lan\"}").host == "old.lan");
  }
  {   // another server is somebody else: the orders go off and the old password is not offered to it, from the screen and the console too
    PanelConfig before;
    before.host = "one.lan";
    before.password = "secret";
    before.battery_orders = true;
    PanelConfig after = before;
    after.host = "two.lan";
    settle_moved_server(before, after);
    CHECK(!after.battery_orders && after.password.empty());
    PanelConfig console = before;
    CHECK(console_line(console, "set server.host two.lan").action == ConsoleAction::kSave && !console.battery_orders && console.password.empty());
    PanelConfig same = before;
    same.language = "de";
    settle_moved_server(before, same);
    CHECK(same.battery_orders && same.password == "secret");
  }
  {   // a well signed update is accepted: the signature published beside a release of this screen (public), and the same one over anything else is refused
    const std::string real = "1f3c4c411ed4a00d894c0e86bcb2af6fa5eb05a1e40c75b47c9b7a1c9bed9f69";
    const std::string signature = "24c7d9cdc006ce1fb23499a385a99178e4b02b22da64c9970f779f6dfb4223ebe3fb875c223dbd471ef432727db04e2cd63f5c3c228bb19f4fda14d73617f200";
    ImageFacts good{"armor_solar_hmi", "armor_solar_hmi", "jc1060-rev1-newpanel", "0.3.6", "0.3.5", real, real, signature};
    CHECK(refusal(good).empty());
    ImageFacts sent = good;
    sent.published.clear();
    CHECK(upload_refusal(sent).empty());
    good.board = "jc1060-rev3-newpanel";
    CHECK(refusal(good) == "bad_signature");
  }
  FINISH("test_panel");
}
