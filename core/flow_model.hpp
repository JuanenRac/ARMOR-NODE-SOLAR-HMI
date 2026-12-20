// ARMOR-NODE-SOLAR-HMI - what may move on the screen, and how fast, worked out from one answer of the server. An animation never says more than the data: a power that is missing, a
// reading that is old or a server that does not answer give no movement at all. Nothing here draws; tested on a computer.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cmath>
#include <cstdint>
#include <optional>

#include "solar_data.hpp"
#include "solar_view.hpp"

namespace armor::solarhmi::flow {

// The same line as screen_model.hpp flow_key: at or below it the equipment is at rest.
constexpr double kStillWatts = 20.0;
constexpr double kFullWatts = 5000.0;                 // from here up the movement is as fast as it gets
constexpr std::uint32_t kSlowestMs = 3200, kFastestMs = 800;   // the time a mark takes to go along a line
constexpr double kGridPresentVolts = 50.0;

enum class Direction { kStill, kForward, kBackward };

struct Flow {
  Direction direction = Direction::kStill;
  std::uint32_t period_ms = 0;   // 0 while still
};

inline bool moving(const Flow& flow) { return flow.direction != Direction::kStill; }

inline std::uint32_t period_of(double watts) {
  const double size = std::fabs(watts);
  if (size >= kFullWatts) return kFastestMs;
  // by the logarithm of the power, so that a small flow and a large one are both told apart
  const double share = std::log(size / kStillWatts) / std::log(kFullWatts / kStillWatts);
  const double clamped = share < 0 ? 0 : share > 1 ? 1 : share;
  return static_cast<std::uint32_t>(kSlowestMs - clamped * (kSlowestMs - kFastestMs));
}

// `signed_watts`: more than zero goes forward. Without a fresh reading nothing moves.
inline Flow of(const Reading& signed_watts, bool fresh) {
  if (!fresh || !signed_watts || !std::isfinite(*signed_watts) || std::fabs(*signed_watts) <= kStillWatts) return {};
  return {*signed_watts > 0 ? Direction::kForward : Direction::kBackward, period_of(*signed_watts)};
}

// A battery by its own current: forward charges, backward discharges. The speed is in proportion to the current (a travel of `full_amps` takes the fastest time), within the two limits.
constexpr double kStillAmps = 0.5;
constexpr double kBankFullAmps = 50.0, kModuleFullAmps = 25.0;

inline Flow of_current(const Reading& amps, bool fresh, double full_amps) {
  if (!fresh || !amps || !std::isfinite(*amps) || std::fabs(*amps) <= kStillAmps) return {};
  const double period = kFastestMs * full_amps / std::fabs(*amps);
  const double slowest = 2.0 * kSlowestMs;
  return {*amps > 0 ? Direction::kForward : Direction::kBackward, static_cast<std::uint32_t>(period < kFastestMs ? kFastestMs : period > slowest ? slowest : period)};
}

// The sums are only believed while the server answers and at least one piece of equipment of that kind is not old.
inline bool inverters_fresh(const Snapshot& snapshot, Link link) {
  if (link != Link::kOnline) return false;
  for (const Inverter& inverter : snapshot.inverters)
    if (!inverter.stale) return true;
  return false;
}
inline bool batteries_fresh(const Snapshot& snapshot, Link link) {
  if (link != Link::kOnline) return false;
  for (const Battery& battery : snapshot.batteries)
    if (!battery.stale) return true;
  return false;
}

struct Plant {
  Flow panels;    // forward: the panels give power
  Flow home;      // forward: the house takes power
  Flow battery;   // forward: charging; backward: discharging
  bool live = false;                  // the server answers
  std::optional<double> grid_hz;      // of the same inverter
  std::optional<double> grid_volts;   // of the first inverter that is not old and says it
  Flow grid;                          // forward: taken from the grid; backward: fed into it. Only from the power the inverters MEASURE (totals.grid_w); never estimated
  std::optional<double> grid_w;       // that power, when measured
};

inline Plant plant_of(const Snapshot& snapshot, Link link) {
  Plant plant;
  plant.live = link == Link::kOnline;
  const bool inverters = inverters_fresh(snapshot, link);
  // production and consumption cannot be negative: a negative figure moves nothing
  const auto one_way = [](const Reading& watts, bool fresh) {
    const Flow flow = of(watts, fresh);
    return flow.direction == Direction::kForward ? flow : Flow{};
  };
  plant.panels = one_way(snapshot.totals.pv_w, inverters);
  plant.home = one_way(snapshot.totals.load_w, inverters);
  plant.battery = of(snapshot.totals.battery_w, batteries_fresh(snapshot, link));
  plant.grid = of(snapshot.totals.grid_w, inverters);
  plant.grid_w = inverters ? snapshot.totals.grid_w : std::nullopt;
  if (plant.live) {
    for (const Inverter& inverter : snapshot.inverters) {
      if (!inverter.stale && inverter.grid_v) {
        plant.grid_volts = inverter.grid_v;
        plant.grid_hz = inverter.grid_hz;
        break;
      }
    }
  }
  return plant;
}

inline bool grid_present(const Plant& plant) { return plant.grid_volts && *plant.grid_volts >= kGridPresentVolts; }

// Where mark `index` of `count` is along its line (0 to 1) at the time `now_ms`.
inline double phase(const Flow& flow, std::uint32_t now_ms, int index, int count) {
  if (!moving(flow) || flow.period_ms == 0 || count <= 0) return 0;
  double at = static_cast<double>(now_ms % flow.period_ms) / flow.period_ms + static_cast<double>(index) / count;
  at -= std::floor(at);
  return flow.direction == Direction::kForward ? at : 1.0 - at;
}

// The soft pulse of an alarm: full for half of the second, then down to `low` and back. Never faster than the blink it replaces.
inline std::uint8_t pulse(std::uint32_t now_ms, std::uint8_t low = 80) {
  const std::uint32_t at = now_ms % 1000;
  if (at < 500) return 255;
  const std::uint32_t from_middle = at > 750 ? at - 750 : 750 - at;   // 0 at 750 ms, 250 at the ends
  return static_cast<std::uint8_t>(low + (255 - low) * from_middle / 250);
}

}  // namespace armor::solarhmi::flow
