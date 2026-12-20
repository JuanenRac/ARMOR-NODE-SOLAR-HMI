// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// The Wi-Fi coverage icon (the bars from the thresholds of the settings, its five states), the lines of the Wi-Fi link on the About page, the wait of the reading link after turns with no
// answer, the wait of the radio before it joins again, and the settings that drive all of that (power save, 20 MHz, thresholds, the longest wait).
#include <cstdint>
#include <string>

#include "check.hpp"
#include "link_backoff.hpp"
#include "panel_config.hpp"
#include "panel_console.hpp"
#include "solar_wifi_backoff.h"
#include "wifi_cover.hpp"

using namespace armor::solarhmi;
using cover::Kind;

namespace {

void test_thresholds_are_read_strictly() {
  cover::Bars bars;
  CHECK(cover::read_bars("-85,-75,-67,-55", bars) && bars.dbm[0] == -85 && bars.dbm[3] == -55);
  CHECK(cover::read_bars(" -90 , -80 , -70 , -60 ", bars) && bars.dbm[0] == -90 && bars.dbm[3] == -60);
  CHECK(cover::bars_text(bars) == "-90,-80,-70,-60");
  cover::Bars kept;
  for (const char* bad : {"", "-85,-75,-67", "-85,-75,-67,-55,-50", "-85,-75,-67,", "-55,-67,-75,-85", "-85,-85,-67,-55", "-101,-75,-67,-55", "-85,-75,-67,-19", "85,75,67,55", "-8x,-75,-67,-55", "-85;-75;-67;-55",
                          "--85,-75,-67,-55", "-,-75,-67,-55"}) {
    CHECK(!cover::read_bars(bad, kept));
    CHECK(kept.dbm[0] == -85 && kept.dbm[3] == -55);   // a text that cannot be read leaves the levels as they were
  }
  CHECK(std::string(cover::kDefaultBars) == "-85,-75,-67,-55");
}

void test_bars_follow_the_signal() {
  const cover::Bars bars;
  CHECK(cover::bars_of(-40, bars) == 4);
  CHECK(cover::bars_of(-55, bars) == 4);   // a threshold itself counts
  CHECK(cover::bars_of(-56, bars) == 3);
  CHECK(cover::bars_of(-67, bars) == 3);
  CHECK(cover::bars_of(-68, bars) == 2);
  CHECK(cover::bars_of(-75, bars) == 2);
  CHECK(cover::bars_of(-76, bars) == 1);
  CHECK(cover::bars_of(-85, bars) == 1);
  CHECK(cover::bars_of(-86, bars) == 0);
  CHECK(cover::bars_of(-100, bars) == 0);
  CHECK(cover::bars_of(0, bars) == 0);   // not measured
  CHECK(cover::bars_of(5, bars) == 0);
  cover::Bars strict;
  CHECK(cover::read_bars("-70,-60,-50,-40", strict));
  CHECK(cover::bars_of(-65, strict) == 1 && cover::bars_of(-45, strict) == 3);
}

void test_the_five_states() {
  const cover::Bars bars;
  // the radio is off: empty bars, struck out
  CHECK(cover::cover_of(false, false, 0, false, true, true, bars).kind == Kind::kOff);
  // on but not joined
  CHECK(cover::cover_of(true, false, 0, false, true, true, bars).kind == Kind::kDisconnected);
  // joined and the server answers: the bars of the signal
  const cover::Cover ok = cover::cover_of(true, true, -60, false, true, true, bars);
  CHECK(ok.kind == Kind::kOk && ok.bars == 3);
  // joined and no server is asked (not set up, or the demonstration): still the plain bars
  CHECK(cover::cover_of(true, true, -60, false, false, false, bars).kind == Kind::kOk);
  // joined but the reading link gets no answer: the bars and a warning
  const cover::Cover silent = cover::cover_of(true, true, -80, false, true, false, bars);
  CHECK(silent.kind == Kind::kNoServer && silent.bars == 1);
  // the cable carries the traffic whatever the radio does
  CHECK(cover::cover_of(true, true, -60, true, true, true, bars).kind == Kind::kEthernet);
  CHECK(cover::cover_of(false, false, 0, true, true, false, bars).kind == Kind::kEthernet);
  // the five are different from each other
  CHECK(ok != silent);
  const cover::Cover two{Kind::kOk, 2}, same{Kind::kOk, 2}, three{Kind::kOk, 3}, off{Kind::kOff, 0}, lost{Kind::kDisconnected, 0};
  CHECK(two == same);
  CHECK(two != three);
  CHECK(off != lost);
}

void test_the_lines_of_the_about_page() {
  cover::Wifi wifi;
  const auto empty = cover::about_rows(wifi, -1);
  CHECK(empty.size() == 7);
  CHECK(empty[0].first == "about_wifi_net" && empty[0].second == cover::kUnknown);
  CHECK(empty[2].second == cover::kUnknown && empty[3].second == cover::kUnknown);   // no signal, no channel
  CHECK(empty[4].first == "about_wifi_reconnects" && empty[4].second == "0");
  CHECK(empty[5].second == cover::kUnknown);   // no cut yet
  CHECK(empty[6].first == "about_server_answer" && empty[6].second == cover::kUnknown);   // never answered
  wifi.joined = true;
  wifi.ssid = "Casa";
  wifi.address = "192.168.0.240";
  wifi.rssi = -67;
  wifi.channel = 6;
  wifi.reconnects = 3;
  wifi.last_reason = 200;
  const auto rows = cover::about_rows(wifi, 4);
  CHECK(rows[0].second == "Casa" && rows[1].second == "192.168.0.240" && rows[2].second == "-67 dBm" && rows[3].second == "6");
  CHECK(rows[4].second == "3" && rows[5].second == "200 beacon timeout" && rows[6].second == "4 s");
  wifi.joined = false;   // the figures of a network that is gone are not shown as if it were there
  const auto gone = cover::about_rows(wifi, 4);
  CHECK(gone[0].second == cover::kUnknown && gone[2].second == cover::kUnknown && gone[3].second == cover::kUnknown);
  CHECK(std::string(cover::reason_name(201)) == "network not found" && std::string(cover::reason_name(9999)) == "other");
}

void test_the_line_of_the_log() {
  cover::Wifi wifi;
  wifi.joined = true;
  wifi.ssid = "Casa";
  wifi.rssi = -71;
  wifi.channel = 11;
  wifi.reconnects = 2;
  wifi.last_reason = 8;
  const std::string line = cover::log_line(wifi, 12, 3);
  CHECK(line.find("Casa -71 dBm ch 11") != std::string::npos);
  CHECK(line.find("cuts 2 (last 8)") != std::string::npos);
  CHECK(line.find("last answer 12 s ago") != std::string::npos && line.find("failed turns 3") != std::string::npos);
  const std::string lost = cover::log_line(cover::Wifi{}, -1, 0);
  CHECK(lost.find("not joined") != std::string::npos && lost.find("never answered") != std::string::npos);
}

void test_the_wait_of_the_reading_link() {
  using backoff::wait_ms;
  CHECK(wait_ms(0, 2000, 10000) == 2000);    // answering: the usual wait
  CHECK(wait_ms(1, 2000, 10000) == 4000);
  CHECK(wait_ms(2, 2000, 10000) == 8000);
  CHECK(wait_ms(3, 2000, 10000) == 10000);   // the limit
  CHECK(wait_ms(50, 2000, 10000) == 10000);
  CHECK(wait_ms(1000000, 2000, 60000) == 60000);
  CHECK(wait_ms(5, 2000, 1000) == 2000);     // a limit under the usual wait never shortens it
  CHECK(wait_ms(5, 2000, 2000) == 2000);
  for (unsigned failed = 0; failed < 40; ++failed) CHECK(wait_ms(failed, 2000, 30000) >= 2000 && wait_ms(failed, 2000, 30000) <= 30000);
  CHECK(wait_ms(2, 2000, 30000) <= wait_ms(3, 2000, 30000));   // never shorter than before
}

void test_the_wait_of_the_radio() {
  CHECK(solar_wifi_retry_delay_ms(0) == 250);
  CHECK(solar_wifi_retry_delay_ms(1) == 250);   // the first cut: again at once
  CHECK(solar_wifi_retry_delay_ms(2) == 1000);
  CHECK(solar_wifi_retry_delay_ms(3) == 2000);
  CHECK(solar_wifi_retry_delay_ms(4) == 4000);
  CHECK(solar_wifi_retry_delay_ms(5) == 8000);
  CHECK(solar_wifi_retry_delay_ms(6) == 15000);
  CHECK(solar_wifi_retry_delay_ms(1000) == 15000);
  CHECK(solar_wifi_retry_delay_ms(0xFFFFFFFFu) == 15000);
}

void test_the_settings() {
  const PanelConfig defaults;
  CHECK(!defaults.wifi_ps);   // the radio never sleeps unless asked
  CHECK(defaults.wifi_ht20 && defaults.link_backoff_s == 10 && defaults.wifi_bars == "-85,-75,-67,-55");
  const PanelConfig empty = read_config("{}");   // a file of an older image has none of the four
  CHECK(!empty.wifi_ps && empty.wifi_ht20 && empty.link_backoff_s == 10 && empty.wifi_bars == cover::kDefaultBars);
  PanelConfig config;
  CHECK(console_line(config, "set wifi.powersave on").action == ConsoleAction::kSave && config.wifi_ps);
  CHECK(console_line(config, "set wifi.powersave off").action == ConsoleAction::kSave && !config.wifi_ps);
  CHECK(console_line(config, "set wifi.powersave maybe").action != ConsoleAction::kSave && !config.wifi_ps);
  CHECK(console_line(config, "set wifi.ht20 off").action == ConsoleAction::kSave && !config.wifi_ht20);
  CHECK(console_line(config, "set link.backoff 30").action == ConsoleAction::kSave && config.link_backoff_s == 30);
  CHECK(console_line(config, "set link.backoff 1").action != ConsoleAction::kSave && config.link_backoff_s == 30);
  CHECK(console_line(config, "set link.backoff 61").action != ConsoleAction::kSave && config.link_backoff_s == 30);
  CHECK(console_line(config, "set link.backoff abc").action != ConsoleAction::kSave && config.link_backoff_s == 30);
  CHECK(console_line(config, "set wifi.bars -88,-78,-68,-58").action == ConsoleAction::kSave && config.wifi_bars == "-88,-78,-68,-58");
  CHECK(console_line(config, "set wifi.bars -58,-68,-78,-88").action != ConsoleAction::kSave && config.wifi_bars == "-88,-78,-68,-58");
  CHECK(console_line(config, "set wifi.bars nonsense").action != ConsoleAction::kSave && config.wifi_bars == "-88,-78,-68,-58");
  // the keys that start with "wifi." and belong to these settings are not taken for the address of the radio
  CHECK(config.wifi_net.dhcp && config.wifi_net.ip.empty());
  CHECK(screen_value(config, "wifi.powersave") == "off" && screen_value(config, "wifi.ht20") == "off" && screen_value(config, "link.backoff") == "30" && screen_value(config, "wifi.bars") == "-88,-78,-68,-58");
  // written and read back; a value out of range or not readable is the default
  config.wifi_ps = true;
  const PanelConfig back = read_config(config_json(config));
  CHECK(back.wifi_ps && !back.wifi_ht20 && back.link_backoff_s == 30 && back.wifi_bars == "-88,-78,-68,-58");
  CHECK(read_config("{\"link_backoff_s\":1}").link_backoff_s == 10 && read_config("{\"link_backoff_s\":999}").link_backoff_s == 10);
  CHECK(read_config("{\"wifi_bars\":\"-50,-60,-70,-80\"}").wifi_bars == cover::kDefaultBars);
  CHECK(read_config("{\"wifi_bars\":\"-90, -80, -70, -60\"}").wifi_bars == "-90,-80,-70,-60");
  CHECK(config_summary(config, false).find("wifi power save on 20 MHz channel off bars at -88,-78,-68,-58 dBm (margin 3 dB), heap check off, link backoff up to 30 s") != std::string::npos);
  // the diagnostic heap check: off by default, kept in the file, set from the console, never from the web
  CHECK(!defaults.diag_heap && !empty.diag_heap);
  CHECK(console_line(config, "set diag.heap on").action == ConsoleAction::kSave && config.diag_heap && screen_value(config, "diag.heap") == "on");
  CHECK(read_config(config_json(config)).diag_heap);
  CHECK(console_line(config, "set diag.heap maybe").action != ConsoleAction::kSave && config.diag_heap);
  CHECK(console_line(config, "set diag.heap off").action == ConsoleAction::kSave && !config.diag_heap);
  CHECK(std::string(kConsoleHelp).find("set diag.heap") != std::string::npos);
  // how long an alarm may be away before its "seen for" time starts again (10 to 3600 seconds, 60 by default)
  CHECK(defaults.alarm_forget_s == 60 && empty.alarm_forget_s == 60);
  CHECK(console_line(config, "set alarm.forget 300").action == ConsoleAction::kSave && config.alarm_forget_s == 300 && screen_value(config, "alarm.forget") == "300");
  CHECK(read_config(config_json(config)).alarm_forget_s == 300);
  CHECK(console_line(config, "set alarm.forget 9").action != ConsoleAction::kSave && config.alarm_forget_s == 300);
  CHECK(console_line(config, "set alarm.forget 3601").action != ConsoleAction::kSave && config.alarm_forget_s == 300);
  CHECK(console_line(config, "set alarm.forget abc").action != ConsoleAction::kSave && config.alarm_forget_s == 300);
  CHECK(read_config("{\"alarm_forget_s\":1}").alarm_forget_s == 60 && read_config("{\"alarm_forget_s\":99999}").alarm_forget_s == 60);
  CHECK(std::string(kConsoleHelp).find("set alarm.forget") != std::string::npos);
  // the levels of the alarms and the margin of the coverage icon: the starting values are the ones that were fixed in the code
  {
    const Thresholds fixed;   // what the pages used before the settings
    const Thresholds starting = thresholds_of(PanelConfig{});
    CHECK(starting.cell_high_v == fixed.cell_high_v && starting.cell_low_v == fixed.cell_low_v && starting.spread_warn_mv == fixed.spread_warn_mv);
    CHECK(starting.temp_high_c == fixed.temp_high_c && starting.temp_low_c == fixed.temp_low_c && starting.soc_low_percent == fixed.soc_low_percent);
    const Thresholds from_empty = thresholds_of(read_config("{}"));
    CHECK(from_empty.cell_high_v == fixed.cell_high_v && from_empty.temp_low_c == fixed.temp_low_c && read_config("{}").wifi_hysteresis_db == cover::kHysteresisDb);
    PanelConfig levels;
    CHECK(console_line(levels, "set alarm.cell_high 3600").action == ConsoleAction::kSave && levels.alarm_cell_high_mv == 3600 && screen_value(levels, "alarm.cell_high") == "3600");
    CHECK(console_line(levels, "set alarm.cell_low 2800").action == ConsoleAction::kSave && levels.alarm_cell_low_mv == 2800);
    CHECK(console_line(levels, "set alarm.spread 150").action == ConsoleAction::kSave && levels.alarm_spread_mv == 150);
    CHECK(console_line(levels, "set alarm.temp_high 60").action == ConsoleAction::kSave && levels.alarm_temp_high_c == 60);
    CHECK(console_line(levels, "set alarm.temp_low -5").action == ConsoleAction::kSave && levels.alarm_temp_low_c == -5 && screen_value(levels, "alarm.temp_low") == "-5");
    CHECK(console_line(levels, "set alarm.soc_low 30").action == ConsoleAction::kSave && levels.alarm_soc_low_percent == 30);
    CHECK(console_line(levels, "set wifi.hysteresis 5").action == ConsoleAction::kSave && levels.wifi_hysteresis_db == 5 && screen_value(levels, "wifi.hysteresis") == "5");
    const Thresholds set = thresholds_of(levels);
    CHECK(set.cell_high_v == 3.6 && set.cell_low_v == 2.8 && set.spread_warn_mv == 150 && set.temp_high_c == 60 && set.temp_low_c == -5 && set.soc_low_percent == 30);
    // written and read back
    const PanelConfig kept = read_config(config_json(levels));
    CHECK(kept.alarm_cell_high_mv == 3600 && kept.alarm_cell_low_mv == 2800 && kept.alarm_spread_mv == 150 && kept.alarm_temp_high_c == 60 && kept.alarm_temp_low_c == -5);
    CHECK(kept.alarm_soc_low_percent == 30 && kept.wifi_hysteresis_db == 5);
    // out of range, not a number, or a low level that would not be under its high one: refused, and nothing changes
    for (const char* bad : {"set alarm.cell_high 2999", "set alarm.cell_high 4501", "set alarm.cell_high 3.6", "set alarm.cell_high abc", "set alarm.cell_high 2800", "set alarm.cell_low 3600",
                            "set alarm.cell_low 1999", "set alarm.spread 9", "set alarm.spread 1001", "set alarm.temp_high 19", "set alarm.temp_high 101", "set alarm.temp_high -5",
                            "set alarm.temp_low 21", "set alarm.temp_low -41", "set alarm.temp_low 60", "set alarm.soc_low 51", "set alarm.soc_low -1", "set wifi.hysteresis 11", "set wifi.hysteresis -1",
                            "set alarm.temp_low -", "set alarm.temp_low 1234567"})
      CHECK(console_line(levels, bad).action != ConsoleAction::kSave);
    CHECK(levels.alarm_cell_high_mv == 3600 && levels.alarm_cell_low_mv == 2800 && levels.alarm_temp_high_c == 60 && levels.alarm_temp_low_c == -5 && levels.wifi_hysteresis_db == 5);
    // a low level is never put at or over its high one, and a high one never under its low one
    PanelConfig pair;
    CHECK(console_line(pair, "set alarm.cell_low 3400").action == ConsoleAction::kSave);
    CHECK(console_line(pair, "set alarm.cell_high 3300").action != ConsoleAction::kSave && pair.alarm_cell_high_mv == 3550);
    CHECK(console_line(pair, "set alarm.cell_high 3500").action == ConsoleAction::kSave && console_line(pair, "set alarm.cell_low 3500").action != ConsoleAction::kSave && pair.alarm_cell_low_mv == 3400);
    CHECK(console_line(pair, "set alarm.temp_high 20").action == ConsoleAction::kSave && console_line(pair, "set alarm.temp_low 20").action != ConsoleAction::kSave && pair.alarm_temp_low_c == 0);
    CHECK(console_line(pair, "set alarm.temp_low 10").action == ConsoleAction::kSave && console_line(pair, "set alarm.temp_high 20").action == ConsoleAction::kSave);
    // a file with a value out of its range has the starting one; a pair that is turned round has both starting values
    const PanelConfig odd = read_config("{\"alarm_cell_high_mv\":9999,\"alarm_spread_mv\":5,\"alarm_soc_low_percent\":99,\"wifi_hysteresis_db\":50}");
    CHECK(odd.alarm_cell_high_mv == 3550 && odd.alarm_spread_mv == 100 && odd.alarm_soc_low_percent == 20 && odd.wifi_hysteresis_db == cover::kHysteresisDb);
    const PanelConfig turned = read_config("{\"alarm_cell_high_mv\":3100,\"alarm_cell_low_mv\":3400,\"alarm_temp_high_c\":20,\"alarm_temp_low_c\":20}");
    CHECK(turned.alarm_cell_high_mv == 3550 && turned.alarm_cell_low_mv == 2900 && turned.alarm_temp_high_c == 55 && turned.alarm_temp_low_c == 0);
    const PanelConfig apart = read_config("{\"alarm_cell_high_mv\":3200,\"alarm_cell_low_mv\":3100,\"alarm_temp_high_c\":25,\"alarm_temp_low_c\":-10}");
    CHECK(apart.alarm_cell_high_mv == 3200 && apart.alarm_cell_low_mv == 3100 && apart.alarm_temp_high_c == 25 && apart.alarm_temp_low_c == -10);
    CHECK(config_summary(levels, false).find("alarm levels: cell 2800 to 3600 mV, spread 150 mV, temperature -5 to 60 C, low charge 30 %") != std::string::npos);
    for (const char* word : {"set alarm.cell_high", "set alarm.cell_low", "set alarm.spread", "set alarm.temp_high", "set alarm.temp_low", "set alarm.soc_low", "set wifi.hysteresis"})
      CHECK(std::string(kConsoleHelp).find(word) != std::string::npos);
    // the margin of the coverage icon follows the setting: a bar held 3 dB by default, none at 0, more at 6
    const cover::Bars bars;   // the starting levels, -85,-75,-67,-55
    CHECK(cover::steady_bars(-69, bars, 3, 0) == 2 && cover::steady_bars(-69, bars, 3) == 3 && cover::steady_bars(-72, bars, 3, 6) == 3 && cover::steady_bars(-72, bars, 3) == 2);
    CHECK(cover::cover_of(true, true, -69, false, false, false, bars, 3, 0).bars == 2 && cover::cover_of(true, true, -69, false, false, false, bars, 3, 6).bars == 3);
  }
  CHECK(std::string(kConsoleHelp).find("set wifi.powersave") != std::string::npos && std::string(kConsoleHelp).find("set link.backoff") != std::string::npos);
}

}  // namespace

int main() {
  test_thresholds_are_read_strictly();
  test_bars_follow_the_signal();
  test_the_five_states();
  test_the_lines_of_the_about_page();
  test_the_line_of_the_log();
  test_the_wait_of_the_reading_link();
  test_the_wait_of_the_radio();
  test_the_settings();
  FINISH("wifi_cover");
}
