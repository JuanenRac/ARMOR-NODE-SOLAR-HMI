// ARMOR-NODE-SOLAR-HMI host tests - what may move on the screen: nothing without a fresh figure, the direction and the speed of the real power, and the setting of the animations.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <cmath>
#include <limits>

#include "../core/flow_model.hpp"
#include "../core/panel_console.hpp"
#include "check.hpp"

using namespace armor::solarhmi;

int main() {
  // no figure, an old one, a rest and nonsense: nothing moves
  CHECK(!flow::moving(flow::of(std::nullopt, true)));
  CHECK(!flow::moving(flow::of(Reading(1500.0), false)));
  CHECK(!flow::moving(flow::of(Reading(0.0), true)));
  CHECK(!flow::moving(flow::of(Reading(flow::kStillWatts), true)));
  CHECK(!flow::moving(flow::of(Reading(-flow::kStillWatts), true)));
  CHECK(!flow::moving(flow::of(Reading(std::numeric_limits<double>::quiet_NaN()), true)));
  // the sign is the direction; more power is faster, between the two limits
  CHECK(flow::of(Reading(100.0), true).direction == flow::Direction::kForward);
  CHECK(flow::of(Reading(-100.0), true).direction == flow::Direction::kBackward);
  CHECK(flow::period_of(100.0) > flow::period_of(1000.0));
  CHECK(flow::period_of(1000.0) > flow::period_of(4000.0));
  CHECK(flow::period_of(-1000.0) == flow::period_of(1000.0));
  CHECK(flow::period_of(21.0) <= flow::kSlowestMs);
  CHECK(flow::period_of(50000.0) == flow::kFastestMs);

  Snapshot snapshot;
  snapshot.totals.pv_w = 2000.0;
  snapshot.totals.load_w = 500.0;
  snapshot.totals.battery_w = -300.0;
  // sums with no equipment behind them are not believed
  CHECK(!flow::moving(flow::plant_of(snapshot, Link::kOnline).panels));
  Inverter inverter;
  inverter.grid_v = 231.0;
  snapshot.inverters.push_back(inverter);
  Battery battery;
  snapshot.batteries.push_back(battery);
  flow::Plant plant = flow::plant_of(snapshot, Link::kOnline);
  CHECK(plant.live && flow::moving(plant.panels) && flow::moving(plant.home));
  CHECK(plant.battery.direction == flow::Direction::kBackward);
  CHECK(flow::grid_present(plant));
  // the server stops answering: all stands still and the grid is not told
  for (const Link link : {Link::kStale, Link::kNever}) {
    plant = flow::plant_of(snapshot, link);
    CHECK(!plant.live && !flow::moving(plant.panels) && !flow::moving(plant.home) && !flow::moving(plant.battery) && !plant.grid_volts);
  }
  // old equipment
  snapshot.inverters[0].stale = true;
  plant = flow::plant_of(snapshot, Link::kOnline);
  CHECK(!flow::moving(plant.panels) && !flow::moving(plant.home) && !plant.grid_volts && flow::moving(plant.battery));
  snapshot.batteries[0].stale = true;
  CHECK(!flow::moving(flow::plant_of(snapshot, Link::kOnline).battery));
  // a negative production or consumption moves nothing
  snapshot.inverters[0].stale = false;
  snapshot.totals.pv_w = -500.0;
  CHECK(!flow::moving(flow::plant_of(snapshot, Link::kOnline).panels));

  // the marks stay on their line, and go the other way backward
  const flow::Flow ahead = flow::of(Reading(1000.0), true), back = flow::of(Reading(-1000.0), true);
  for (std::uint32_t now = 0; now < 5000; now += 37)
    for (int mark = 0; mark < 4; ++mark) {
      const double a = flow::phase(ahead, now, mark, 4), b = flow::phase(back, now, mark, 4);
      CHECK(a >= 0 && a < 1);
      CHECK(std::fabs(a + b - 1.0) < 1e-9);
    }
  CHECK(flow::phase(flow::Flow{}, 1234, 1, 4) == 0);
  // one battery by its current: the same rules, and twice the current is twice as fast between the limits
  CHECK(!flow::moving(flow::of_current(std::nullopt, true, flow::kBankFullAmps)));
  CHECK(!flow::moving(flow::of_current(Reading(20.0), false, flow::kBankFullAmps)));
  CHECK(!flow::moving(flow::of_current(Reading(0.4), true, flow::kBankFullAmps)));
  CHECK(!flow::moving(flow::of_current(Reading(-0.4), true, flow::kBankFullAmps)));
  CHECK(flow::of_current(Reading(10.0), true, flow::kBankFullAmps).direction == flow::Direction::kForward);
  CHECK(flow::of_current(Reading(-10.0), true, flow::kBankFullAmps).direction == flow::Direction::kBackward);
  CHECK(flow::of_current(Reading(10.0), true, flow::kBankFullAmps).period_ms == 2 * flow::of_current(Reading(20.0), true, flow::kBankFullAmps).period_ms);
  CHECK(flow::of_current(Reading(500.0), true, flow::kBankFullAmps).period_ms == flow::kFastestMs);
  CHECK(flow::of_current(Reading(0.6), true, flow::kBankFullAmps).period_ms == 2 * flow::kSlowestMs);
  // the soft pulse: full for the first half of the second, never out
  for (std::uint32_t now = 0; now < 3000; now += 10) {
    CHECK(flow::pulse(now) >= 80);
    if (now % 1000 < 500) CHECK(flow::pulse(now) == 255);
  }
  CHECK(flow::pulse(750) == 80);

  // the setting: on unless switched off, kept in the settings document
  PanelConfig config;
  CHECK(screen_value(config, "screen.animations") == "on");
  CHECK(screen_set(config, "screen.animations", "off") && !config.animations);
  CHECK(!screen_set(config, "screen.animations", "maybe") && !config.animations);
  CHECK(!read_config(config_json(config)).animations);
  CHECK(read_config("{}").animations);

  FINISH("test_flow_model");
}
