// ARMOR-NODE-SOLAR-HMI host tests: the choice of the Wi-Fi network by hand (wifi.prefer), the refresh icon (the state of a try), the steady signal of the coverage icon and the words they use.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <string>

#include "check.hpp"
#include "manual_retry.hpp"
#include "panel_console.hpp"
#include "screen_text.hpp"
#include "web_config.hpp"
#include "wifi_cover.hpp"
#include "wifi_fallback.hpp"
#include "wifi_smooth.hpp"

using namespace armor::solarhmi;

namespace {

void prefer_rules() {
  using wififallback::Action;
  using wififallback::Network;
  using wififallback::Prefer;
  // the words of the choice
  Prefer read = Prefer::kAuto;
  CHECK(wififallback::read_prefer("backup", read) && read == Prefer::kBackup);
  CHECK(wififallback::read_prefer("main", read) && read == Prefer::kMain);
  CHECK(wififallback::read_prefer("auto", read) && read == Prefer::kAuto);
  CHECK(!wififallback::read_prefer("Backup", read) && !wififallback::read_prefer("", read) && read == Prefer::kAuto);
  CHECK(std::string(wififallback::prefer_text(Prefer::kBackup)) == "backup" && std::string(wififallback::prefer_text(Prefer::kMain)) == "main" &&
        std::string(wififallback::prefer_text(Prefer::kAuto)) == "auto");
  CHECK(wififallback::other_choice(Network::kMain) == Prefer::kBackup && wififallback::other_choice(Network::kBackup) == Prefer::kMain);

  {   // the backup network chosen: asked for at once, kept with any signal, never looked away from
    wififallback::Watch w(true);
    CHECK(w.prefer() == Prefer::kAuto && w.home() == Network::kMain);
    CHECK(w.look(0, true) == Action::kNone);
    CHECK(w.set_prefer(1000, Prefer::kBackup) == Action::kJoinBackup && w.network() == Network::kBackup && w.home() == Network::kBackup);
    CHECK(w.set_prefer(1500, Prefer::kBackup) == Action::kNone);   // the same choice again moves nothing
    CHECK(w.look(3000, true) == Action::kNone);
    CHECK(w.look(1000000, true) == Action::kNone && w.look(5000000, true) == Action::kNone && w.network() == Network::kBackup);
  }
  {   // the backup network chosen and it cannot be joined: the main one is the rescue, and the backup one is looked for again, less and less often
    wififallback::Watch w(true);
    CHECK(w.set_prefer(0, Prefer::kBackup) == Action::kJoinBackup);
    CHECK(w.look(29999, false) == Action::kNone);
    CHECK(w.look(30000, false) == Action::kJoinMain && w.network() == Network::kMain);   // never without a network
    CHECK(w.look(31000, true) == Action::kNone);
    CHECK(w.look(90999, true) == Action::kNone && w.look(91000, true) == Action::kLookForBackup);
    CHECK(w.looked(92000, false) == Action::kNone && w.network() == Network::kMain);
    CHECK(w.look(151000, true) == Action::kLookForBackup);
    CHECK(w.looked(152000, true) == Action::kJoinBackup && w.network() == Network::kBackup);
    // seen and not joined (a changed password): back to the main one, and the backup one is looked for less often
    CHECK(w.look(182000, false) == Action::kJoinMain && w.network() == Network::kMain);
    CHECK(w.look(183000, true) == Action::kNone);
    CHECK(w.look(302999, true) == Action::kNone && w.look(303000, true) == Action::kLookForBackup);
  }
  {   // the main network chosen while the screen is on the backup one
    wififallback::Watch w(true);
    CHECK(w.look(0, false) == Action::kNone && w.look(30000, false) == Action::kJoinBackup);
    CHECK(w.look(31000, true) == Action::kNone);
    CHECK(w.set_prefer(40000, Prefer::kMain) == Action::kJoinMain && w.network() == Network::kMain);
    CHECK(w.set_prefer(41000, Prefer::kAuto) == Action::kNone && w.network() == Network::kMain);
    // main and auto are the same afterwards: the main network is the home one
    CHECK(w.home() == Network::kMain && w.look(50000, true) == Action::kNone);
  }
  {   // auto while on the backup network does not move it; the usual look for the main one goes on
    wififallback::Watch w(true);
    CHECK(w.set_prefer(0, Prefer::kBackup) == Action::kJoinBackup);
    CHECK(w.look(1000, true) == Action::kNone);
    CHECK(w.set_prefer(2000, Prefer::kAuto) == Action::kNone && w.network() == Network::kBackup);
    CHECK(w.look(62000, true) == Action::kLookForMain && w.looked(63000, true) == Action::kJoinMain);
  }
  {   // without a backup network nothing is chosen
    wififallback::Watch none(false);
    CHECK(none.set_prefer(0, Prefer::kBackup) == Action::kNone && none.network() == Network::kMain && none.look(100000, false) == Action::kNone);
  }
  {   // the refresh icon asks for the network again by hand: the wait for it starts over
    wififallback::Watch w(true);
    CHECK(w.look(0, false) == Action::kNone);
    w.asked_again(29000);
    CHECK(w.look(30000, false) == Action::kNone && w.look(58999, false) == Action::kNone && w.look(59000, false) == Action::kJoinBackup);
  }
}

void settings() {
  PanelConfig c;
  CHECK(c.wifi_prefer == "auto" && screen_value(c, "wifi.prefer") == "auto");
  CHECK(screen_set(c, "wifi.prefer", "backup") && c.wifi_prefer == "backup" && screen_value(c, "wifi.prefer") == "backup");
  CHECK(!screen_set(c, "wifi.prefer", "sometimes") && c.wifi_prefer == "backup");
  CHECK(!screen_set(c, "wifi.prefer", "Backup") && c.wifi_prefer == "backup");
  CHECK(screen_set(c, "wifi.prefer", "") && c.wifi_prefer == "auto");   // an empty value is the default
  CHECK(console_line(c, "set wifi.prefer main").action == ConsoleAction::kSave && c.wifi_prefer == "main");
  CHECK(console_line(c, "set wifi.prefer other").action == ConsoleAction::kNone && c.wifi_prefer == "main");
  CHECK(console_line(c, "set wifi.prefer").action == ConsoleAction::kNone && c.wifi_prefer == "main");
  CHECK(console_line(c, "set wifi.prefer backup").action == ConsoleAction::kSave && c.wifi_prefer == "backup");
  // the address of the radio keeps working next to it
  CHECK(screen_set(c, "wifi.ip", "192.168.1.5") && c.wifi_net.ip == "192.168.1.5" && c.wifi_prefer == "backup");
  CHECK(std::string(kConsoleHelp).find("wifi.prefer") != std::string::npos);
  CHECK(config_summary(c, false).find("use backup") != std::string::npos);
  // kept in the settings file; anything unknown (or nothing, from an older image) reads as the automatic choice
  CHECK(read_config(config_json(c)).wifi_prefer == "backup");
  CHECK(read_config("{\"wifi_prefer\":\"x\"}").wifi_prefer == "auto" && read_config("{}").wifi_prefer == "auto" && read_config("{\"wifi_prefer\":\"main\"}").wifi_prefer == "main");
  // the web access: a plain setting, used at once, refused when it is not one of the three
  CHECK(web::plain_key("wifi.prefer") && web::applies_at_once("wifi.prefer"));
  PanelConfig edited;
  edited.web_edit = true;
  const web::Change change = web::apply_change(edited, "{\"values\":{\"wifi.prefer\":\"backup\"}}", 0);
  CHECK(change.status == 200 && !change.restart && edited.wifi_prefer == "backup");
  CHECK(web::apply_change(edited, "{\"values\":{\"wifi.prefer\":\"nonsense\"}}", 0).status == 400 && edited.wifi_prefer == "backup");
  CHECK(web::config_values_json(edited).find("\"wifi.prefer\":\"backup\"") != std::string::npos);
}

void retry_state() {
  using retry::Phase;
  retry::Retry r;
  CHECK(r.phase(0) == Phase::kIdle);
  CHECK(r.begin(1000) && r.phase(1000) == Phase::kBusy && !r.begin(2000));   // one try at a time
  r.ended(500, 3000, true);   // a turn that began before the touch says nothing of it
  CHECK(r.phase(3000) == Phase::kBusy);
  r.ended(1500, 3000, true);
  CHECK(r.phase(3000) == Phase::kOk && r.phase(3000 + retry::kShowMs - 1) == Phase::kOk && r.phase(3000 + retry::kShowMs) == Phase::kIdle);
  CHECK(r.begin(10000));
  r.ended(10500, 12000, false);
  CHECK(r.phase(12000) == Phase::kFailed && r.phase(12000 + retry::kShowMs) == Phase::kIdle);
  r.ended(10500, 12100, true);   // nothing is under way: no change
  CHECK(r.phase(12100) == Phase::kFailed);
  // no turn comes out (the network is down): told as failed after a while, and for a few seconds
  CHECK(r.begin(20000) && r.phase(20000 + retry::kBusyMaxMs - 1) == Phase::kBusy);
  CHECK(r.phase(20000 + retry::kBusyMaxMs) == Phase::kFailed && r.phase(20000 + retry::kBusyMaxMs + retry::kShowMs) == Phase::kIdle);
  r.ended(20500, 20000 + retry::kBusyMaxMs + 1000, true);   // too late: it was already told as failed
  CHECK(r.phase(20000 + retry::kBusyMaxMs + 1000) == Phase::kFailed);
  CHECK(r.begin(20000 + retry::kBusyMaxMs + 1000) && r.phase(20000 + retry::kBusyMaxMs + 1000) == Phase::kBusy);   // and another may be asked
}

void steady_signal() {
  cover::Bars bars;   // -85, -75, -67, -55
  // the mean of the last readings
  cover::Smoother s;
  cover::Smoothed a = s.feed(0, true, true, -60);
  CHECK(a.joined && a.rssi == -60 && !a.held);
  a = s.feed(3000, true, true, -62);
  CHECK(a.rssi == -61);
  // a reading that fails while the network has its address: the last good one stands for a while, then it is told as not known
  a = s.feed(6000, true, false, 0);
  CHECK(a.joined && a.held && a.rssi == -61);
  a = s.feed(3000 + cover::kHoldMs - 1, true, true, 0);   // a reading of 0 is no reading either
  CHECK(a.joined && a.held && a.rssi == -61);
  a = s.feed(3000 + cover::kHoldMs, true, false, 0);
  CHECK(a.joined && !a.held && a.rssi == 0);
  // a real cut (the address is gone) is told at once, and what was read before it is not held over it
  a = s.feed(1000, true, true, -60);
  a = s.feed(2000, false, false, 0);
  CHECK(!a.joined && !a.held && a.rssi == 0);
  a = s.feed(3000, true, false, 0);
  CHECK(a.joined && !a.held && a.rssi == 0);
  // the window holds four readings
  cover::Smoother w;
  for (int i = 0; i < 4; ++i) w.feed(i * 3000, true, true, -50);
  CHECK(w.feed(12000, true, true, -90).rssi == -60);
  // a dip of one reading does not take the bars away from the icon
  cover::Smoother d;
  for (int i = 0; i < 4; ++i) d.feed(i * 3000, true, true, -52);
  const cover::Smoothed dip = d.feed(12000, true, true, -85);
  CHECK(cover::bars_of(dip.rssi, bars) >= 3);

  // the margin of the bars
  CHECK(cover::bars_of(-68, bars) == 2 && cover::steady_bars(-68, bars, 3) == 3);   // just under the third level: it stays
  CHECK(cover::steady_bars(-71, bars, 3) == 2);                                     // more than 3 dB under: it goes
  CHECK(cover::steady_bars(-60, bars, 2) == 3 && cover::steady_bars(-60, bars, 3) == 3);   // up at once
  CHECK(cover::steady_bars(0, bars, 4) == 0 && cover::steady_bars(5, bars, 4) == 0);        // not measured: no bars
  CHECK(cover::steady_bars(-90, bars, 1) == 0 && cover::steady_bars(-87, bars, 1) == 1);
  const cover::Cover steady = cover::cover_of(true, true, -68, false, false, false, bars, 3);
  CHECK(steady.kind == cover::Kind::kOk && steady.bars == 3);
  CHECK(cover::cover_of(true, true, -68, false, false, false, bars).bars == 2);
  CHECK(cover::cover_of(true, false, -68, false, false, false, bars, 3).kind == cover::Kind::kDisconnected);   // a real cut is never held
}

void words() {
  for (const char* key : {"wifi_use_backup", "wifi_use_main", "wifi_no_backup", "wifi_mode_auto", "wifi_mode_hand"}) {
    CHECK(text::known_key(key));
    for (const std::string_view language : text::kLanguages) CHECK(text::word(key, language) != key && !text::word(key, language).empty());
  }
  for (const std::string_view language : text::kLanguages) CHECK(text::word("wifi_use_backup", language) != text::word("wifi_use_main", language));
  CHECK(text::word("wifi_use_backup", "es") == "Usar la red de respaldo" && text::word("wifi_use_main", "pt") == "Usar a rede principal");
}

}  // namespace

int main() {
  prefer_rules();
  settings();
  retry_state();
  steady_signal();
  words();
  FINISH("test_wifi_prefer");
}
