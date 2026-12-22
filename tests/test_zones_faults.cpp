// ARMOR-NODE-SOLAR-HMI host tests - limits and failures of two small tables: the time zones of the setup page and the fault bits of a DALY battery management system.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <cstdint>
#include <cstring>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "../core/bms_fault_names.hpp"
#include "../core/time_zones.hpp"
#include "check.hpp"

using namespace armor::solarhmi;
namespace faults = armor::solar::bms_faults;

static void test_zone_table_is_sound() {
  std::set<std::string> ids, labels;
  for (const tz::Zone& zone : tz::kZones) {
    CHECK(!zone.id.empty() && !zone.label.empty() && !zone.posix.empty());
    CHECK(zone.id.size() < 32);                                       // it is kept in flash as a short text
    CHECK(zone.posix.find_first_of("0123456789") != std::string_view::npos);   // a rule with no offset would run on UTC without saying so
    CHECK(zone.id.find(' ') == std::string_view::npos);
    ids.insert(std::string(zone.id));
    labels.insert(std::string(zone.label));
  }
  CHECK(ids.size() == tz::kZones.size());                              // no id twice: find() would hide the second
  CHECK(labels.size() == tz::kZones.size());                           // no label twice: the page could not tell them apart
}

static void test_zone_summer_time_rules() {
  for (const tz::Zone& zone : tz::kZones) {
    const bool has_change = zone.posix.find(",M") != std::string_view::npos;
    if (has_change) {
      // a change to summer time has both ends: the start and the end of the period
      const std::size_t first = zone.posix.find(",M");
      CHECK(zone.posix.find(",M", first + 1) != std::string_view::npos);
    }
  }
  CHECK(tz::find("Europe/Madrid").posix == "CET-1CEST,M3.5.0,M10.5.0/3");
  CHECK(tz::find("UTC").posix == "UTC0");
  CHECK(tz::find("Asia/Kolkata").posix == "IST-5:30");                 // a zone that is not a whole hour
  CHECK(tz::find("Australia/Sydney").posix.find("AEDT") != std::string_view::npos);   // the southern summer: the start is in October, after the end in April
  CHECK(tz::find("Asia/Tokyo").posix.find(",M") == std::string_view::npos);   // no summer time
}

static void test_zone_lookup_failures() {
  const tz::Zone& fallback = tz::find(tz::kDefaultZone);
  CHECK(fallback.id == "Europe/Madrid");
  CHECK(tz::known(tz::kDefaultZone));
  CHECK(!tz::known(""));
  CHECK(!tz::known("europe/madrid"));                                  // case matters
  CHECK(!tz::known("Europe/Madrid "));                                 // a trailing space is another text
  CHECK(!tz::known("Europe/Mad"));                                     // a prefix is not the zone
  CHECK(!tz::known("Europe/Madrid/Extra"));
  CHECK(!tz::known(std::string_view("Europe/Madrid\0x", 15)));         // an embedded NUL does not match by its first part
  CHECK(&tz::find("") == &fallback);
  CHECK(&tz::find("Mars/Olympus") == &fallback);
  CHECK(&tz::find("Europe/Madrid ") == &fallback);
  CHECK(&tz::find(std::string_view("UTC\0", 4)) == &fallback);
  CHECK(&tz::find(std::string_view(std::string(500, 'x'))) == &fallback);
  for (const tz::Zone& zone : tz::kZones) {
    CHECK(tz::known(zone.id));
    CHECK(&tz::find(zone.id) == &zone);                                // every id finds itself, not the default
  }
}

struct Seen {
  std::vector<std::string> warnings, protections;
};

static Seen read_daly(const std::uint8_t (&bytes)[7]) {
  Seen seen;
  faults::daly(bytes, [&](const char* name) { seen.warnings.emplace_back(name); }, [&](const char* name) { seen.protections.emplace_back(name); });
  return seen;
}

static void test_fault_tables_are_sound() {
  CHECK(sizeof(faults::kDalyLevels) / sizeof(faults::kDalyLevels[0]) == 14u);
  CHECK(sizeof(faults::kDalySingles) / sizeof(faults::kDalySingles[0]) == 20u);
  std::set<std::string> names;
  std::set<int> bits;
  for (const faults::DalyLevel& level : faults::kDalyLevels) {
    CHECK(level.byte < 4);                                             // the first four bytes are pairs
    CHECK(level.bit % 2 == 0 && level.bit <= 6);                       // level one at an even bit, level two just above it
    CHECK(std::strlen(level.warning) > 0 && std::strlen(level.warning) <= 16);
    CHECK(std::strlen(level.protection) > 0 && std::strlen(level.protection) <= 16);
    names.insert(level.warning);
    names.insert(level.protection);
    bits.insert(level.byte * 8 + level.bit);
    bits.insert(level.byte * 8 + level.bit + 1);
  }
  for (const faults::DalySingle& single : faults::kDalySingles) {
    CHECK(single.byte >= 4 && single.byte < 7);                        // the next three bytes are single faults
    CHECK(single.bit < 8);
    CHECK(std::strlen(single.name) > 0 && std::strlen(single.name) <= 16);
    names.insert(single.name);
    bits.insert(single.byte * 8 + single.bit);
  }
  CHECK(names.size() == 14u * 2u + 20u);                               // no name twice: two bits would look like one fault
  CHECK(bits.size() == 14u * 2u + 20u);                                // no bit twice
}

static void test_no_bits_no_faults() {
  const std::uint8_t none[7] = {0, 0, 0, 0, 0, 0, 0};
  const Seen seen = read_daly(none);
  CHECK(seen.warnings.empty() && seen.protections.empty());
}

static void test_every_pair_says_one_level() {
  for (const faults::DalyLevel& level : faults::kDalyLevels) {
    std::uint8_t only_one[7] = {0, 0, 0, 0, 0, 0, 0};
    only_one[level.byte] = static_cast<std::uint8_t>(1u << level.bit);
    Seen seen = read_daly(only_one);
    CHECK(seen.warnings.size() == 1u && seen.protections.empty());
    CHECK(seen.warnings.size() == 1u && seen.warnings[0] == level.warning);

    std::uint8_t only_two[7] = {0, 0, 0, 0, 0, 0, 0};
    only_two[level.byte] = static_cast<std::uint8_t>(1u << (level.bit + 1));
    seen = read_daly(only_two);
    CHECK(seen.warnings.empty() && seen.protections.size() == 1u);
    CHECK(seen.protections.size() == 1u && seen.protections[0] == level.protection);

    std::uint8_t both[7] = {0, 0, 0, 0, 0, 0, 0};
    both[level.byte] = static_cast<std::uint8_t>(3u << level.bit);
    seen = read_daly(both);                                            // level two wins: the protection is told, the warning is not
    CHECK(seen.warnings.empty() && seen.protections.size() == 1u);
    CHECK(seen.protections.size() == 1u && seen.protections[0] == level.protection);
  }
}

static void test_every_single_fault_is_a_protection() {
  for (const faults::DalySingle& single : faults::kDalySingles) {
    std::uint8_t one[7] = {0, 0, 0, 0, 0, 0, 0};
    one[single.byte] = static_cast<std::uint8_t>(1u << single.bit);
    const Seen seen = read_daly(one);
    CHECK(seen.warnings.empty() && seen.protections.size() == 1u);
    CHECK(seen.protections.size() == 1u && seen.protections[0] == single.name);
  }
}

static void test_unassigned_bits_say_nothing() {
  // bits 4 to 7 of the last byte of the frame have no fault
  const std::uint8_t spare[7] = {0, 0, 0, 0, 0, 0, 0xF0};
  const Seen seen = read_daly(spare);
  CHECK(seen.warnings.empty() && seen.protections.empty());
}

static void test_a_frame_of_all_ones() {
  const std::uint8_t all[7] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
  const Seen seen = read_daly(all);
  CHECK(seen.warnings.empty());                                        // every pair has its level two set
  CHECK(seen.protections.size() == 14u + 20u);
  std::set<std::string> distinct(seen.protections.begin(), seen.protections.end());
  CHECK(distinct.size() == seen.protections.size());                   // each told once
}

static void test_the_order_follows_the_tables() {
  const std::uint8_t two[7] = {0x01, 0, 0, 0, 0x01, 0, 0};
  const Seen seen = read_daly(two);
  CHECK(seen.warnings.size() == 1u && seen.warnings[0] == "CellVoltHigh");
  CHECK(seen.protections.size() == 1u && seen.protections[0] == "ChgMosOverTemp");
}

int main() {
  test_zone_table_is_sound();
  test_zone_summer_time_rules();
  test_zone_lookup_failures();
  test_fault_tables_are_sound();
  test_no_bits_no_faults();
  test_every_pair_says_one_level();
  test_every_single_fault_is_a_protection();
  test_unassigned_bits_say_nothing();
  test_a_frame_of_all_ones();
  test_the_order_follows_the_tables();
  FINISH("test_zones_faults");
}
