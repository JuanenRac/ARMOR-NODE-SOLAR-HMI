// ARMOR-NODE-SOLAR-HMI host tests: the battery of the screen, its sounds and the level of its microphone, and their settings.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <string>
#include <vector>

#include "audio_plan.hpp"
#include "battery_level.hpp"
#include "check.hpp"
#include "panel_console.hpp"

using namespace armor::solarhmi;

int main() {
  {   // the battery: the curve, the divider, the smoothing and the low warning
    battery::Curve curve;
    CHECK(battery::read_curve(battery::kDefaultCurve, curve) && curve.count == 12);
    CHECK(battery::percent_of(3000, curve) == 0 && battery::percent_of(4400, curve) == 100 && battery::percent_of(3830, curve) == 50 && battery::percent_of(3850, curve) == 55);
    for (const char* bad : {"", "3300:0", "3300:0,3200:5", "3300:10,3400:5", "3300:0,3400:101", "3300:0;3400:5", "3300:0,3400:5,", "100:0,3400:5", "3300:0,99999999:5"}) CHECK(!battery::read_curve(bad, curve));
    CHECK(battery::battery_mv(2500, 1000) == 4200 && battery::battery_mv(2500, 1100) == 4620);
    battery::read_curve(battery::kDefaultCurve, curve);
    battery::Gauge gauge;
    CHECK(!gauge.read(1000, curve, 20).present);
    battery::State s = gauge.read(4180, curve, 20);
    CHECK(s.present && s.percent == 100 && !s.low);
    s = gauge.read(3780, curve, 20);
    CHECK(s.mv == 4080);
    for (int i = 0; i < 40; ++i) s = gauge.read(3720, curve, 20);
    CHECK(s.low);
    for (int i = 0; i < 40; ++i) s = gauge.read(3750, curve, 20);
    CHECK(s.low);   // 23 %: within the margin
    for (int i = 0; i < 40; ++i) s = gauge.read(3800, curve, 20);
    CHECK(!s.low);
    for (int i = 0; i < 40; ++i) s = gauge.read(3600, curve, 0);
    CHECK(!s.low);
    CHECK(!gauge.read(0, curve, 20).present);
  }
  {   // the sounds: once when something begins, and only good clips
    using sound::Event;
    sound::Watch watch;
    CHECK(watch.look({}).empty());
    CHECK(watch.look({1, false, false, false, 0, 0}) == std::vector<Event>{Event::kAlarm});
    CHECK(watch.look({1, false, false, false, 0, 0}).empty());
    CHECK(watch.look({2, true, true, true, 0, 0}).size() == 4);
    CHECK(watch.look({1, true, true, true, 0, 0}).empty());
    {   // an alarm about a battery or an inverter says which, and not twice
      sound::Watch kinds;
      CHECK(kinds.look({1, false, false, false, 1, 0}) == std::vector<Event>{Event::kBatteryAlarm});
      CHECK(kinds.look({2, false, false, false, 1, 1}) == std::vector<Event>{Event::kInverterAlarm});
      CHECK(kinds.look({2, false, false, false, 1, 1}).empty());
      CHECK(kinds.look({3, false, false, false, 2, 1}) == std::vector<Event>{Event::kBatteryAlarm});
      CHECK(kinds.look({4, false, false, false, 2, 1}) == std::vector<Event>{Event::kAlarm});
      CHECK(std::string(sound::name_of(Event::kBatteryAlarm)) == "battery_alarm" && std::string(sound::name_of(Event::kInverterAlarm)) == "inverter_alarm");
      CHECK(!sound::tones_of(Event::kBatteryAlarm).empty() && !sound::tones_of(Event::kInverterAlarm).empty());
    }
    CHECK(sound::clip_path("es", Event::kChainCut) == "/armor-audio/es/chain_cut.wav");
    CHECK(sound::samples_of(sound::tones_of(Event::kQuestion)).size() == 16u * 280u);
    std::vector<std::uint8_t> wav = {'R', 'I', 'F', 'F', 40, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 1, 0, 0x80, 0x3E, 0, 0, 0, 0x7D, 0, 0, 2, 0, 16, 0,
                                     'd', 'a', 't', 'a', 4, 0, 0, 0, 1, 0, 2, 0};
    std::size_t at = 0, length = 0;
    CHECK(sound::wav_data(wav.data(), wav.size(), at, length) && at == 44 && length == 4);
    wav[22] = 2;
    CHECK(!sound::wav_data(wav.data(), wav.size(), at, length));
    wav[22] = 1;
    wav[40] = 200;
    CHECK(!sound::wav_data(wav.data(), wav.size(), at, length));
    CHECK(!sound::wav_data(wav.data(), 10, at, length));
    std::vector<std::int16_t> quiet(320, 100), loud(320);
    for (std::size_t i = 0; i < loud.size(); ++i) loud[i] = i % 2 ? 16000 : -16000;
    CHECK(sound::level_of(quiet.data(), quiet.size()) == 0 && sound::level_of(loud.data(), loud.size()) >= 85 && sound::level_of(nullptr, 0) == 0);
  }
  {   // the settings
    PanelConfig c;
    CHECK(!c.battery_on && c.battery_capacity_mah == 6000 && c.battery_low == 20 && c.sound_on && !c.voice_on && c.volume == 60);
    CHECK(screen_set(c, "battery", "on") && screen_set(c, "battery.capacity", "3000") && screen_set(c, "battery.low", "0") && screen_set(c, "battery.calibration", "1050"));
    CHECK(screen_set(c, "battery.curve", "3300:0,4200:100") && !screen_set(c, "battery.curve", "4200:0,3300:100") && !screen_set(c, "battery.capacity", "10") && !screen_set(c, "battery.low", "90"));
    CHECK(screen_set(c, "sound", "off") && screen_set(c, "sound.voice", "on") && screen_set(c, "sound.volume", "0") && !screen_set(c, "sound.volume", "101"));
    const PanelConfig read = read_config(config_json(c));
    CHECK(read.battery_on && read.battery_capacity_mah == 3000 && read.battery_low == 0 && read.battery_calibration == 1050 && read.battery_curve == "3300:0,4200:100");
    CHECK(!read.sound_on && read.voice_on && read.volume == 0);
    CHECK(read_config("{\"battery_curve\":\"x\"}").battery_curve == battery::kDefaultCurve);
  }
  {   // one alarm ends as another begins: the count is the same and it is still heard
    sound::Watch watch;
    sound::Now now;
    now.alarms = now.battery_alarms = 1;
    now.battery_keys = {"stack-1/1/cell_high"};
    CHECK(!watch.look(now).empty() && watch.look(now).empty());
    now.battery_keys = {"stack-1/2/temp_out"};
    const auto heard = watch.look(now);
    CHECK(heard.size() == 1 && heard[0] == sound::Event::kBatteryAlarm);
  }
  FINISH("test_board_extras");
}
