// ARMOR-NODE-SOLAR-HMI host tests - reading a battery label with the camera: a code against the batteries of the screen, the steps and the time limit of the view, the grey picture,
// the exposure and the hand-over between the camera task and the drawing task.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

#include "battery_code.hpp"
#include "check.hpp"
#include "scan_model.hpp"

using namespace armor::solarhmi;
namespace sc = armor::solarhmi::scan;

namespace {

Module module_of(int n, const std::string& serial, const std::string& maker = "") {
  Module m;
  m.n = n;
  m.serial = serial;
  m.present = true;
  m.maker.name = maker;
  return m;
}

std::vector<Battery> plant() {
  std::vector<Battery> stacks(2);
  stacks[0].node = "solar-1";
  stacks[0].device = "bank-a";
  stacks[0].maker.name = "Pylontech";
  stacks[0].stack = {module_of(1, "PPTBH0101"), module_of(2, "PPTBH0102"), module_of(3, "")};
  stacks[1].node = "solar-2";
  stacks[1].device = "bank-b";
  stacks[1].stack = {module_of(1, "DY-77:01", "Dyness"), module_of(2, "NOMAKER-9"), module_of(3, "PPTBH0101", "Seplos")};
  return stacks;
}

void matching() {
  const std::vector<Battery> stacks = plant();
  // the maker of the stack stands for its batteries; the label carries it in any case
  sc::Match m = sc::match(battery_code::encode("pylontech", "PPTBH0102"), stacks);
  CHECK(m.outcome == sc::Outcome::kFound && m.battery == 0 && m.module == 2);
  m = sc::match(battery_code::encode("PYLON-TECH", "PPTBH0102"), stacks);
  CHECK(m.outcome == sc::Outcome::kFound && m.battery == 0 && m.module == 2);
  // the same serial under two makers: the maker decides
  m = sc::match(battery_code::encode("seplos", "PPTBH0101"), stacks);
  CHECK(m.outcome == sc::Outcome::kFound && m.battery == 1 && m.module == 3);
  m = sc::match(battery_code::encode("pylontech", "PPTBH0101"), stacks);
  CHECK(m.outcome == sc::Outcome::kFound && m.battery == 0 && m.module == 1);
  // a serial with a ':' travels escaped and still matches
  m = sc::match(battery_code::encode("dyness", "DY-77:01"), stacks);
  CHECK(m.outcome == sc::Outcome::kFound && m.battery == 1 && m.module == 1);
  // a battery whose maker the screen does not know: its serial alone, since no other has it
  m = sc::match(battery_code::encode("anything", "NOMAKER-9"), stacks);
  CHECK(m.outcome == sc::Outcome::kFound && m.battery == 1 && m.module == 2);
  // a serial the screen does not have, or one it has under another maker: unknown, with what the label says
  m = sc::match(battery_code::encode("pylontech", "PPTBH9999"), stacks);
  CHECK(m.outcome == sc::Outcome::kUnknown && m.serial == "PPTBH9999" && m.brand == "pylontech");
  m = sc::match(battery_code::encode("dyness", "PPTBH0102"), stacks);
  CHECK(m.outcome == sc::Outcome::kUnknown && m.serial == "PPTBH0102");
  // a label printed before the maker was known says "unknown": the serial alone decides, but not when two batteries have it
  m = sc::match(battery_code::encode("unknown", "DY-77:01"), stacks);
  CHECK(m.outcome == sc::Outcome::kFound && m.battery == 1 && m.module == 1);
  CHECK(sc::match(battery_code::encode("unknown", "PPTBH0101"), stacks).outcome == sc::Outcome::kUnknown);
  CHECK(sc::match(battery_code::encode("unknown", "PPTBH9999"), stacks).outcome == sc::Outcome::kUnknown);
  // what is told of a label that is not ours is safe to draw: no control byte, no byte that is not text
  m = sc::match("ARMOR-BAT:pylontech:A%0AB%00C%FFD%7F", stacks);
  CHECK(m.outcome == sc::Outcome::kUnknown && m.serial == "A?B?C?D?");
  // a battery without a serial (the account may not order batteries) never matches an empty one
  CHECK(sc::match("ARMOR-BAT:pylontech:", stacks).outcome == sc::Outcome::kForeign);
  // any other text is not one of our labels
  for (const char* text : {"https://example.com", "", "ARMOR-BAT", "ARMOR-BAT:a", "ARMOR-BAT:a:b:c", "armor-bat:pylontech:PPTBH0101", "ARMOR-BAT:py lon:x"}) {
    m = sc::match(text, stacks);
    CHECK(m.outcome == sc::Outcome::kForeign && m.serial.empty());
  }
  // no batteries at all: a label is unknown
  CHECK(sc::match(battery_code::encode("pylontech", "PPTBH0101"), {}).outcome == sc::Outcome::kUnknown);
  // two batteries without a maker sharing a serial: not guessed
  std::vector<Battery> twins(1);
  twins[0].stack = {module_of(1, "SAME"), module_of(2, "SAME")};
  CHECK(sc::match(battery_code::encode("x", "SAME"), twins).outcome == sc::Outcome::kUnknown);
  CHECK(sc::maker_of(stacks[0], stacks[0].stack[0]) == "Pylontech" && sc::maker_of(stacks[1], stacks[1].stack[0]) == "Dyness");
}

void steps() {
  const std::vector<Battery> stacks = plant();
  sc::Session s;
  CHECK(s.stage() == sc::Stage::kClosed && !s.camera_wanted());
  s.start(1000);
  CHECK(s.stage() == sc::Stage::kStarting && s.camera_wanted() && s.seconds_left(1000) == 60);
  s.camera_running();
  CHECK(s.stage() == sc::Stage::kLooking);
  CHECK(s.seconds_left(1001) == 60 && s.seconds_left(2000) == 59 && s.seconds_left(60999) == 1 && s.seconds_left(61000) == 0);
  // a foreign code and an unknown label are told, and the view keeps looking
  CHECK(!s.told());
  CHECK(s.read("hello", stacks, 2000).outcome == sc::Outcome::kForeign);
  CHECK(s.stage() == sc::Stage::kLooking && s.told() && s.camera_wanted());
  CHECK(s.read(battery_code::encode("pylontech", "ZZZ"), stacks, 3000).outcome == sc::Outcome::kUnknown);
  CHECK(s.stage() == sc::Stage::kLooking && s.last().serial == "ZZZ");
  // a battery of the screen ends it; nothing read after that changes it
  CHECK(s.read(battery_code::encode("pylontech", "PPTBH0101"), stacks, 4000).outcome == sc::Outcome::kFound);
  CHECK(s.stage() == sc::Stage::kFound && !s.camera_wanted());
  CHECK(s.read("hello", stacks, 4100).outcome == sc::Outcome::kFound && s.stage() == sc::Stage::kFound);
  CHECK(!s.again(5000));   // a found battery is not looked for again
  s.tick(999999);
  CHECK(s.stage() == sc::Stage::kFound);

  // the time limit, counted from the start, even while the camera is still starting
  s.start(10000);
  s.tick(69999);
  CHECK(s.stage() == sc::Stage::kStarting);
  s.tick(70000);
  CHECK(s.stage() == sc::Stage::kTimedOut && !s.camera_wanted() && s.seconds_left(70000) == 0);
  s.camera_running();   // a camera that answers too late does not bring the view back
  CHECK(s.stage() == sc::Stage::kTimedOut);
  CHECK(s.read(battery_code::encode("pylontech", "PPTBH0101"), stacks, 70001).outcome != sc::Outcome::kFound);
  // looking again gives the whole time again and forgets the last code
  CHECK(s.again(80000) && s.stage() == sc::Stage::kStarting && !s.told() && s.seconds_left(80000) == 60);
  // a code read exactly at the limit is too late
  s.camera_running();
  s.read(battery_code::encode("pylontech", "PPTBH0101"), stacks, 140000);
  CHECK(s.stage() == sc::Stage::kTimedOut);

  // a camera that fails: off, with its reason, and it may be tried again
  s.start(0);
  s.camera_failed("no_sensor");
  CHECK(s.stage() == sc::Stage::kFailed && s.reason() == "no_sensor" && !s.camera_wanted());
  s.camera_failed("other");   // a second word does not replace the first
  CHECK(s.reason() == "no_sensor");
  CHECK(s.again(100) && s.stage() == sc::Stage::kStarting && s.reason().empty());
  // the person leaves: closed, whatever it was doing, and a late failure is not told
  s.close();
  CHECK(s.stage() == sc::Stage::kClosed && !s.camera_wanted());
  s.camera_failed("late");
  CHECK(s.stage() == sc::Stage::kClosed && s.reason().empty());
  CHECK(!s.again(200));
}

void picture() {
  // a 4 x 2 raw frame: two squares, (10, 20, 30, 40) and (100, 100, 100, 104)
  const std::uint8_t raw[8] = {10, 20, 100, 100, 30, 40, 100, 104};
  std::uint8_t grey[2] = {0, 0};
  sc::bayer_to_grey(raw, 4, 2, grey, false);
  CHECK(grey[0] == 25 && grey[1] == 101);
  sc::bayer_to_grey(raw, 4, 2, grey, true);
  CHECK(grey[0] == 101 && grey[1] == 25);
  // the whole sensor frame gives the size the view and the decoder use
  std::vector<std::uint8_t> frame(static_cast<std::size_t>(sc::kSensorWidth) * sc::kSensorHeight, 0);
  for (int y = 0; y < sc::kSensorHeight; ++y)
    for (int x = 0; x < sc::kSensorWidth; ++x) frame[static_cast<std::size_t>(y) * sc::kSensorWidth + x] = static_cast<std::uint8_t>(x < sc::kSensorWidth / 2 ? 0 : 255);
  std::vector<std::uint8_t> out(sc::kGreyBytes, 7);
  sc::bayer_to_grey(frame.data(), sc::kSensorWidth, sc::kSensorHeight, out.data(), true);
  CHECK(out[0] == 255 && out[sc::kGreyWidth - 1] == 0 && out[sc::kGreyBytes - 1] == 0);
  CHECK(sc::kGreyWidth == 644 && sc::kGreyHeight == 364 && sc::kGreyBytes == 644u * 364u);
  std::vector<std::uint8_t> back(sc::kGreyBytes, 7);
  sc::mirrored(out.data(), sc::kGreyWidth, sc::kGreyHeight, back.data());
  CHECK(back[0] == 0 && back[sc::kGreyWidth - 1] == 255);
  // the mean of the middle: half black, half white there too
  const int mean = sc::middle_mean(out.data(), sc::kGreyWidth, sc::kGreyHeight);
  CHECK(mean > 120 && mean < 135);
  std::vector<std::uint8_t> flat(100, 80);
  CHECK(sc::middle_mean(flat.data(), 10, 10) == 80);
  CHECK(sc::middle_mean(flat.data(), 1, 1) == 80);   // a picture of one point is its own middle
}

void exposure() {
  const sc::ExposureLimits limits;
  // inside the band nothing moves
  sc::Exposure e{500, 0};
  CHECK(sc::next_exposure(e, 110).lines == 500 && sc::next_exposure(e, 139).gain == 0 && sc::next_exposure(e, 81).lines == 500);
  // dark: longer, at most twice as long at once, never past the frame; then the gain
  e = sc::next_exposure({500, 0}, 55);
  CHECK(e.lines == 1000 && e.gain == 0);
  e = sc::next_exposure({500, 0}, 0);
  CHECK(e.lines == 1000);
  e = sc::next_exposure({1000, 0}, 20);
  CHECK(e.lines == limits.max_lines && e.gain == 0);
  e = sc::next_exposure(e, 20);
  CHECK(e.lines == limits.max_lines && e.gain == 8);
  e = sc::next_exposure({limits.max_lines, limits.max_gain}, 5);
  CHECK(e.gain == limits.max_gain);
  // bright: the gain goes first, then the exposure, at most halved at once, never under the shortest
  e = sc::next_exposure({limits.max_lines, 4}, 250);
  CHECK(e.gain == 0 && e.lines == limits.max_lines);
  e = sc::next_exposure({1000, 0}, 250);
  CHECK(e.lines == 500);
  e = sc::next_exposure({1000, 0}, 160);
  CHECK(e.lines == 687);
  e = sc::next_exposure({9, 0}, 255);
  CHECK(e.lines == limits.min_lines);
  // values out of range are brought back first
  e = sc::next_exposure({99999, -3}, 110);
  CHECK(e.lines == limits.max_lines && e.gain == 0);
  // it settles: from the darkest start a bright scene comes into the band in a few frames
  sc::Exposure walk{8, 0};
  int frames = 0;
  for (; frames < 40; ++frames) {
    const int seen = std::min(255, walk.lines / 4 + walk.gain);   // a scene where 440 lines give the mean wanted
    const sc::Exposure next = sc::next_exposure(walk, seen);
    if (next.lines == walk.lines && next.gain == walk.gain) break;
    walk = next;
  }
  CHECK(frames < 12 && walk.gain == 0 && walk.lines / 4 >= 80 && walk.lines / 4 <= 140);
}

void mailbox() {
  sc::Mailbox box;
  std::uint32_t known = 0;
  std::vector<std::uint8_t> out(6, 0);
  CHECK(!box.take_picture(known, out.data(), 3, 2));   // nothing posted
  const std::uint8_t one[6] = {1, 2, 3, 4, 5, 6};
  box.post_picture(one, 3, 2);
  CHECK(!box.take_picture(known, out.data(), 2, 3));   // another size is never copied
  CHECK(box.take_picture(known, out.data(), 3, 2) && out[5] == 6 && known == 1);
  CHECK(!box.take_picture(known, out.data(), 3, 2));   // already shown
  box.post_picture(one, 3, 2);
  box.post_picture(one, 3, 2);
  CHECK(box.take_picture(known, out.data(), 3, 2) && known == 3);   // only the newest counts
  // texts are given once, in order, and only the last few are kept
  std::string text;
  CHECK(!box.take_text(text));
  for (const char* t : {"a", "b", "c", "d", "e"}) box.post_text(t);
  CHECK(box.take_text(text) && text == "b");
  CHECK(box.take_text(text) && text == "c" && box.take_text(text) && box.take_text(text) && text == "e" && !box.take_text(text));
  box.clear();
  known = 0;
  CHECK(!box.take_picture(known, out.data(), 3, 2) && !box.take_text(text));
  // two tasks at once: every picture the drawing side copies is a whole one
  std::vector<std::uint8_t> big(sc::kGreyBytes);
  bool torn = false;
  std::atomic<bool> done{false};
  std::thread camera([&box, &done] {
    std::vector<std::uint8_t> frame(sc::kGreyBytes);
    for (int i = 0; i < 200; ++i) {
      std::fill(frame.begin(), frame.end(), static_cast<std::uint8_t>(i));
      box.post_picture(frame.data(), sc::kGreyWidth, sc::kGreyHeight);
      if (i % 50 == 0) box.post_text("code " + std::to_string(i));
    }
    done = true;
  });
  std::uint32_t seen = 0;
  int copies = 0, texts = 0;
  while (!done.load()) {
    if (box.take_picture(seen, big.data(), sc::kGreyWidth, sc::kGreyHeight)) {
      ++copies;
      if (std::count(big.begin(), big.end(), big[0]) != static_cast<long>(big.size())) torn = true;
    }
    std::string got;
    while (box.take_text(got)) ++texts;
    std::this_thread::yield();
  }
  camera.join();
  if (box.take_picture(seen, big.data(), sc::kGreyWidth, sc::kGreyHeight)) ++copies;   // the last one, if the loop ended before it
  std::string got;
  while (box.take_text(got)) ++texts;
  CHECK(!torn);
  CHECK(copies > 0 && seen == 200 && big[0] == 199);
  CHECK(texts == 4);
}

}  // namespace

int main() {
  matching();
  steps();
  picture();
  exposure();
  mailbox();
  FINISH("test_scan_model");
}
