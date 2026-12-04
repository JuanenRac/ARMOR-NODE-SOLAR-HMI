// ARMOR-NODE-SOLAR-HMI host tests - which application slot may be started by hand: never one that is not proved.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#include <string>

#include "../core/panel_console.hpp"
#include "../core/slot_trust.hpp"
#include "../core/web_api.hpp"
#include "check.hpp"

using namespace armor::solarhmi;

int main() {
  const std::string project = "armor_solar_hmi", board = "jc1060-rev3-newpanel", hash(64, 'a'), other(64, 'b');
  slots::Image image{true, project, "0.1.1", hash};
  slots::Record record;
  CHECK(slots::refusal(slots::Image{}, record, board, project) == "slot_empty");
  CHECK(slots::refusal(slots::Image{true, "something_else", "0.1.1", hash}, record, board, project) == "other_program");
  CHECK(slots::refusal(slots::Image{true, project, "0.1.1", ""}, record, board, project) == "image_invalid");
  // no record, a signature that is not one, a signature of zeros: not proved
  CHECK(slots::refusal(image, record, board, project) == "not_verified");
  record = {hash, "nonsense", false};
  CHECK(slots::refusal(image, record, board, project) == "not_verified");
  record = {hash, std::string(128, '0'), false};
  CHECK(slots::refusal(image, record, board, project) == "not_verified");
  // these bytes ran and were confirmed; other bytes under the same record did not
  record = {hash, "", true};
  CHECK(slots::refusal(image, record, board, project).empty());
  image.hash = other;
  CHECK(slots::refusal(image, record, board, project) == "not_verified");
  image.hash = hash;
  // the record goes through its text; a text that cannot be read proves nothing
  const slots::Record read = slots::read_record(slots::record_json({hash, "abc", true}));
  CHECK(read.sha256 == hash && read.signature == "abc" && read.ran);
  CHECK(!slots::read_record("garbage").ran && slots::read_record("{}").sha256.empty());
  // confirming keeps the signature of the same image only
  CHECK(slots::confirmed({hash, "abc", false}, hash).signature == "abc");
  CHECK(slots::confirmed({hash, "abc", false}, other).signature.empty() && slots::confirmed({hash, "abc", false}, other).ran);

  // the console and the web know the orders
  PanelConfig config;
  CHECK(console_line("slots", config).action == ConsoleAction::kSlots);
  CHECK(console_line("slot copy", config).action == ConsoleAction::kSlotCopy);
  CHECK(console_line("slot switch", config).action == ConsoleAction::kSlotSwitch);
  CHECK(console_line("slot erase", config).action == ConsoleAction::kNone);
  CHECK(web::route_of("/api/v1/slots/switch") == web::Route::kSlotSwitch);
  CHECK(web::route_of("/api/v1/slots/copy") == web::Route::kSlotCopy);

  FINISH("test_slot_trust");
}
