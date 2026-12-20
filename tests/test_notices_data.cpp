// ARMOR-NODE-SOLAR-HMI host tests - the battery notices of the server: reading the answer, what is left out, the counting of what calls for a look, and the words in the eight languages.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <string>

#include "check.hpp"
#include "notices_data.hpp"

using namespace armor::solarhmi;

int main() {
  const std::string answer =
      "{\"notices\":["
      "{\"id\":\"alm-1\",\"code\":\"solar_battery_fault\",\"severity\":\"critical\",\"source\":{\"type\":\"solar\",\"id\":\"solar-1/bank1\"},\"raised_at\":\"2030-01-01T00:00:00.000Z\",\"acknowledged\":false,\"quiet\":\"new\"},"
      "{\"id\":\"alm-2\",\"code\":\"solar_battery_hot\",\"severity\":\"high\",\"level\":7,\"source\":{\"type\":\"solar\",\"id\":\"solar-1/bank1\"},\"module\":3,\"raised_at\":\"2030-01-01T00:00:00.000Z\",\"acknowledged\":true,\"quiet\":\"silenced\"},"
      "{\"id\":\"alm-3\",\"code\":\"solar_battery_low\",\"severity\":\"warning\",\"source\":{\"type\":\"solar\",\"id\":\"solar-1/bank2\"},\"raised_at\":\"2030-01-01T00:00:00.000Z\",\"acknowledged\":false,\"quiet\":\"known\"},"
      "{\"id\":\"alm-4\",\"code\":\"some_new_code\",\"severity\":\"warning\",\"source\":{\"type\":\"solar\",\"id\":\"solar-1/bank2\"},\"module\":99,\"raised_at\":\"2030-01-01T00:00:00.000Z\",\"acknowledged\":false}"
      "],\"count\":6,\"omitted\":2}";

  Notices read;
  CHECK(read_notices(answer, read) == NoticesError::kNone);
  CHECK(read.known && read.list.size() == 4 && read.count == 6 && read.omitted == 2 && read.skipped == 0);
  CHECK(read.list[0].code == "solar_battery_fault" && read.list[0].quiet == NoticeQuiet::kNew && !read.list[0].acknowledged && read.list[0].module == 0);
  CHECK(read.list[0].equipment == "solar-1/bank1");
  CHECK(read.list[1].quiet == NoticeQuiet::kSilenced && read.list[1].acknowledged && read.list[1].module == 3);
  CHECK(read.list[2].quiet == NoticeQuiet::kKnown);
  CHECK(read.list[3].quiet == NoticeQuiet::kNew && read.list[3].module == 0);   // no mark: told as any alarm; a module outside 1 to 32 is not kept

  // only the new ones that nobody acknowledged call for a look
  CHECK(notices_new(read) == 2);

  // an empty list is an answer: "no notices", which is not the same as not knowing
  Notices none;
  CHECK(read_notices("{\"notices\":[],\"count\":0,\"omitted\":0}", none) == NoticesError::kNone);
  CHECK(none.known && none.list.empty() && none.count == 0 && notices_new(none) == 0);
  CHECK(!Notices{}.known);

  // answers that cannot be read leave nothing behind
  Notices bad;
  CHECK(read_notices("{not json", bad) == NoticesError::kNotJson && !bad.known && bad.list.empty());
  CHECK(read_notices("[]", bad) == NoticesError::kShape && !bad.known);
  CHECK(read_notices("{\"count\":1}", bad) == NoticesError::kShape && !bad.known);
  CHECK(read_notices("{\"notices\":{}}", bad) == NoticesError::kShape);
  CHECK(read_notices(std::string(70000, ' '), bad) == NoticesError::kTooBig);

  // an entry without a code or a source, or not an object, is skipped and counted; the count never falls below what is listed
  Notices some;
  CHECK(read_notices("{\"notices\":[5,{\"code\":\"x\"},{\"source\":{\"id\":\"a/b\"}},{\"code\":\"solar_battery_low\",\"source\":{\"id\":\"a/b\"}}],\"count\":0}", some) == NoticesError::kNone);
  CHECK(some.list.size() == 1 && some.skipped == 3 && some.count == 1);
  // a control character in a text is refused
  Notices control;
  CHECK(read_notices("{\"notices\":[{\"code\":\"solar_battery_low\",\"source\":{\"id\":\"a\\u0001b\"}}]}", control) == NoticesError::kNone);
  CHECK(control.list.empty() && control.skipped == 1);

  // more than the screen takes: the rest is counted as skipped, never read
  std::string many = "{\"notices\":[";
  for (int i = 0; i < 40; ++i) many += std::string(i == 0 ? "" : ",") + "{\"code\":\"solar_battery_low\",\"source\":{\"id\":\"a/b\"}}";
  many += "],\"count\":40}";
  Notices big;
  CHECK(read_notices(many, big) == NoticesError::kNone);
  CHECK(big.list.size() == kMaxNotices && big.skipped == 8 && big.count == 40);

  // a silenced battery still calls for attention when its electronics fail
  Notice fault, low;
  fault.code = "solar_battery_fault";
  low.code = "solar_battery_low";
  fault.quiet = low.quiet = NoticeQuiet::kSilenced;
  CHECK(notice_loud(fault) && !notice_loud(low) && notice_mark(fault, "en") == "New" && notice_mark(low, "en") == "Silenced");
  fault.acknowledged = true;
  CHECK(!notice_loud(fault));

  // the words: every code the server raises has its own text, the others are told as a battery notice, and none of the texts is empty in any of the eight languages
  const char* codes[] = {"solar_battery_alarm", "solar_battery_low", "solar_cells_unbalanced", "solar_battery_hot", "solar_battery_cold", "solar_battery_overvoltage",
                         "solar_cell_soh_abnormal", "solar_module_overcurrent", "solar_counter_rose", "solar_battery_worn", "solar_battery_fault", "solar_cells_balancing_long"};
  for (const char* code : codes) {
    CHECK(std::string(notice_key(code)) != "nc_other");
    CHECK(text::known_key(notice_key(code)));
  }
  CHECK(std::string(notice_key("something_else")) == "nc_other");
  for (const std::string_view language : text::kLanguages) {
    for (const char* code : codes) CHECK(!text::word(notice_key(code), language).empty());
    for (const char* key : {"notices_title", "notices_more", "notices_none", "notice_new", "notice_known", "notice_silenced", "nc_other"}) {
      CHECK(text::known_key(key));
      CHECK(!text::word(key, language).empty());
    }
  }

  // what a line says
  CHECK(notice_where(read.list[1], "en") == "bank1 \xC2\xB7 Battery 3");
  CHECK(notice_where(read.list[0], "en") == "bank1");
  CHECK(notice_what(read.list[0], "en") == "Battery electronics fault (BMS)");
  CHECK(notice_what(read.list[3], "es") == "Aviso de bater\xC3\xAD" "a");
  CHECK(notice_mark(read.list[0], "en") == "New" && notice_mark(read.list[1], "en") == "Silenced" && notice_mark(read.list[2], "de") == "Bekannt");
  CHECK(notices_title(read, "en") == "Battery notices from the server: 6 \xC2\xB7 2 not shown");
  CHECK(notices_title(none, "en") == "Battery notices from the server: 0");
  FINISH("test_notices_data");
}
