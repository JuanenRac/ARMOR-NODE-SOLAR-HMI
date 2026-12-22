// ARMOR-NODE-SOLAR-HMI host tests - which networks may use the web panel (core/admin_sources.hpp): the reading of an address and of a list, the default of the house, the limits of every
// private range, the cases that must be refused and the rule that a list that cannot be read never lets the Internet in.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <cstdint>
#include <string>
#include <vector>

#include "admin_sources.hpp"
#include "check.hpp"

using namespace armor::adminsrc;

namespace {

std::uint32_t ip(const char* text) {
  std::uint32_t value = 0;
  const bool ok = parse_address(text, value);
  CHECK(ok);
  return value;
}

}  // namespace

int main() {
  {   // an address: four numbers from 0 to 255 with no leading zero, and nothing else
    std::uint32_t value = 7;
    CHECK(parse_address("0.0.0.0", value) && value == 0);
    CHECK(parse_address("255.255.255.255", value) && value == 0xFFFFFFFFu);
    CHECK(parse_address("192.168.0.50", value) && value == 0xC0A80032u);
    for (const char* bad : {"", ".", "1.2.3", "1.2.3.4.5", "1.2.3.", ".1.2.3", "1..2.3", "256.1.1.1", "1.2.3.256", "1000.1.1.1", "010.1.1.1", "1.2.3.04", "00.1.1.1", "1.2.3.4 ", " 1.2.3.4", "1.2.3.4/24", "a.b.c.d", "1.2.3.-4", "1,2,3,4"}) {
      value = 7;
      CHECK(!parse_address(bad, value));
      CHECK(value == 7);   // a refused address leaves the answer as it was
    }
  }
  {   // an entry: an address or an address and a prefix; the base is cut to the prefix
    Network net;
    CHECK(parse_entry("203.0.113.9", net) && net.base == ip("203.0.113.9") && net.mask == 0xFFFFFFFFu);
    CHECK(parse_entry("  192.168.0.7/24  ", net) && net.base == ip("192.168.0.0") && net.mask == 0xFFFFFF00u);
    CHECK(parse_entry("10.1.2.3/8", net) && net.base == ip("10.0.0.0") && net.mask == 0xFF000000u);
    CHECK(parse_entry("1.2.3.4/0", net) && net.base == 0 && net.mask == 0);
    CHECK(parse_entry("1.2.3.4/32", net) && net.base == ip("1.2.3.4") && net.mask == 0xFFFFFFFFu);
    CHECK(parse_entry("1.2.3.5/31", net) && net.base == ip("1.2.3.4") && net.mask == 0xFFFFFFFEu);
    for (const char* bad : {"", "   ", "/24", "1.2.3.4/", "1.2.3.4/33", "1.2.3.4/100", "1.2.3.4/-1", "1.2.3.4/2a", "1.2.3.4/ 8", "1.2.3.4 /8", "1.2.3.4//8", "1.2.3/24", "x/8"}) CHECK(!parse_entry(bad, net));
  }
  {   // a list: empty (or blank) is valid and means the defaults, eight entries at most, no empty entry, no more than 120 characters
    std::vector<Network> list;
    CHECK(parse_list("", list) && list.empty());
    CHECK(parse_list("     ", list) && list.empty());
    CHECK(parse_list("10.0.0.0/8", list) && list.size() == 1);
    CHECK(parse_list(" 10.0.0.0/8 , 192.168.0.1 ,172.16.0.0/12", list) && list.size() == 3 && list[1].mask == 0xFFFFFFFFu);
    CHECK(parse_list("1.1.1.1,1.1.1.2,1.1.1.3,1.1.1.4,1.1.1.5,1.1.1.6,1.1.1.7,1.1.1.8", list) && list.size() == kMaxEntries);
    CHECK(!parse_list("1.1.1.1,1.1.1.2,1.1.1.3,1.1.1.4,1.1.1.5,1.1.1.6,1.1.1.7,1.1.1.8,1.1.1.9", list));
    CHECK(!parse_list("10.0.0.0/8,", list));
    CHECK(!parse_list(",10.0.0.0/8", list));
    CHECK(!parse_list("10.0.0.0/8,,192.168.0.1", list));
    CHECK(!parse_list("10.0.0.0/8, bad", list));
    CHECK(!parse_list(std::string(kMaxText + 1, '1'), list));
    CHECK(!parse_list("10.0.0.0/8,\t192.168.0.1", list));   // only spaces are blanks
    CHECK(list.size() <= kMaxEntries);
    CHECK(valid_list("") && valid_list("10.0.0.0/8") && !valid_list("10.0.0.0/8,,"));
    // exactly the longest text is read; the first character over is refused
    CHECK(valid_list("10.0.0.0/8" + std::string(kMaxText - 10, ' ')));
    CHECK(!valid_list("10.0.0.0/8" + std::string(kMaxText - 9, ' ')));
    CHECK(valid_list(std::string(kMaxText, ' ')));
    CHECK(!valid_list(std::string(kMaxText + 1, ' ')));
  }
  {   // the default: the private ranges of a house, edge by edge
    for (const char* house : {"10.0.0.0", "10.255.255.255", "172.16.0.0", "172.31.255.255", "192.168.0.0", "192.168.255.255", "169.254.0.0", "169.254.255.255", "127.0.0.0", "127.255.255.255", "100.64.0.0", "100.127.255.255"}) {
      CHECK(is_private(ip(house)));
      CHECK(allowed(ip(house), ""));
    }
    for (const char* outside : {"9.255.255.255", "11.0.0.0", "172.15.255.255", "172.32.0.0", "192.167.255.255", "192.169.0.0", "169.253.255.255", "169.255.0.0", "126.255.255.255", "128.0.0.0", "100.63.255.255", "100.128.0.0", "8.8.8.8", "255.255.255.255"}) {
      CHECK(!is_private(ip(outside)));
      CHECK(!allowed(ip(outside), ""));
    }
    CHECK(!allowed(0, ""));            // an address the node could not read is never allowed
    CHECK(!is_private(0));
    CHECK(!allowed(0, "0.0.0.0/0"));   // not even by a list that names everybody
    CHECK(!allowed(0, "10.0.0.0/8"));
    CHECK(allowed(ip("192.168.0.50"), "   "));   // a blank list is the default
  }
  {   // a list replaces the default: only what it names
    CHECK(allowed(ip("203.0.113.9"), "203.0.113.9") && !allowed(ip("203.0.113.8"), "203.0.113.9") && !allowed(ip("203.0.113.10"), "203.0.113.9"));
    CHECK(!allowed(ip("192.168.0.50"), "203.0.113.9"));   // naming an outside address does not keep the house
    CHECK(allowed(ip("192.168.1.77"), "192.168.1.0/24, 10.66.0.0/24") && !allowed(ip("192.168.2.77"), "192.168.1.0/24, 10.66.0.0/24"));
    CHECK(allowed(ip("10.66.0.2"), "192.168.1.0/24,10.66.0.0/24"));
    CHECK(allowed(ip("192.168.1.77"), "192.168.1.5/24"));                                 // the base is cut to the prefix
    CHECK(allowed(ip("192.168.1.255"), "192.168.1.0/24") && !allowed(ip("192.168.2.0"), "192.168.1.0/24"));   // both ends of a /24
    CHECK(allowed(ip("1.2.3.4"), "1.2.3.4/31") && allowed(ip("1.2.3.5"), "1.2.3.4/31") && !allowed(ip("1.2.3.6"), "1.2.3.4/31"));
    CHECK(allowed(ip("1.2.3.4"), "0.0.0.0/0") && allowed(ip("255.255.255.254"), "0.0.0.0/0"));   // everybody, if the owner asks for it
    CHECK(allowed(ip("8.8.8.8"), "10.0.0.0/8, 8.8.8.8"));   // the last of the list counts too
  }
  {   // a list that cannot be read falls back to the house, never to everybody
    for (const char* bad : {"garbage", "192.168.0", "192.168.0.256", "192.168.0.1/33", "192.168.0.1/", "10.0.0.1 /8", "10.0.0.0/8,,10.1.0.0/16", ",", "10.0.0.0/8,"}) {
      CHECK(!valid_list(bad));
      CHECK(allowed(ip("192.168.0.50"), bad));
      CHECK(!allowed(ip("8.8.8.8"), bad));
      CHECK(!allowed(ip("203.0.113.9"), bad));
    }
    // nine entries naming an outside address: refused as a whole, so that address is not let in
    CHECK(!allowed(ip("203.0.113.9"), "203.0.113.1,203.0.113.2,203.0.113.3,203.0.113.4,203.0.113.5,203.0.113.6,203.0.113.7,203.0.113.8,203.0.113.9"));
  }
  FINISH("test_admin_sources");
}
