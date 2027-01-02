// ARMOR-NODE-SOLAR-HMI host tests - the reading link to the server, against the made-up installation: the list and each battery, cuts, refusals and answers that cannot be read.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "check.hpp"
#include "plant.hpp"
#include "screen_model.hpp"
#include "server_link.hpp"
#include "server_pin.hpp"

using namespace armor::solarhmi;

namespace {
struct FakeServer {
  std::map<std::string, HttpAnswer> answers;
  std::vector<std::string> asked;
  Transport transport() {
    return [this](const std::string& path) {
      asked.push_back(path);
      const auto found = answers.find(path);
      return found == answers.end() ? HttpAnswer{404, ""} : found->second;
    };
  }
};
}  // namespace

int main() {
  const std::string whole = sim::server_answer(sim::Scenario::kBmsFault);
  const std::string battery = device_path("solar-sim", "stack-1");

  FakeServer server;
  server.answers[kPanelSolarPath] = {200, whole};
  server.answers[battery] = {200, whole};
  ServerLink link(server.transport());
  CHECK(link.link(0) == Link::kNever);
  CHECK(link.poll(1000) == LinkResult::kOk);
  CHECK(server.asked.size() == 4 && server.asked[0] == kPanelSolarPath && server.asked[1] == battery && server.asked[3] == kPanelNoticesPath);   // then the inverter on its own, then the notices
  CHECK(!link.notices().known);   // this server has no route for them: not known, which is not "none"
  CHECK(link.link(1000) == Link::kOnline);
  CHECK(link.link(16000) == Link::kOnline);   // a turn with many batteries takes its time: not old yet
  CHECK(link.link(31000) == Link::kStale);
  CHECK(link.snapshot().batteries.size() == 1 && link.snapshot().inverters.size() == 1);
  CHECK(link.snapshot().batteries[0].stack.size() == 4 && !link.snapshot().batteries[0].stale);
  CHECK(link.snapshot().batteries[0].maker.name == "Pylontech" && !link.snapshot().batteries[0].maker.deduced);

  // a cut: what was read stays, and it grows old
  server.answers[kPanelSolarPath] = {0, ""};
  CHECK(link.poll(2000) == LinkResult::kNoServer);
  CHECK(link.snapshot().batteries.size() == 1);
  CHECK(link.link(40000) == Link::kStale);

  server.answers[kPanelSolarPath] = {401, ""};
  CHECK(link.poll(3000) == LinkResult::kSignIn);
  server.answers[kPanelSolarPath] = {403, ""};
  CHECK(link.poll(3000) == LinkResult::kNotAllowed);
  server.answers[kPanelSolarPath] = {500, ""};
  CHECK(link.poll(3000) == LinkResult::kRefused);
  server.answers[kPanelSolarPath] = {200, "{not json"};
  CHECK(link.poll(3000) == LinkResult::kBadAnswer);
  CHECK(link.link(3000) == Link::kOnline);   // still the answer of the first turn, not yet old

  // a battery whose own answer fails has no modules and counts as old: the figures of before are not kept as new
  server.answers[kPanelSolarPath] = {200, whole};
  server.answers[battery] = {500, ""};
  CHECK(link.poll(4000) == LinkResult::kOk);
  CHECK(link.snapshot().batteries[0].stack.empty() && link.snapshot().batteries[0].stale);
  CHECK(link.partial());   // half of the details did not arrive: told apart from a whole turn
  server.answers[battery] = {200, whole};
  server.answers[server.asked[2]] = {200, whole};
  CHECK(link.poll(4500) == LinkResult::kOk && !link.partial());
  server.answers[battery] = {500, ""};
  server.answers[battery] = {401, ""};
  CHECK(link.poll(5000) == LinkResult::kSignIn);

  // a battery the list says is in alarm stays listed as such when its own answer fails twice
  {
    FakeServer alarmed;
    alarmed.answers[kPanelSolarPath] = {200, "{\"devices\":[{\"node_id\":\"solar-sim\",\"device\":\"stack-1\",\"kind\":\"battery\",\"stale\":false,\"reading\":{\"alarm\":true}}],\"totals\":{}}"};
    alarmed.answers[battery] = {500, ""};
    ServerLink bad(alarmed.transport());
    CHECK(bad.poll(1000) == LinkResult::kOk && bad.snapshot().batteries.size() == 1 && bad.snapshot().batteries[0].alarm && bad.snapshot().batteries[0].stale);
    bool listed = false;
    for (const AlarmItem& item : alarms_of(bad.snapshot(), Thresholds{})) listed = listed || (item.level == Level::kAlarm && std::string(item.key) == "battery_alarm");
    CHECK(listed);
  }

  // one failed answer of a battery is asked again, and the second one is taken
  {
    FakeServer once;
    once.answers[kPanelSolarPath] = {200, whole};
    int calls = 0;
    ServerLink retry([&](const std::string& path) {
      if (path == battery && ++calls == 1) return HttpAnswer{500, ""};
      once.asked.push_back(path);
      return path == battery ? HttpAnswer{200, whole} : once.answers[path];
    });
    CHECK(retry.poll(1000) == LinkResult::kOk);
    CHECK(retry.snapshot().batteries[0].stack.size() == 4 && !retry.snapshot().batteries[0].stale);
    CHECK(calls == 2);
  }

  // an answer about another device is not taken for this one
  server.answers[battery] = {200, "{\"devices\":[{\"node_id\":\"other\",\"device\":\"stack-9\",\"kind\":\"battery\",\"stale\":false,\"reading\":{}}],\"totals\":{}}"};
  CHECK(link.poll(6000) == LinkResult::kOk);
  CHECK(link.snapshot().batteries[0].device == "stack-1" && link.snapshot().batteries[0].stale);

  // a name that is not one of the contract is never put in a path
  CHECK(safe_name("solar-sim") && !safe_name("../x") && !safe_name("a b") && !safe_name("") && !safe_name(std::string(65, 'a')));
  server.asked.clear();
  server.answers[kPanelSolarPath] = {200, "{\"devices\":[{\"node_id\":\"../admin\",\"device\":\"x\",\"kind\":\"battery\",\"stale\":false,\"reading\":{}}],\"totals\":{}}"};
  CHECK(link.poll(7000) == LinkResult::kOk);
  CHECK(server.asked.size() == 2);
  // the battery notices of the server are read after the equipment; they are never kept from an earlier turn, and never cost the equipment
  {
    FakeServer noted;
    noted.answers[kPanelSolarPath] = {200, whole};
    noted.answers[battery] = {200, whole};
    const std::string list = "{\"notices\":[{\"code\":\"solar_battery_low\",\"severity\":\"warning\",\"source\":{\"type\":\"solar\",\"id\":\"solar-sim/stack-1\"},\"quiet\":\"known\"}],\"count\":1,\"omitted\":0}";
    noted.answers[kPanelNoticesPath] = {200, list};
    ServerLink with(noted.transport());
    CHECK(with.poll(1000) == LinkResult::kOk);
    CHECK(with.notices().known && with.notices().list.size() == 1 && with.notices().list[0].quiet == NoticeQuiet::kKnown);
    CHECK(std::string(kPanelNoticesPath) == "/api/v1/panel/solar/notices");
    // an answer that cannot be read, or a server that does not have the route: the equipment is still read and the notices are not known (the old ones are not kept)
    noted.answers[kPanelNoticesPath] = {200, "{not json"};
    CHECK(with.poll(2000) == LinkResult::kOk && !with.notices().known && with.notices().list.empty());
    noted.answers[kPanelNoticesPath] = {200, list};
    CHECK(with.poll(3000) == LinkResult::kOk && with.notices().known);
    noted.answers[kPanelNoticesPath] = {403, ""};
    CHECK(with.poll(4000) == LinkResult::kOk && !with.notices().known);
    noted.answers[kPanelNoticesPath] = {200, list};
    CHECK(with.poll(5000) == LinkResult::kOk && with.notices().known);
    noted.answers[kPanelNoticesPath] = {0, ""};
    CHECK(with.poll(6000) == LinkResult::kOk && !with.notices().known);
    // a session that ended in the middle of a turn is a sign-in, as for the equipment
    noted.answers[kPanelNoticesPath] = {401, ""};
    CHECK(with.poll(7000) == LinkResult::kSignIn);
  }
  // how the screen trusts the server over HTTPS: the fingerprint is made the stored way, compared in full, and https is never accepted unchecked
  {
    namespace pin = armor::server_pin;
    const std::string hex = "00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff";
    CHECK(pin::normalize(hex) == hex);
    CHECK(pin::normalize("00:11:22:33:44:55:66:77:88:99:AA:BB:CC:DD:EE:FF:00:11:22:33:44:55:66:77:88:99:AA:BB:CC:DD:EE:FF") == hex);
    CHECK(pin::normalize("  00112233 44556677 8899AABB CCDDEEFF 00112233 44556677 8899AABB CCDDEEFF\n") == hex);
    CHECK(pin::normalize("").empty() && pin::normalize(hex.substr(0, 62)).empty() && pin::normalize(hex + "00").empty() && pin::normalize(std::string(64, 'g')).empty());
    CHECK(pin::is_valid(hex) && !pin::is_valid("ABCD") && !pin::is_valid(std::string(64, 'A')));
    std::uint8_t digest[32];
    for (int i = 0; i < 16; ++i) digest[i] = static_cast<std::uint8_t>(i * 0x11);
    for (int i = 16; i < 32; ++i) digest[i] = static_cast<std::uint8_t>((i - 16) * 0x11);
    CHECK(pin::to_hex(digest, 32) == hex && pin::matches(digest, hex));
    digest[31] ^= 1;
    CHECK(!pin::matches(digest, hex));                       // the last byte counts
    digest[31] ^= 1;
    digest[0] ^= 0x80;
    CHECK(!pin::matches(digest, hex));                       // so does the first
    digest[0] ^= 0x80;
    CHECK(!pin::matches(digest, "") && !pin::matches(digest, "00112233") && !pin::matches(nullptr, hex));   // nothing stored, a short text and no digest never match
    using pin::Trust;
    CHECK(pin::trust_for(false, "", "") == Trust::kNone && pin::trust_for(false, hex, "") == Trust::kNone);
    CHECK(pin::trust_for(true, hex, "") == Trust::kFingerprint && pin::trust_for(true, hex, "-----BEGIN CERTIFICATE-----") == Trust::kFingerprint);
    CHECK(pin::trust_for(true, "", "-----BEGIN CERTIFICATE-----") == Trust::kChain && pin::trust_for(true, "", "") == Trust::kAuthorities);
    CHECK(pin::verifies(Trust::kFingerprint) && pin::verifies(Trust::kChain) && pin::verifies(Trust::kAuthorities) && !pin::verifies(Trust::kNone));
    // the scope puts the context back to the safe state on the way out, so the "only read it" mode is never left on
    pin::PinContext context;
    {
      pin::PinContext::Scope scope(context, hex, true);
      CHECK(context.want == hex && context.capture && scope.seen().empty());
      context.seen = hex;
      CHECK(scope.seen() == hex);
    }
    CHECK(context.want.empty() && !context.capture && context.seen.empty());
  }
  FINISH("test_server_link");
}
