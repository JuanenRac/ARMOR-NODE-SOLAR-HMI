// ARMOR-NODE-SOLAR-HMI host tests - the drop-down lists of the settings: every value offered is one the setting takes, and a value set by hand is kept.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <string>

#include "../core/panel_console.hpp"
#include "../core/screen_text.hpp"
#include "../core/setup_choices.hpp"
#include "check.hpp"

using namespace armor::solarhmi;

int main() {
  const char* keys[] = {"server.port", "screen.off", "screen.brightness", "screen.animations", "time.ntp", "eth.mask", "wifi.mask", "time.zone", "language"};
  for (const char* key : keys) {
    PanelConfig config;
    const choices::List list = choices::of(key, screen_value(config, key));
    CHECK(static_cast<bool>(list));
    CHECK(list.selected < list.items.size());
    for (const choices::Choice& item : list.items) {
      if (item.value.empty()) continue;   // a mask that was never set
      PanelConfig taken;
      CHECK(screen_set(taken, key, item.value));
      CHECK(screen_value(taken, key) == item.value);
      CHECK(item.word.empty() || text::known_key(item.word));
    }
  }
  // the default of a setting is in its list, not added to it
  PanelConfig fresh;
  for (const char* key : {"server.port", "screen.off", "screen.brightness", "time.ntp", "time.zone", "language"}) {
    const choices::List list = choices::of(key, screen_value(fresh, key));
    CHECK(list.items[list.selected].value == screen_value(fresh, key));
    CHECK(list.items.size() == choices::of(key, list.items.back().value).items.size());
  }
  // a value set by hand is shown first, selected, as it is
  const choices::List by_hand = choices::of("screen.off", "90");
  CHECK(by_hand.selected == 0 && by_hand.items[0].value == "90" && by_hand.items[0].text == "90");
  CHECK(by_hand.manual);
  const choices::List unset = choices::of("eth.mask", "");
  CHECK(unset.items[0].value.empty() && unset.items[0].text == "-");
  CHECK(!choices::of("screen.brightness", "85").manual);
  CHECK(choices::of("screen.brightness", "85").items[0].value == "85");
  // names, passwords, addresses and switches are not chosen from a list
  for (const char* key : {"server.host", "server.user", "server.password", "wifi.ssid", "wifi.password", "eth.ip", "eth.gw", "eth.dns", "web.sources", "pin", "server.tls", "link"})
    CHECK(!choices::of(key, ""));
  FINISH("test_setup_choices");
}
