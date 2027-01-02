// ARMOR-NODE-SOLAR-HMI screen simulator - draws the real screen (main/ui.cpp, LVGL 9, 1024x600) on a computer and writes one picture per language and scene as a PPM file.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
//   solar_screens OUTPUT_DIR [language ...]       writes OUTPUT_DIR/<language>_<scene>.ppm (all eight languages when none is named)
//
// Evidence: simulator. The pictures show what the code draws with a made-up installation; nothing here has run on a screen. The server's answer is the text of simulator/plant.hpp,
// read by the same reader as the firmware (core/solar_data.hpp), so a field the reader loses is missing in the picture too.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

#include "demo_plant.hpp"
#include "diag_ui.hpp"
#include "lvgl.h"
#include "battery_code.hpp"
#include "plant.hpp"
#include "scan_model.hpp"
#include "scan_ui.hpp"
#include "service_ui.hpp"
#include "screen_text.hpp"
#include "tester_sim.hpp"
#include "tester_ui.hpp"
#include "ui.hpp"

namespace {
using namespace armor::solarhmi;

constexpr int kWidth = 1024, kHeight = 600;
std::uint16_t g_buffer[kWidth * kHeight];   // what LVGL draws into
std::uint16_t g_frame[kWidth * kHeight];    // the last full picture
std::uint32_t g_tick_ms = 0;
ui::State g_state;
int g_failures = 0;

std::uint32_t tick_cb() { return g_tick_ms; }

void flush_cb(lv_display_t* display, const lv_area_t*, std::uint8_t* pixels) {
  std::memcpy(g_frame, pixels, sizeof g_frame);
  lv_display_flush_ready(display);
}

void advance(int ms) {
  for (int spent = 0; spent < ms; spent += 10) {
    g_tick_ms += 10;
    lv_timer_handler();
  }
}

void load(sim::Scenario scenario) {
  if (read_snapshot(sim::server_answer(scenario), g_state.snapshot) != ReadError::kNone) {
    std::fprintf(stderr, "the simulator's answer could not be read\n");
    ++g_failures;
  }
  ++g_state.generation;
}

// The history the server would give the charts page for the stack of the made-up installation (the text of simulator/plant.hpp, read by the reader of the firmware).
History g_sim_history;
std::uint32_t g_sim_history_generation = 0;

void load_history(sim::Scenario scenario, int minutes) {
  if (read_history(sim::history_answer(scenario, minutes), g_sim_history) != HistoryError::kNone) {
    std::fprintf(stderr, "the simulator's history could not be read\n");
    ++g_failures;
  }
  g_sim_history.minutes = minutes;
  ++g_sim_history_generation;
}

// The same for the cells of one battery of the stack (the page of the cell charts).
CellHistory g_sim_cells;
std::uint32_t g_sim_cells_generation = 0;

void load_cells(sim::Scenario scenario, int module, int minutes) {
  if (read_cell_history(sim::cell_history_answer(scenario, module, minutes), g_sim_cells) != CellHistoryError::kNone) {
    std::fprintf(stderr, "the simulator's history of the cells could not be read\n");
    ++g_failures;
  }
  g_sim_cells.minutes = minutes;
  ++g_sim_cells_generation;
}

// The same for the energy the server counted (the energy page): the made-up answer of the demonstration, read the way the link reads a server's.
EnergyHistory g_sim_energy;
std::uint32_t g_sim_energy_generation = 0;

void load_energy(int view) {
  if (read_energy(demo::energy_answer(static_cast<std::size_t>(view)), g_sim_energy) != EnergyError::kNone) {
    std::fprintf(stderr, "the simulator's energy could not be read\n");
    ++g_failures;
  }
  g_sim_energy.range = view;
  ++g_sim_energy_generation;
}

void save(const std::string& directory, const std::string& language, const char* scene) {
  // at the start of the lit half of a blink, so that the picture is taken with the marks of an alarm lit
  advance(100);
  while (lit(Level::kAlarm, static_cast<std::int64_t>(g_tick_ms))) advance(10);
  while (!lit(Level::kAlarm, static_cast<std::int64_t>(g_tick_ms))) advance(10);
  advance(150);
  lv_obj_invalidate(lv_screen_active());
  lv_refr_now(nullptr);
  const std::string path = directory + "/" + language + "_" + scene + ".ppm";
  std::FILE* file = std::fopen(path.c_str(), "wb");
  if (file == nullptr) {
    std::fprintf(stderr, "cannot write %s\n", path.c_str());
    ++g_failures;
    return;
  }
  std::fprintf(file, "P6\n%d %d\n255\n", kWidth, kHeight);
  std::vector<std::uint8_t> row(kWidth * 3);
  for (int y = 0; y < kHeight; ++y) {
    for (int x = 0; x < kWidth; ++x) {
      const std::uint16_t p = g_frame[y * kWidth + x];
      row[x * 3 + 0] = static_cast<std::uint8_t>(((p >> 11) & 0x1F) * 255 / 31);
      row[x * 3 + 1] = static_cast<std::uint8_t>(((p >> 5) & 0x3F) * 255 / 63);
      row[x * 3 + 2] = static_cast<std::uint8_t>((p & 0x1F) * 255 / 31);
    }
    std::fwrite(row.data(), 1, row.size(), file);
  }
  std::fclose(file);
}

// What a page of the settings must keep: every word whole (a label cut with dots is a word that did not fit), every object inside the object it belongs to (a page that
// scrolls may be longer than the glass, never wider) and no two objects of one card over each other. Returns how many faults it found, each printed with where it is.
// The empty label a button keeps for its words when it has none, as a cell does: nothing is drawn of it.
bool empty_label(lv_obj_t* object) { return lv_obj_check_type(object, &lv_label_class) && lv_label_get_text(object)[0] == '\0'; }

bool inside(const lv_area_t& outer, const lv_area_t& inner, bool scrolls) {
  return inner.x1 >= outer.x1 && inner.x2 <= outer.x2 && (scrolls || (inner.y1 >= outer.y1 && inner.y2 <= outer.y2));
}

std::string what_is(lv_obj_t* object) {
  if (lv_obj_check_type(object, &lv_label_class)) return std::string("label \"") + lv_label_get_text(object) + "\"";
  if (lv_obj_check_type(object, &lv_dropdown_class)) return "list";
  return "object " + std::to_string(lv_obj_get_width(object)) + "x" + std::to_string(lv_obj_get_height(object));
}

int fit_faults(lv_obj_t* parent, const std::string& where) {
  int faults = 0;
  lv_area_t outer;
  lv_obj_get_coords(parent, &outer);
  const bool scrolls = lv_obj_has_flag(parent, LV_OBJ_FLAG_SCROLLABLE);
  const std::uint32_t count = lv_obj_get_child_count(parent);
  for (std::uint32_t i = 0; i < count; ++i) {
    lv_obj_t* child = lv_obj_get_child(parent, static_cast<std::int32_t>(i));
    if (lv_obj_has_flag(child, LV_OBJ_FLAG_HIDDEN) || lv_obj_get_width(child) <= 1 || empty_label(child)) continue;   // a spacer under the last line
    lv_area_t area;
    lv_obj_get_coords(child, &area);
    if (!inside(outer, area, scrolls)) {
      std::fprintf(stderr, "%s: %s goes out of its card\n", where.c_str(), what_is(child).c_str());
      ++faults;
    }
    if (lv_obj_check_type(child, &lv_label_class) && lv_label_get_long_mode(child) == LV_LABEL_LONG_MODE_DOTS) {
      // a label cut with dots holds the dots in its text: clipped for a moment it holds its whole text again
      lv_label_set_long_mode(child, LV_LABEL_LONG_MODE_CLIP);
      lv_point_t size;
      const lv_font_t* font = lv_obj_get_style_text_font(child, LV_PART_MAIN);
      lv_text_get_size(&size, lv_label_get_text(child), font, lv_obj_get_style_text_letter_space(child, LV_PART_MAIN), 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
      lv_label_set_long_mode(child, LV_LABEL_LONG_MODE_DOTS);
      if (size.x > lv_obj_get_content_width(child)) {
        std::fprintf(stderr, "%s: %s is cut short (%d of %d px)\n", where.c_str(), what_is(child).c_str(), static_cast<int>(size.x), static_cast<int>(lv_obj_get_content_width(child)));
        ++faults;
      }
    }
    for (std::uint32_t j = i + 1; j < count; ++j) {
      lv_obj_t* other = lv_obj_get_child(parent, static_cast<std::int32_t>(j));
      if (lv_obj_has_flag(other, LV_OBJ_FLAG_HIDDEN) || lv_obj_get_width(other) <= 1 || empty_label(other)) continue;
      lv_area_t second;
      lv_obj_get_coords(other, &second);
      const int across = std::min(area.x2, second.x2) - std::max(area.x1, second.x1), down = std::min(area.y2, second.y2) - std::max(area.y1, second.y1);
      if (across > 0 && down > 0) {
        std::fprintf(stderr, "%s: %s is drawn over %s\n", where.c_str(), what_is(child).c_str(), what_is(other).c_str());
        ++faults;
      }
    }
    faults += fit_faults(child, where);
  }
  return faults;
}

// The check itself, on a card made for it: a word too long for its label, a box out of its card and two boxes over each other must be three faults.
void check_the_check() {
  lv_obj_t* card = lv_obj_create(lv_layer_top());
  lv_obj_remove_style_all(card);
  lv_obj_set_pos(card, 0, 0);
  lv_obj_set_size(card, 200, 100);
  lv_obj_t* word = lv_label_create(card);
  lv_obj_set_pos(word, 0, 0);
  lv_obj_set_size(word, 40, 20);
  lv_label_set_long_mode(word, LV_LABEL_LONG_MODE_DOTS);
  lv_label_set_text(word, "a word far too long for forty pixels");
  for (const int x : {150, 160}) {
    lv_obj_t* box = lv_obj_create(card);
    lv_obj_remove_style_all(box);
    lv_obj_set_pos(box, x, 60);
    lv_obj_set_size(box, 60, 20);
  }
  lv_obj_update_layout(card);
  const int faults = fit_faults(card, "self-check");
  lv_obj_delete(card);
  if (faults != 4) {   // the word cut short, both boxes out of the card, and the two over each other
    std::fprintf(stderr, "the check of the settings found %d faults on its own card instead of 4\n", faults);
    ++g_failures;
  }
}

// A picture of a page of the settings, checked first: the page is the second object of the screen (header, page, navigation bar, overlay).
void save_checked(const std::string& directory, const std::string& language, const char* scene) {
  lv_obj_update_layout(lv_screen_active());
  const int faults = fit_faults(lv_obj_get_child(lv_screen_active(), 1), language + "_" + scene);
  if (faults > 0) g_failures += faults;
  save(directory, language, scene);
}

// The checker of batteries and inverters, on a simulated port with made-up units: the warning, the choice, the verdict of a battery with a cell out, of an inverter, and a failed reading.
// A made-up front camera for the scan view: it is "running" a moment after it is asked, its picture is a grey scene with something like a QR in the middle, and what it
// "reads" is whatever the scenes put in `texts`.
struct SimCamera {
  bool on = false;
  std::uint32_t started_ms = 0;
  std::vector<std::string> texts;
  std::vector<std::uint8_t> picture;
} g_camera;

retry::Phase g_sim_retry = retry::Phase::kIdle;   // the state of the try the refresh icon shows; the scenes set it

const std::vector<std::uint8_t>& made_up_picture() {
  if (!g_camera.picture.empty()) return g_camera.picture;
  g_camera.picture.resize(scan::kGreyBytes);
  for (int y = 0; y < scan::kGreyHeight; ++y)
    for (int x = 0; x < scan::kGreyWidth; ++x) g_camera.picture[static_cast<std::size_t>(y) * scan::kGreyWidth + x] = static_cast<std::uint8_t>(40 + (x + y) / 12);
  // a white label with modules on it, inside the lines to aim
  const int side = 220, left = (scan::kGreyWidth - side) / 2, top = (scan::kGreyHeight - side) / 2, module = 10;
  std::uint32_t seed = 12345;
  for (int y = 0; y < side; ++y)
    for (int x = 0; x < side; ++x) {
      const int mx = x / module, my = y / module;
      const auto finder = [](int a, int b) { const int r = std::max(std::abs(a - 3), std::abs(b - 3)); return a < 7 && b < 7 && (r == 3 || r <= 1); };
      bool dark = false;
      if (mx < 1 || my < 1 || mx > 20 || my > 20) dark = false;
      else if (finder(mx - 1, my - 1) || finder(20 - mx, my - 1) || finder(mx - 1, 20 - my)) dark = true;
      else if ((mx - 1 < 8 && my - 1 < 8) || (20 - mx < 8 && my - 1 < 8) || (mx - 1 < 8 && 20 - my < 8)) dark = false;
      else {
        seed = seed * 1103515245u + 12345u + static_cast<std::uint32_t>(mx * 31 + my * 17);
        dark = ((seed >> 16) & 1u) != 0;
      }
      g_camera.picture[static_cast<std::size_t>(top + y) * scan::kGreyWidth + static_cast<std::size_t>(left + x)] = dark ? 20 : 235;
    }
  return g_camera.picture;
}

void sim_camera(ui::Actions& actions) {
  actions.camera_start = [] {
    g_camera.on = true;
    g_camera.started_ms = g_tick_ms;
    g_camera.texts.clear();
    return true;
  };
  actions.camera_stop = [] { g_camera.on = false; };
  actions.camera_state = [] { return std::string(!g_camera.on ? "off" : g_tick_ms - g_camera.started_ms >= 300 ? "running" : "starting"); };
  actions.camera_picture = [](std::uint32_t& known, std::uint8_t* grey, int width, int height) {
    if (!g_camera.on || g_tick_ms - g_camera.started_ms < 300 || width != scan::kGreyWidth || height != scan::kGreyHeight) return false;
    const std::uint32_t number = (g_tick_ms - g_camera.started_ms) / 200 + 1;
    if (number == known) return false;
    const std::vector<std::uint8_t>& picture = made_up_picture();
    std::copy(picture.begin(), picture.end(), grey);
    known = number;
    return true;
  };
  actions.camera_text = [](std::string& text) {
    if (!g_camera.on || g_camera.texts.empty()) return false;
    text = g_camera.texts.front();
    g_camera.texts.erase(g_camera.texts.begin());
    return true;
  };
  actions.camera_simulated = true;
}

// A picture of the scan view, checked first like the pages of the settings: the view is a screen of its own.
void scan_checked(const std::string& directory, const std::string& language, const char* scene) {
  lv_obj_update_layout(lv_screen_active());
  const int faults = fit_faults(lv_screen_active(), language + "_" + scene);
  if (faults > 0) g_failures += faults;
  save(directory, language, scene);
}

// The scan view: looking, a label of a battery the screen does not show, a code that is not a label, the time limit, and a label of a battery of the screen, which opens its page.
void take_scan(const std::string& directory, const std::string& language) {
  load(sim::Scenario::kNormal);
  int count = 0;   // the serials the server gives an account that may order a battery
  for (Battery& battery : g_state.snapshot.batteries)
    for (Module& module : battery.stack) module.serial = "SIM-PPT-" + std::to_string(++count);
  ui::show(ui::Page::kBatteries);
  if (g_state.snapshot.batteries.empty() || g_state.snapshot.batteries[0].stack.size() < 2) {
    std::fprintf(stderr, "the made-up installation has no stack of two batteries to scan\n");
    ++g_failures;
    return;
  }
  const Battery& stack = g_state.snapshot.batteries[0];
  const Module& wanted = stack.stack[1];
  ui::open_scan();
  advance(800);
  if (std::string(scan_ui::stage_name()) != "looking") {
    std::fprintf(stderr, "%s: the made-up camera did not start the view (%s)\n", language.c_str(), scan_ui::stage_name());
    ++g_failures;
  }
  scan_checked(directory, language, "scan_looking");
  g_camera.texts.push_back(battery_code::encode(scan::maker_of(stack, wanted), "SIM-NOT-HERE"));
  advance(300);
  scan_checked(directory, language, "scan_unknown");
  g_camera.texts.push_back("https://example.com/menu");
  advance(300);
  scan_checked(directory, language, "scan_foreign");
  advance(static_cast<int>(scan::kTimeoutMs));
  if (std::string(scan_ui::stage_name()) != "timed_out" || g_camera.on) {
    std::fprintf(stderr, "%s: the scan view did not stop at its time limit (%s)\n", language.c_str(), scan_ui::stage_name());
    ++g_failures;
  }
  scan_checked(directory, language, "scan_timeout");
  scan_ui::again_now();
  advance(800);
  g_camera.texts.push_back(battery_code::encode(scan::maker_of(stack, wanted), wanted.serial));
  advance(400);
  if (std::string(scan_ui::stage_name()) != "closed" || g_camera.on) {
    std::fprintf(stderr, "%s: a label of a battery of the screen did not close the view (%s)\n", language.c_str(), scan_ui::stage_name());
    ++g_failures;
  }
  save(directory, language, "scan_found");   // the page of that battery
  load(sim::Scenario::kNormal);
}

// ---- the battery service mode: the list, a session from the opening to the end, and the stickers read with the made-up camera ----
std::int64_t g_service_skip_ms = 0;   // time the pictures let pass without waiting for it
std::string g_service_book;           // what the screen would keep in flash
bool g_service_save_fails = false;    // the flash refuses the book, for the picture of that warning

bool service_page(const char* wanted, const std::string& language) {
  if (std::string(service_ui::page_name()) == wanted) return true;
  std::fprintf(stderr, "%s: the service view is on %s instead of %s\n", language.c_str(), service_ui::page_name(), wanted);
  ++g_failures;
  return false;
}

void service_checked(const std::string& directory, const std::string& language, const char* scene) {
  advance(600);   // the view looks again twice a second
  lv_obj_update_layout(lv_screen_active());
  const int faults = fit_faults(lv_screen_active(), language + "_" + scene);
  if (faults > 0) g_failures += faults;
  save(directory, language, scene);
}

void service_touch(const std::string& language, const std::string& touch) {
  if (service_ui::press(touch)) return;
  std::fprintf(stderr, "%s: the service view has no touch named %s (page %s)\n", language.c_str(), touch.c_str(), service_ui::page_name());
  for (const service::Session& session : service_ui::machine().sessions())
    std::fprintf(stderr, "  session %s/%s %s %s question %s data %s seen %zu\n", session.node.c_str(), session.device.c_str(), service::name(session.kase), service::name(session.phase), service::name(session.question),
                 service::name(session.group_data), session.seen.size());
  ++g_failures;
}

void take_service(const std::string& directory, const std::string& language) {
  load(sim::Scenario::kNormal);
  int count = 0;
  for (Battery& battery : g_state.snapshot.batteries)
    for (Module& module : battery.stack) module.serial = "SIM-PPT-" + std::to_string(++count);
  if (g_state.snapshot.batteries.empty() || g_state.snapshot.batteries[0].stack.size() < 3) {
    std::fprintf(stderr, "the made-up installation has no stack of three batteries for the service view\n");
    ++g_failures;
    return;
  }
  g_service_skip_ms = 0;
  const std::string node = g_state.snapshot.batteries[0].node, device = g_state.snapshot.batteries[0].device;
  const std::string group = node + ":" + device;
  const int last = g_state.snapshot.batteries[0].stack.back().n;
  ui::show(ui::Page::kEquipment);
  ui::open_service();
  advance(300);
  if (!service_page("home", language)) return;
  service_checked(directory, language, "service_home");

  // a short stop of the last battery of the group
  service_touch(language, "group:" + group);
  service_touch(language, "case:short");
  service_touch(language, "slot:" + std::to_string(last));
  service_checked(directory, language, "service_start");
  service_touch(language, "begin");
  if (!service_page("session", language)) return;
  service_checked(directory, language, "service_prepare");
  service_touch(language, "sticker");   // the slot sticker of this group and address, then another group's
  advance(800);
  g_camera.texts.push_back(battery_code::slot_encode(node, device, last));
  advance(400);
  service_touch(language, "next");   // the group is off
  service_checked(directory, language, "service_out");
  g_service_save_fails = true;
  service_touch(language, "next");   // the battery is out
  service_checked(directory, language, "service_unsaved");
  g_service_save_fails = false;
  service_touch(language, "next");   // the group is on
  g_state.snapshot.batteries[0].stack.pop_back();   // the group answers without it
  ++g_state.generation;
  advance(600);   // the screen takes the new readings at its next look
  service_ui::step_now();
  g_service_skip_ms += 130000;
  service_ui::step_now();
  advance(600);
  service_checked(directory, language, "service_question");
  service_touch(language, "answer:check_cable");
  service_touch(language, "cancel");   // a cancel takes two touches
  service_touch(language, "cancel");
  service_checked(directory, language, "service_cancelled");
  service_touch(language, "done");
  if (!service_page("home", language)) return;

  // a battery added: the group shows one nobody expected, and its QR is read to register it
  load(sim::Scenario::kNormal);
  count = 0;
  for (Battery& battery : g_state.snapshot.batteries)
    for (Module& module : battery.stack) module.serial = "SIM-PPT-" + std::to_string(++count);
  ++g_state.generation;
  advance(600);   // the screen takes the readings again
  service_touch(language, "group:" + group);
  service_touch(language, "case:add");
  service_touch(language, "begin");
  service_touch(language, "next");
  service_touch(language, "next");
  service_touch(language, "next");
  Module extra = g_state.snapshot.batteries[0].stack.back();
  extra.n = last + 1;
  extra.serial = "SIM-NEW-9";
  g_state.snapshot.batteries[0].stack.push_back(extra);
  ++g_state.generation;
  advance(600);
  service_ui::step_now();
  advance(600);
  service_checked(directory, language, "service_new_battery");
  service_touch(language, "answer:new_battery");
  advance(800);
  service_checked(directory, language, "service_scan");
  g_camera.texts.push_back(battery_code::encode("pylontech", "SIM-OTHER-1"));
  advance(400);
  service_checked(directory, language, "service_scan_wrong");
  g_camera.texts.push_back(battery_code::encode("pylontech", "SIM-NEW-9"));
  advance(600);
  service_ui::step_now();
  if (!service_page("session", language)) return;
  service_checked(directory, language, "service_closed");
  if (!service_ui::machine().sessions().empty() && service_ui::machine().sessions().back().outcome != service::Outcome::kAdded) {
    std::fprintf(stderr, "%s: the added battery did not close the session as added\n", language.c_str());
    ++g_failures;
  }
  service_touch(language, "done");
  service_touch(language, "back");
  if (std::string(service_ui::page_name()) != "closed" || service_ui::blocked(node, device)) {
    std::fprintf(stderr, "%s: the service view did not close or the group is still blocked\n", language.c_str());
    ++g_failures;
  }
  load(sim::Scenario::kNormal);
}

void take_tester(const std::string& directory, const std::string& language) {
  tester::sim::SimLine line;
  tester_ui::Context context;
  context.line = &line;
  context.simulated = true;
  context.now_ms = [] { return static_cast<std::uint64_t>(g_tick_ms); };
  context.clock = [] { return std::string("2026-01-01 10:00"); };
  context.thresholds = [] { return tester::Thresholds(); };
  context.save = [](const std::string&, const std::string&, const std::string&) { return true; };
  const auto run = [&] { for (int i = 0; i < 600 && std::string(tester_ui::stage_name()) == "running"; ++i) advance(20); advance(60); };
  tester_ui::show(context, language, tester::Kind::kBattery);
  advance(60);
  save(directory, language, "tester_warning");
  tester_ui::arm_now();
  advance(60);
  save(directory, language, "tester_setup");
  tester_ui::open_list(0);   // the list of makes, open: it scrolls
  advance(400);
  save(directory, language, "tester_list");
  line.responder = tester::sim::daly(tester::sim::unbalanced_pack());
  tester_ui::start_now("daly", 1);
  advance(40);
  save(directory, language, "tester_reading");
  run();
  save(directory, language, "tester_battery");
  tester_ui::close();
  line.sent.clear();
  tester_ui::show(context, language, tester::Kind::kInverter);
  tester_ui::arm_now();
  advance(60);
  tester_ui::pick_brand("SRNE");   // a Modbus unit: five lists and its address
  advance(60);
  save(directory, language, "tester_setup_inverter");
  line.responder = tester::sim::voltronic_pi30(tester::sim::VoltronicUnit());
  tester_ui::start_now("voltronic-pi30", 1);
  run();
  save(directory, language, "tester_inverter");
  tester_ui::close();
  tester_ui::show(context, language, tester::Kind::kBattery);
  tester_ui::arm_now();
  advance(60);
  line.silent = true;
  tester_ui::start_now("jk", 1);
  run();
  save(directory, language, "tester_failed");
  tester_ui::close();
}

void take_language(const std::string& directory, const std::string& language) {
  const std::uint32_t generation = g_state.generation;
  g_state = ui::State{};
  g_state.generation = generation + 1;
  g_state.language = language;
  g_state.version = "0.0.0";

  // the board check screen, with figures that say they are made up
  diag::show(
      [] {
        diag::Info info;
        info.chip = "simulator (no chip)";
        info.memory = "simulator";
        info.screen = "1024x600 simulator";
        info.touch = "simulator";
        info.i2c = "-";
        info.ethernet = "-";
        info.wifi = "-";
        info.camera = "simulator";
        info.uptime = "0 s";
        return info;
      },
      {}, language);
  save(directory, language, "board_check");
  diag::close();
  take_tester(directory, language);

  // the start-up picture and the About page
  ui::refresh();
  ui::splash(86400000);   // never by itself during the pictures
  advance(1500);
  save(directory, language, "splash");
  ui::skip_splash();
  ui::show(ui::Page::kAbout);
  save(directory, language, "about");
  // the block of the radio chip at the end of About, with a C6 of another major version (the warning of every page is left out of this picture)
  g_state.radio.state = "major";
  g_state.radio.coprocessor = "2.3.2";
  g_state.radio.host = "3.1.0";
  g_state.radio.image = "3.1.0";
  ui::show(ui::Page::kAbout);
  advance(1500);   // the warning of another major version comes once after the start (at the next look at the state): closed, to see the page
  ui::close_overlay();
  ui::show(ui::Page::kAbout);
  ui::scroll_to(1000);
  save_checked(directory, language, "about_radio");
  g_state.radio = web::Radio{};

  // before the first answer
  ui::show(ui::Page::kSummary);
  save(directory, language, "waiting");

  g_state.link = Link::kOnline;
  g_state.address = "192.168.1.60";
  g_state.sd_state = 2;
  g_state.update_latest = "v0.1.3";
  g_state.sd_total = 31914983424ULL;
  g_state.sd_free = 29803675648ULL;
  load(sim::Scenario::kNormal);
  g_state.cover = {cover::Kind::kOk, 4};   // joined to the Wi-Fi with a strong signal, as the first pictures show it
  g_state.refresh_ok = true;               // the link runs: the refresh icon is in the header of every picture
  ui::show(ui::Page::kSummary);
  save(directory, language, "summary");
  ui::show(ui::Page::kFlow);
  save(directory, language, "flow");
  // the same page a little later, to see the marks move: frames of one language only
  if (language == "en") {
    for (const char* frame : {"flow_frame2", "flow_frame3"}) {
      advance(260);
      save(directory, language, frame);
    }
  }
  ui::show(ui::Page::kBatteries);
  save(directory, language, "batteries");
  const auto frames = [&](const char* second, const char* third) {
    if (language != "en") return;
    for (const char* frame : {second, third}) {
      advance(260);
      save(directory, language, frame);
    }
  };
  frames("batteries_charging_frame2", "batteries_charging_frame3");
  // the same installation with the current the other way, and then with none
  for (const double turned : {-1.0, 0.0}) {
    for (Battery& battery : g_state.snapshot.batteries) {
      if (battery.current_a) battery.current_a = turned < 0 ? -24.0 : 0.0;
      if (battery.power_w) battery.power_w = turned < 0 ? -1200.0 : 0.0;
      for (Module& module : battery.stack)
        if (module.current_a) module.current_a = turned < 0 ? -8.0 : 0.0;
    }
    ++g_state.generation;
    ui::show(ui::Page::kBatteries);
    save(directory, language, turned < 0 ? "batteries_discharging" : "batteries_idle");
    if (turned < 0) frames("batteries_discharging_frame2", "batteries_discharging_frame3");
  }
  load(sim::Scenario::kNormal);
  ui::show(ui::Page::kInverters);
  save(directory, language, "inverters");
  take_scan(directory, language);
  take_service(directory, language);
  // the settings: the card of state and the six sections; each section is checked for words cut short, cells out of their card and cells drawn over each other
  g_state.radio.state = "minor";   // another minor version: shown, and its update offered, without the warning that covers every page
  g_state.radio.coprocessor = "3.0.0";
  g_state.radio.host = "3.1.0";
  g_state.radio.offer = true;
  ui::show(ui::Page::kSettings);
  save_checked(directory, language, "settings");
  const auto section = [&](ui::Page page, const char* scene, std::initializer_list<std::pair<int, const char*>> scrolled) {
    ui::show(page);
    save_checked(directory, language, scene);
    for (const auto& [y, name] : scrolled) {
      ui::scroll_to(y);
      save(directory, language, name);
    }
  };
  section(ui::Page::kNetwork, "network", {{420, "network_addresses"}, {1100, "network_web"}});
  ui::edit("server.host");
  save(directory, language, "network_keyboard");
  ui::close_overlay();
  // the drop-down lists of the sections, closed and open
  const auto list_scene = [&](ui::Page page, const char* key, const char* closed, const char* open, int scroll = 0) {
    ui::show(page);
    if (scroll > 0) ui::scroll_to(scroll);
    if (closed != nullptr) save(directory, language, closed);
    ui::open_choice(key);
    advance(400);
    save(directory, language, open);
    ui::show(page);   // the list goes with the page drawn again
  };
  list_scene(ui::Page::kNetwork, "server.port", nullptr, "network_list_port", 560);
  list_scene(ui::Page::kNetwork, "eth.mask", nullptr, "network_list_mask", 200);
  section(ui::Page::kScreen, "screen", {});
  list_scene(ui::Page::kScreen, "language", nullptr, "screen_list_language");
  list_scene(ui::Page::kScreen, "time.zone", nullptr, "screen_list_zone");
  list_scene(ui::Page::kScreen, "screen.off", nullptr, "screen_list_screen_off");
  list_scene(ui::Page::kScreen, "screen.brightness", nullptr, "screen_list_brightness");
  list_scene(ui::Page::kScreen, "time.ntp", nullptr, "screen_list_ntp");
  section(ui::Page::kEquipment, "equipment", {});
  section(ui::Page::kCard, "card", {});
  section(ui::Page::kUpdates, "updates", {{400, "updates_radio"}});   // with made-up slots
  section(ui::Page::kSystem, "system", {{500, "system_log"}});
  g_state.radio = web::Radio{};

  load(sim::Scenario::kCellHigh);
  ui::show(ui::Page::kCells, 0, 2);
  save(directory, language, "cells_alarm");
  // the battery notices the made-up server keeps are listed under the alarms the screen works out itself (a known one and a new one on a module)
  if (read_notices(demo::notices_answer(100), g_state.notices) != NoticesError::kNone) ++g_failures;
  ++g_state.generation;
  ui::show(ui::Page::kAlarms);
  save(directory, language, "alarms");
  g_state.notices = Notices{};
  ++g_state.generation;
  ui::show(ui::Page::kAlarmDetail, 0);   // the worst alarm of the list, told line by line
  save_checked(directory, language, "alarm_detail");

  // the electronics of a battery fail: cells not read, its own words, and a figure left out
  load(sim::Scenario::kBmsFault);
  ui::show(ui::Page::kCells, 0, 3);
  save(directory, language, "bms_fault");
  ui::show(ui::Page::kAlarmDetail, 0);   // a cell the battery's electronics do not read
  save_checked(directory, language, "alarm_detail_fault");

  // the detail of a battery and the charts of its stack, read from the server
  ui::show(ui::Page::kDetail, 0, 3);
  save(directory, language, "detail");
  ui::scroll_to(420);
  save(directory, language, "detail_facts");
  ui::show(ui::Page::kInverterDetail);
  save(directory, language, "inverter_detail");
  ui::scroll_to(420);
  save(directory, language, "inverter_detail_facts");
  if (read_history(sim::inverter_history_answer(360), g_sim_history) != HistoryError::kNone) ++g_failures;
  g_sim_history.minutes = 360;
  ++g_sim_history_generation;
  ui::choose_chart(7, 1);
  ui::show_inverter_chart();
  save(directory, language, "inverter_history");
  ui::choose_chart(12, 1);
  ui::refresh();
  save(directory, language, "inverter_panels");
  // preparing a firmware update from the card: a made-up file and description, nothing is sent
  load(sim::Scenario::kNormal);
  ui::show(ui::Page::kFirmware);
  ui::choose_firmware("/firmware/UP2500-demo.bin");
  save(directory, language, "firmware");
  ui::scroll_to(300);
  save(directory, language, "firmware_checks");
  load(sim::Scenario::kNormal);
  load_history(sim::Scenario::kNormal, 60);
  ui::choose_chart(0, 0);
  ui::show(ui::Page::kHistory, 0, 1);
  save(directory, language, "history");
  load_history(sim::Scenario::kNormal, 360);
  ui::choose_chart(5, 1, 1);
  ui::show(ui::Page::kHistory, 0, 1);
  save(directory, language, "history_cells");
  load_history(sim::Scenario::kNodeSilent, 1440);
  ui::choose_chart(2, 2);
  ui::show(ui::Page::kHistory, 0, 1);
  save(directory, language, "history_gap");
  // the cells of one battery, one small chart each on the same scale; and the cell that gives way, with its own red mark
  load(sim::Scenario::kNormal);
  load_cells(sim::Scenario::kNormal, 1, 360);
  ui::choose_chart(0, 1);
  ui::show(ui::Page::kCellCharts, 0, 1);
  save_checked(directory, language, "cell_charts");
  load(sim::Scenario::kLowCharge);
  load_cells(sim::Scenario::kLowCharge, 1, 1440);
  ui::choose_chart(0, 2);
  ui::show(ui::Page::kCellCharts, 0, 1);
  save_checked(directory, language, "cell_charts_fault");
  // the energy the server counted: a week by six hours, the estimated grid of a day, and a month by days
  load(sim::Scenario::kNormal);
  load_energy(1);
  ui::choose_energy(1, 0);
  ui::show(ui::Page::kEnergy, 0, 0);
  save_checked(directory, language, "energy");
  load_energy(0);
  ui::choose_energy(0, 4);
  ui::show(ui::Page::kEnergy, 0, 0);
  save_checked(directory, language, "energy_grid_day");
  load_energy(2);
  ui::choose_energy(2, 1);
  ui::show(ui::Page::kEnergy, 0, 0);
  save_checked(directory, language, "energy_month");

  // the options that are off by default, shown switched on: the spoken order button and what it says, the bank, the installation, silencing a notice
  load(sim::Scenario::kNormal);
  g_state.voice_orders = true;
  g_state.view_bank = true;
  g_state.view_topology = true;
  g_state.alert_silence = true;
  ++g_state.generation;
  ui::show(ui::Page::kSummary);
  save(directory, language, "voice_button");
  g_state.voice.stage = voice::Stage::kRecording;
  ++g_state.voice.generation;
  advance(600);
  save(directory, language, "voice_listening");
  g_state.voice.stage = voice::Stage::kOff;
  ++g_state.voice.generation;
  advance(600);
  save(directory, language, "voice_off");
  advance(6000);
  g_state.voice = voice::Turn{};
  ui::show(ui::Page::kBatteries);
  save(directory, language, "batteries_bank");
  load_history(sim::Scenario::kNormal, 360);
  g_sim_history.node.clear();
  g_sim_history.device = kBankDevice;
  ++g_sim_history_generation;
  ui::choose_chart(0, 1);
  ui::show_bank();
  save(directory, language, "history_bank");
  ui::show(ui::Page::kFlow);
  save(directory, language, "energy_flow_installation");
  ui::show(ui::Page::kTopology);
  save(directory, language, "topology");
  if (read_notices(demo::notices_answer(100), g_state.notices) != NoticesError::kNone) ++g_failures;
  ++g_state.generation;
  ui::show(ui::Page::kAlarms);
  save(directory, language, "alarms_silence");
  ui::ask_silence(0);
  save_checked(directory, language, "silence_ask");
  ui::answer_silence(true);
  save_checked(directory, language, "silence_pin");
  ui::close_overlay();
  g_state.silence.stage = silence::Stage::kFailed;
  g_state.silence.code = "wrong_pin";
  ++g_state.generation;
  ui::show(ui::Page::kAlarms);
  save(directory, language, "silence_wrong_pin");
  g_state.silence = silence::View{};
  g_state.notices = Notices{};
  g_state.voice_orders = g_state.view_bank = g_state.view_topology = g_state.alert_silence = false;
  ++g_state.generation;

  // the operations: offered here as a server that allows them would
  load(sim::Scenario::kNormal);
  g_state.orders_on = true;
  g_state.server_allows = true;
  g_state.account_may = true;
  // a server set up and no PIN: the section says how to open it and the first PIN is made on the glass
  const bool was_configured = g_state.configured;
  g_state.configured = true;
  ui::show(ui::Page::kNetwork);
  save_checked(directory, language, "network_new_pin");
  ui::open_new_pin();
  ui::type_pin("12");
  save(directory, language, "new_pin");
  ui::close_overlay();
  g_state.configured = was_configured;
  g_state.pin_set = true;
  ui::show(ui::Page::kNetwork);   // a PIN is set and its session is not open: the section offers the PIN pad and nothing else
  save_checked(directory, language, "network_locked");
  ui::show(ui::Page::kCells, 0, 1);
  ui::open_pin();
  ui::type_pin("12");
  save(directory, language, "pin");
  ui::close_overlay();
  g_state.pin_session = true;
  ui::show(ui::Page::kCells, 0, 1);
  ui::ask(Operation::kResetCounters);
  save(directory, language, "confirm_reset");
  ui::close_overlay();
  ui::ask(Operation::kClearFaults);
  save(directory, language, "confirm_clear_faults");
  ui::close_overlay();
  ui::show(ui::Page::kEquipment);   // the switch of the orders, with the PIN session open
  save_checked(directory, language, "equipment_orders");
  ui::show(ui::Page::kSettings);   // the card of state says the session is open
  save_checked(directory, language, "settings_pin_open");
  ui::show(ui::Page::kCells, 0, 1);
  ui::close_overlay();
  ui::show_order(1);
  save(directory, language, "order_serial");
  g_state.battery_order.node = "solar-sim";
  g_state.battery_order.port = 2;
  g_state.battery_order.model = "US3000C";
  g_state.battery_order.phase = order::Phase::kArmed;
  ui::show_order(3);
  save(directory, language, "order_armed");
  g_state.battery_order.phase = order::Phase::kFinished;
  g_state.battery_order.result = order::Result::kUnknown;
  g_state.battery_order.code = "no_final_answer";
  ui::show_order(3);
  save(directory, language, "order_unknown");
  ui::close_overlay();
  g_state.battery_order = order::View{};
  g_state.orders_on = false;
  g_state.pin_session = false;
  g_state.server_allows = false;
  g_state.account_may = false;

  // the server stops answering: what is shown is marked as old
  load(sim::Scenario::kNodeSilent);
  g_state.link = Link::kStale;
  ui::show(ui::Page::kSummary);
  save(directory, language, "old_data");
  ui::show(ui::Page::kFlow);
  save(directory, language, "flow_old_data");

  g_state.link = Link::kOnline;
  load(sim::Scenario::kInverterFault);
  ui::show(ui::Page::kInverters);
  save(directory, language, "inverter_fault");

  // the coverage icon of the header in its five states (off, not joined, joined with the server answering, joined without an answer, the cable) and the Wi-Fi figures it opens
  {
    struct Look {
      cover::Cover cover;
      const char* scene;
    };
    const Look looks[] = {{{cover::Kind::kOff, 0}, "wifi_cover_off"},
                          {{cover::Kind::kDisconnected, 0}, "wifi_cover_disconnected"},
                          {{cover::Kind::kOk, 3}, "wifi_cover_ok"},
                          {{cover::Kind::kNoServer, 2}, "wifi_cover_no_server"},
                          {{cover::Kind::kEthernet, 0}, "wifi_cover_cable"}};
    for (const Look& look : looks) {
      g_state.cover = look.cover;
      ui::show(ui::Page::kSummary);
      save(directory, language, look.scene);   // the summary page is not checked for fit (its figures overlap by design); the icon is in the header
    }
    g_state.cover = {cover::Kind::kOk, 4};
    ui::show(ui::Page::kAbout);
    save_checked(directory, language, "about_wifi");   // no backup network set: the block says so and the button is dimmed
    // the choice of the network by hand: on the main one by itself, and on the backup one chosen by touch
    g_state.wifi_using = "main";
    g_state.wifi_prefer = "auto";
    ui::show(ui::Page::kAbout);
    save_checked(directory, language, "about_wifi_main");
    g_state.wifi_using = "backup";
    g_state.wifi_prefer = "backup";
    ui::show(ui::Page::kAbout);
    save_checked(directory, language, "about_wifi_backup");
    g_state.wifi_using.clear();
    g_state.wifi_prefer = "auto";
    // the refresh icon of the header: a try under way, its result (answered, not answered) and the header with the banner of old data, which gets narrower to leave room for it
    struct Try {
      retry::Phase phase;
      const char* scene;
    };
    const Try tries[] = {{retry::Phase::kBusy, "refresh_busy"}, {retry::Phase::kOk, "refresh_ok"}, {retry::Phase::kFailed, "refresh_failed"}};
    for (const Try& attempt : tries) {
      g_sim_retry = attempt.phase;
      ui::show(ui::Page::kSummary);
      save(directory, language, attempt.scene);
    }
    g_sim_retry = retry::Phase::kIdle;
    g_state.link = Link::kStale;
    ui::show(ui::Page::kSummary);
    save(directory, language, "refresh_old_data");
    g_state.link = Link::kOnline;
  }

  // the demonstration mode: its own made-up installation (core/demo_plant.hpp) and DEMO on every page
  g_state.demo = true;
  if (!demo::snapshot(100, g_state.snapshot)) ++g_failures;   // the moment of the alarm
  ++g_state.generation;
  ui::show(ui::Page::kSummary);
  save(directory, language, "demo_summary");
  ui::show(ui::Page::kBatteries);
  save(directory, language, "demo_batteries");
  // the first inverter says it is in bypass: the summary says so and the energy flow joins the grid to the house
  if (!demo::snapshot(24, g_state.snapshot)) ++g_failures;
  ++g_state.generation;
  ui::show(ui::Page::kSummary);
  save(directory, language, "demo_bypass");
  ui::show(ui::Page::kFlow);
  save(directory, language, "demo_bypass_flow");
  ui::show(ui::Page::kClock);
  save(directory, language, "demo_clock");
  // the checkers of the demonstration: a made-up unit answers whatever is chosen
  for (const bool inverters : {false, true}) {
    tester::sim::SimLine made_up;
    made_up.responder = inverters ? tester::sim::voltronic_pi30(tester::sim::VoltronicUnit()) : tester::sim::daly(tester::sim::unbalanced_pack());
    tester_ui::Context context;
    context.line = &made_up;
    context.simulated = true;
    context.demo = true;
    context.now_ms = [] { return static_cast<std::uint64_t>(g_tick_ms); };
    context.clock = [] { return std::string("DEMO"); };
    context.thresholds = [] { return tester::Thresholds(); };
    tester_ui::show(context, language, inverters ? tester::Kind::kInverter : tester::Kind::kBattery);
    tester_ui::arm_now();
    advance(60);
    tester_ui::start_now(inverters ? "modbus-srne" : "jk", 1);
    for (int i = 0; i < 600 && std::string(tester_ui::stage_name()) == "running"; ++i) advance(20);
    advance(60);
    save(directory, language, inverters ? "demo_tester_inverter" : "demo_tester_battery");
    tester_ui::close();
  }
  g_state.demo = false;
  ui::show(ui::Page::kSummary);
}
// The setup page with made-up values; nothing is kept.
ui::Actions setup_actions() {
  ui::Actions actions;
  actions.refresh = [] {};
  actions.refresh_state = [] { return g_sim_retry; };
  actions.value = [](const std::string& key) {
    // screen.off is a value set by hand, which its list shows as it is
    return std::string(key == "server.host" ? "192.168.1.10" : key == "server.port" ? "18080" : key == "screen.brightness" ? "80" : key == "screen.animations" ? "on" : key == "screen.off" ? "90" : key == "time.zone" ? "Europe/Madrid"
                       : key == "time.ntp" ? "pool.ntp.org" : key == "eth.mask" ? "255.255.255.0" : key == "link" || key == "wifi" || key == "server.tls" ? "off" : key == "service" ? "on" : "");
  };
  actions.apply = [](const std::string&, const std::string&) { return true; };
  actions.restart = [] {};
  actions.update_check_now = [] { return true; };
  actions.slots = [] {
    return std::vector<web::Slot>{{"ota_0", "0.1.2", true, true, "valid"}, {"ota_1", "0.1.1", false, false, "valid"}};
  };
  actions.slot_switch = [] { return std::string("not_verified"); };
  actions.slot_copy = [] { return std::string(); };
  actions.slot_copy_result = [] { return std::string(); };
  actions.board_figures = [] {
    return std::vector<std::pair<std::string, std::string>>{{"figure_uptime", "3 d 04:12"}, {"figure_reset", "simulator"}, {"figure_internal", "180 KB (min 120 KB)"},
                                                            {"figure_psram", "28000 KB / 32768 KB"}, {"figure_chip", "simulator (no chip)"}, {"figure_temperature", "--"}};
  };
  actions.log_tail = [] { return std::string("I (100) solar: made-up lines of a log\nI (200) solar: nothing here ran on a board\n"); };
  actions.dump_size = [] { return std::size_t{4096}; };
  actions.dump_erase = [] { return true; };
  actions.factory_reset = [] { return true; };
  actions.orders_switch = [](bool) { return true; };
  actions.service_settings = [] {
    service::Settings settings;
    settings.local = true;   // the pictures show the mode switched on
    return settings;
  };
  actions.service_load = [] { return g_service_book; };
  actions.service_save = [](const std::string& book) {
    if (g_service_save_fails) return false;
    g_service_book = book;
    return true;
  };
  actions.service_now = [] { return static_cast<std::int64_t>(g_tick_ms) + g_service_skip_ms; };
  actions.service_wall = [] { return std::int64_t{0}; };
  actions.service_entropy = [] { static std::uint64_t n = 0x0123456789abcdefULL; return n += 0x1111; };
  actions.about = [] {
    std::vector<std::pair<std::string, std::string>> facts{{"about_version", "0.0.0 (simulator)"}, {"about_idf", "-"}, {"about_image", "simulator"}, {"about_board", "simulator (no board)"}};
    // the Wi-Fi link as a made-up screen would have it, to see that the lines fit in every language
    cover::Wifi wifi;
    wifi.joined = true;
    wifi.ssid = "Casa-solar";
    wifi.address = "192.168.0.240";
    wifi.rssi = -67;
    wifi.channel = 6;
    wifi.reconnects = 3;
    wifi.last_reason = 200;
    for (auto& row : cover::about_rows(wifi, 4)) facts.push_back(std::move(row));
    return facts;
  };
  actions.radio_about = [] { return radio::about_facts(g_state.radio, g_state.radio.state == "none" ? std::string() : std::string("F4:12:FA:00:00:01"), false); };
  actions.fw_list = [](const std::string& folder) {
    fw::Listing out;
    out.state = 2;
    out.folder = folder;
    if (folder.empty()) {
      out.folders = {"firmware"};
      out.files = {{"/notes.txt", 120}};
    } else if (folder == "/firmware") {
      out.folders = {"UP2500", "US5000"};
    } else {
      out.files = {{folder + "/" + folder.substr(folder.find_last_of('/') + 1) + "-demo.bin", 262144}};
    }
    return out;
  };
  actions.fw_choose = [](const std::string&) {};
  actions.fw_reading = [] {
    fw::Reading file;
    file.phase = fw::Phase::kDone;
    file.name = "/firmware/UP2500-demo.bin";
    file.size = 262144;
    file.sha256 = std::string(64, 'a');
    if (fw::parse_manifest("{\"schema\":1,\"kind\":\"battery\",\"models\":[\"US2000C\"],\"version\":\"B66.9.0\",\"size\":262144,\"sha256\":\"" + file.sha256 + "\"}", file.manifest))
      file.description = fw::Description::kValid;
    return file;
  };
  actions.fw_record = [](const std::string&) { return true; };
  actions.card_export = [](std::string& folder) {
    folder = "/armor-export-1";
    return std::string();
  };
  actions.export_begin = [](const std::string&) { return true; };
  actions.export_take = [](std::string& folder, std::string& error) {
    folder = "/armor-export-2";
    error.clear();
    return true;
  };
  actions.import_list = [](std::vector<std::string>& folders) {   // only for the button of the microSD section: nothing is read
    folders = {"/armor-export/example"};
    return std::string();
  };
  actions.radio_update = [] { return std::string("not_available"); };
  actions.diagnostics = [] {};
  actions.tester = [](bool) {};
  sim_camera(actions);
  actions.history_ask = [](const std::string&, const std::string&, int) {};
  actions.history_take = [](std::uint32_t known) {
    HistoryReply reply;
    reply.generation = g_sim_history_generation;
    if (known == g_sim_history_generation) reply.kept = true;
    else reply.history = g_sim_history;
    return reply;
  };
  actions.cell_history_ask = [](const std::string&, const std::string&, int, int) {};
  actions.cell_history_take = [](std::uint32_t known) {
    CellHistoryReply reply;
    reply.generation = g_sim_cells_generation;
    if (known == g_sim_cells_generation) reply.kept = true;
    else reply.history = g_sim_cells;
    return reply;
  };
  actions.voice_touch = [] {};
  actions.voice_config = [] { return std::string(); };
  actions.notice_silence = [](const std::string&, bool, const std::string&) { return true; };
  actions.topology_ask = [] {};
  actions.topology_take = [](std::uint32_t known) {
    TopologyReply reply;
    reply.generation = 1;
    if (known == 1) reply.kept = true;
    else read_topology(demo::topology_answer(), reply.topology);
    return reply;
  };
  actions.energy_ask = [](int) {};
  actions.energy_take = [](std::uint32_t known) {
    EnergyReply reply;
    reply.generation = g_sim_energy_generation;
    if (known == g_sim_energy_generation) reply.kept = true;
    else reply.history = g_sim_energy;
    return reply;
  };
  return actions;
}
}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) {
    std::fprintf(stderr, "usage: solar_screens OUTPUT_DIR [language ...]\n");
    return 2;
  }
  const std::string directory = argv[1];
  std::vector<std::string> languages;
  for (int i = 2; i < argc; ++i) languages.emplace_back(argv[i]);
  if (languages.empty())
    for (const std::string_view known : text::kLanguages) languages.emplace_back(known);

  lv_init();
  lv_tick_set_cb(tick_cb);
  lv_display_t* display = lv_display_create(kWidth, kHeight);
  lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
  lv_display_set_buffers(display, g_buffer, nullptr, sizeof g_buffer, LV_DISPLAY_RENDER_MODE_FULL);
  lv_display_set_flush_cb(display, flush_cb);

  if (!ui::start([] { return g_state; }, setup_actions())) {
    std::fprintf(stderr, "the screen could not be built\n");
    return 1;
  }
  check_the_check();
  for (const std::string& language : languages) take_language(directory, language);
  std::printf("SCREENS=%s languages=%zu\n", g_failures == 0 ? "PASS" : "FAIL", languages.size());
  return g_failures == 0 ? 0 : 1;
}
