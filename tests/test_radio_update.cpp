// ARMOR-NODE-SOLAR-HMI host tests - the update of the radio chip (ESP32-C6) from the screen: when it is warned about and offered, the proof of the image before anything is sent, and every
// step of the update against a double of the link, with cuts at each of them.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#include <cstdint>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "../core/demo_plant.hpp"
#include "../core/radio_about.hpp"
#include "../core/radio_image.hpp"
#include "../core/radio_update.hpp"
#include "../core/web_api.hpp"
#include "../core/web_board.hpp"
#include "../core/web_data.hpp"
#include "check.hpp"

using namespace armor::solarhmi;
using radio::Step;

namespace {

// An image as ESP-IDF writes it, enough for every check: the header with its chip, the description with its version, and filler.
std::vector<std::uint8_t> make_image(std::size_t size, std::uint16_t chip = radio::kChipEsp32C6, const char* version = "3.1.0") {
  std::vector<std::uint8_t> data(size, 0);
  for (std::size_t i = 0; i < size; ++i) data[i] = static_cast<std::uint8_t>(i * 7 + 3);
  data[0] = radio::kImageMagic;
  data[12] = static_cast<std::uint8_t>(chip & 0xFF);
  data[13] = static_cast<std::uint8_t>(chip >> 8);
  const std::uint32_t magic = radio::kDescriptionMagic;
  for (int k = 0; k < 4; ++k) data[radio::kDescriptionAt + k] = static_cast<std::uint8_t>(magic >> (8 * k));
  for (std::size_t k = 0; k < 32; ++k) data[radio::kVersionAt + k] = 0;
  for (std::size_t k = 0; version[k] != '\0' && k < 31; ++k) data[radio::kVersionAt + k] = static_cast<std::uint8_t>(version[k]);
  return data;
}

std::string sha_of(const std::vector<std::uint8_t>& data) {
  armor::hash::Sha256 sha;
  sha.update(data.data(), data.size());
  return radio::hex_of(sha.finish());
}

// The link to the C6, with a cut wherever the test asks for one.
struct FakeLink : radio::Link {
  bool answers_version = true;
  std::uint32_t running[3] = {2, 3, 2};
  bool begin_ok = true, end_ok = true, activate_ok = true;
  int fail_write_at = -1;   // the number of the write that fails
  int writes = 0, begins = 0, ends = 0, activates = 0;
  std::vector<std::uint8_t> received;
  std::vector<std::string> calls;

  bool version(std::uint32_t out[3]) override {
    calls.push_back("version");
    if (!answers_version) return false;
    for (int i = 0; i < 3; ++i) out[i] = running[i];
    return true;
  }
  bool begin() override {
    calls.push_back("begin");
    ++begins;
    return begin_ok;
  }
  bool write(const std::uint8_t* data, std::size_t size) override {
    if (writes++ == fail_write_at) return false;
    received.insert(received.end(), data, data + size);
    return true;
  }
  bool end() override {
    calls.push_back("end");
    ++ends;
    return end_ok;
  }
  bool activate() override {
    calls.push_back("activate");
    ++activates;
    return activate_ok;
  }
};

struct Notes : radio::Watcher {
  std::vector<Step> steps;
  std::size_t last_sent = 0;
  bool went_back = false;
  void at(const radio::Progress& progress) override {
    if (progress.sent < last_sent) went_back = true;
    last_sent = progress.sent;
    if (steps.empty() || steps.back() != progress.step) steps.push_back(progress.step);
  }
};

}  // namespace

int main() {
  // ---- the warning and the offer ----
  CHECK(radio::should_warn("major"));
  for (const char* state : {"minor", "patch", "match", "none", "not_started", "no_answer"}) CHECK(!radio::should_warn(state));
  // the verdict of the web pages and the warning of the screen agree: 3.1.0 against the 2.3.2 the C6 came with is a major difference
  CHECK(radio::should_warn(web::radio_verdict(3, 1, 0, 2, 3, 2)));
  CHECK(!radio::should_warn(web::radio_verdict(3, 1, 0, 3, 1, 2)));
  const radio::Pinned pinned_demo{"3.1.0", 1000, "0000000000000000000000000000000000000000000000000000000000000000", "radio-c6-3.1.0.bin"};
  CHECK(radio::may_offer("major", "2.3.2", pinned_demo));
  CHECK(radio::may_offer("no_answer", "", pinned_demo));      // asked again by the update itself
  CHECK(radio::may_offer("not_started", "", pinned_demo));
  CHECK(!radio::may_offer("match", "3.1.0", pinned_demo));    // already that image
  CHECK(!radio::may_offer("none", "", pinned_demo));          // a build with no radio
  CHECK(!radio::may_offer("major", "2.3.2", radio::Pinned{}));  // no image fixed in the build

  // the image fixed in this build is one the screen can offer, with a name of the card and a hash of the right shape
  CHECK(radio::kImage.size > radio::kSmallest);
  CHECK(std::string(radio::kImage.sha256).size() == 64);
  CHECK(std::string(radio::kImage.sha256).find_first_not_of("0123456789abcdef") == std::string::npos);
  CHECK(std::string(radio::kImage.version) == "3.1.0");
  CHECK(std::string(radio::kImage.file) == "radio-c6-3.1.0.bin");
  CHECK(radio::may_offer("major", "2.3.2", radio::kImage));

  // the image the Wi-Fi build embeds is the one fixed here, byte for byte, and a whole update of it goes through against a C6 of the factory (2.3.2)
  {
    std::ifstream file(std::string(SOURCE_ROOT) + "/solar_wifi/radio_c6/prebuilt/" + radio::kImage.file, std::ios::binary);
    CHECK(file.good());
    const std::vector<std::uint8_t> embedded((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    CHECK(embedded.size() == radio::kImage.size);
    CHECK(sha_of(embedded) == radio::kImage.sha256);
    CHECK(radio::check_image(embedded.data(), embedded.size(), radio::kImage) == radio::ImageError::kNone);
    FakeLink link;
    const radio::Progress p = radio::run(link, embedded.data(), embedded.size(), radio::kImage, nullptr);
    CHECK(p.step == Step::kDone);
    CHECK(link.received == embedded);
    CHECK(link.activates == 0);   // a C6 of 2.3.2 sets the slot to start at the end, it has no activate
  }

  // ---- the proof of the image ----
  const std::vector<std::uint8_t> image = make_image(5000);
  const std::string sha = sha_of(image);
  const radio::Pinned pinned{"3.1.0", image.size(), sha.c_str(), "radio-c6-3.1.0.bin"};
  CHECK(radio::check_image(image.data(), image.size(), pinned) == radio::ImageError::kNone);
  CHECK(radio::image_version(image.data(), image.size()) == "3.1.0");
  CHECK(radio::check_image(image.data(), image.size(), radio::Pinned{}) == radio::ImageError::kNoImage);
  CHECK(radio::check_image(image.data(), image.size() - 1, pinned) == radio::ImageError::kSize);
  CHECK(radio::check_image(nullptr, image.size(), pinned) == radio::ImageError::kSize);
  std::vector<std::uint8_t> changed = image;
  changed[4000] ^= 0x01;   // one bit anywhere
  CHECK(radio::check_image(changed.data(), changed.size(), pinned) == radio::ImageError::kHash);
  // a hash fixed for a file that is not an image for the C6 is refused all the same
  const std::vector<std::uint8_t> for_p4 = make_image(5000, 0x0012);
  const std::string sha_p4 = sha_of(for_p4);
  CHECK(radio::check_image(for_p4.data(), for_p4.size(), radio::Pinned{"3.1.0", for_p4.size(), sha_p4.c_str(), ""}) == radio::ImageError::kChip);
  std::vector<std::uint8_t> not_image = image;
  not_image[0] = 0x00;
  const std::string sha_not = sha_of(not_image);
  CHECK(radio::check_image(not_image.data(), not_image.size(), radio::Pinned{"3.1.0", not_image.size(), sha_not.c_str(), ""}) == radio::ImageError::kHeader);
  const std::vector<std::uint8_t> older = make_image(5000, radio::kChipEsp32C6, "2.3.2");
  const std::string sha_older = sha_of(older);
  CHECK(radio::check_image(older.data(), older.size(), radio::Pinned{"3.1.0", older.size(), sha_older.c_str(), ""}) == radio::ImageError::kVersion);
  std::vector<std::uint8_t> no_description = image;
  no_description[radio::kDescriptionAt] = 0;
  const std::string sha_nd = sha_of(no_description);
  CHECK(radio::check_image(no_description.data(), no_description.size(), radio::Pinned{"3.1.0", no_description.size(), sha_nd.c_str(), ""}) == radio::ImageError::kDescription);
  CHECK(std::string(radio::image_error_word(radio::ImageError::kHash)) == "radio_bad_hash");
  CHECK(std::string(radio::image_error_word(radio::ImageError::kChip)) == "radio_bad_image");

  // ---- the update: a C6 with 2.3.2 (no activate call), the whole image in pieces ----
  {
    FakeLink link;
    Notes notes;
    const radio::Progress p = radio::run(link, image.data(), image.size(), pinned, &notes);
    CHECK(p.step == Step::kDone);
    CHECK(p.reason.empty());
    CHECK(p.sent == image.size());
    CHECK(link.received == image);
    CHECK(link.writes == static_cast<int>((image.size() + radio::kChunk - 1) / radio::kChunk));
    CHECK(link.begins == 1 && link.ends == 1 && link.activates == 0);
    CHECK(!notes.went_back);
    CHECK((notes.steps == std::vector<Step>{Step::kChecking, Step::kAsking, Step::kBegin, Step::kWriting, Step::kEnding, Step::kDone}));
  }
  // a C6 from 2.6.0 on is told to start the image
  {
    FakeLink link;
    link.running[0] = 2;
    link.running[1] = 6;
    link.running[2] = 0;
    const radio::Progress p = radio::run(link, image.data(), image.size(), pinned, nullptr, 700);
    CHECK(p.step == Step::kDone);
    CHECK(link.activates == 1);
    CHECK(link.writes == static_cast<int>((image.size() + 699) / 700));
    CHECK(link.calls.back() == "activate");
  }
  // a C6 that does not say its version is still updated and asked to start it; a refusal of that call does not fail it (an old one does not know it)
  {
    FakeLink link;
    link.answers_version = false;
    link.activate_ok = false;
    const radio::Progress p = radio::run(link, image.data(), image.size(), pinned, nullptr);
    CHECK(p.step == Step::kDone);
    CHECK(link.activates == 1);
  }
  // a C6 that already runs that version is not touched
  {
    FakeLink link;
    link.running[0] = 3;
    link.running[1] = 1;
    link.running[2] = 0;
    const radio::Progress p = radio::run(link, image.data(), image.size(), pinned, nullptr);
    CHECK(p.step == Step::kFailed && p.reason == "radio_not_needed");
    CHECK(link.begins == 0 && link.received.empty());
  }
  // a wrong image never reaches the link: not even its version is asked
  {
    FakeLink link;
    const radio::Progress p = radio::run(link, changed.data(), changed.size(), pinned, nullptr);
    CHECK(p.step == Step::kFailed && p.reason == "radio_bad_hash");
    CHECK(link.calls.empty() && link.writes == 0);
  }
  // the C6 refuses to begin: nothing written, nothing closed
  {
    FakeLink link;
    link.begin_ok = false;
    const radio::Progress p = radio::run(link, image.data(), image.size(), pinned, nullptr);
    CHECK(p.step == Step::kFailed && p.reason == "radio_begin");
    CHECK(link.writes == 0 && link.ends == 0 && link.activates == 0);
  }
  // a cut in the middle of the writing: the session is closed so the C6 drops the half image, and nothing is set to start
  for (int cut : {0, 1, 3}) {
    FakeLink link;
    link.fail_write_at = cut;
    const radio::Progress p = radio::run(link, image.data(), image.size(), pinned, nullptr);
    CHECK(p.step == Step::kFailed && p.reason == "radio_write");
    CHECK(p.sent == static_cast<std::size_t>(cut) * radio::kChunk);
    CHECK(link.ends == 1 && link.activates == 0);
    CHECK(link.calls.back() == "end");
  }
  // the C6 finds the image bad at the end: not started
  {
    FakeLink link;
    link.end_ok = false;
    link.running[0] = 3;
    link.running[1] = 0;
    link.running[2] = 7;
    const radio::Progress p = radio::run(link, image.data(), image.size(), pinned, nullptr);
    CHECK(p.step == Step::kFailed && p.reason == "radio_end");
    CHECK(link.activates == 0);
  }
  // a C6 that knows the call and refuses it: failed, the screen does not restart
  {
    FakeLink link;
    link.running[0] = 3;
    link.running[1] = 0;
    link.running[2] = 7;
    link.activate_ok = false;
    const radio::Progress p = radio::run(link, image.data(), image.size(), pinned, nullptr);
    CHECK(p.step == Step::kFailed && p.reason == "radio_activate");
  }
  CHECK(radio::needs_activate(std::vector<std::uint32_t>{2, 6, 0}.data()));
  CHECK(radio::needs_activate(std::vector<std::uint32_t>{3, 1, 0}.data()));
  CHECK(!radio::needs_activate(std::vector<std::uint32_t>{2, 5, 9}.data()));
  CHECK(!radio::needs_activate(std::vector<std::uint32_t>{2, 3, 2}.data()));
  CHECK(std::string(radio::step_name(Step::kWriting)) == "writing");

  // ---- the web: the route of the order and what the board says of the update ----
  CHECK(web::route_of("/api/v1/radio/update") == web::Route::kRadioUpdate);
  web::Board board;
  board.radio.state = "major";
  board.radio.host = "3.1.0";
  board.radio.coprocessor = "2.3.2";
  board.radio.image = "3.1.0";
  board.radio.offer = true;
  board.radio.update = "writing";
  board.radio.sent = 2048;
  board.radio.total = 5000;
  const std::string text = web::board_json(board);
  CHECK(text.find("\"image\":\"3.1.0\"") != std::string::npos);
  CHECK(text.find("\"offer\":true") != std::string::npos);
  CHECK(text.find("\"update\":\"writing\"") != std::string::npos);
  CHECK(text.find("\"sent\":2048") != std::string::npos);

  // ---- the demonstration shows the warning too, marked as an example, and never offers the update ----
  bool warned = false, matched = false;
  for (std::uint32_t s = 0; s < static_cast<std::uint32_t>(demo::kCycleS); s += demo::kStepS) {
    const web::Radio r = demo::radio_at(s);
    CHECK(r.demo);
    CHECK(!r.offer);
    CHECK(r.host == "3.1.0");
    if (radio::should_warn(r.state)) warned = true;
    if (r.state == "match") matched = true;
  }
  CHECK(warned && matched);
  const web::Radio shown = demo::radio_at(80);   // the warning phase
  CHECK(shown.state == "major" && shown.coprocessor == "2.3.2");
  CHECK(web::board_json(web::Board{}).find("\"demo\":false") != std::string::npos);

  // ---- the block of the radio chip on About ----
  CHECK(radio::compat_word("match") == "radio_compat_ok" && radio::compat_word("patch") == "radio_compat_ok");
  CHECK(radio::compat_word("minor") == "radio_state_minor");
  CHECK(radio::compat_word("major") == "radio_compat_major");
  CHECK(radio::compat_word("none").empty() && radio::compat_word("not_started").empty() && radio::compat_word("no_answer").empty());
  CHECK(radio::link_word("none", true).empty());
  CHECK(radio::link_word("not_started", true) == "radio_state_not_started" && radio::link_word("no_answer", false) == "radio_state_no_answer");
  CHECK(radio::link_word("match", true) == "radio_link_joined" && radio::link_word("major", false) == "radio_link_none");
  {
    const std::string dash = radio::kUnknown;
    const char* names[] = {"about_chip", "radio_fact_firmware", "radio_fact_host", "radio_fact_compat", "radio_fact_image", "radio_fact_transport", "radio_fact_mac", "radio_fact_link"};
    // no radio in this build: the eight lines, every value a dash, none a word
    const std::vector<radio::Fact> none = radio::about_facts(web::Radio{}, "F4:12:FA:00:00:01", true);
    CHECK(none.size() == 8);
    for (std::size_t i = 0; i < none.size() && i < 8; ++i) CHECK(none[i].name == names[i] && none[i].value == dash && !none[i].word);
    // a C6 of another major version, joined to a network
    web::Radio major;
    major.state = "major";
    major.coprocessor = "2.3.2";
    major.host = "3.1.0";
    major.image = "3.1.0";
    const std::vector<radio::Fact> facts = radio::about_facts(major, "F4:12:FA:00:00:01", true);
    CHECK(facts.size() == 8);
    for (std::size_t i = 0; i < facts.size() && i < 8; ++i) CHECK(facts[i].name == names[i]);
    if (facts.size() == 8) {
      CHECK(facts[0].value == "ESP32-C6" && facts[1].value == "2.3.2" && facts[2].value == "3.1.0");
      CHECK(facts[3].word && facts[3].value == "radio_compat_major");
      CHECK(facts[4].value == "3.1.0" && facts[5].value == "SDIO" && facts[6].value == "F4:12:FA:00:00:01");
      CHECK(facts[7].word && facts[7].value == "radio_link_joined");
    }
    // not started yet: what is not known is a dash, what is known stays
    web::Radio waiting;
    waiting.state = "not_started";
    waiting.host = "3.1.0";
    const std::vector<radio::Fact> early = radio::about_facts(waiting, "", false);
    if (early.size() == 8) {
      CHECK(early[1].value == dash && early[2].value == "3.1.0" && early[3].value == dash && !early[3].word);
      CHECK(early[4].value == dash && early[6].value == dash);   // no image in this build, no address read
      CHECK(early[7].word && early[7].value == "radio_state_not_started");
    }
    // the web pages carry the same block
    web::BoardFacts board;
    board.radio = facts;
    const std::string json = web::about_json(board);
    CHECK(json.find("\"radio\":[{\"name\":\"about_chip\",\"value\":\"ESP32-C6\",\"word\":false}") != std::string::npos);
    CHECK(json.find("{\"name\":\"radio_fact_compat\",\"value\":\"radio_compat_major\",\"word\":true}") != std::string::npos);
    CHECK(web::about_json(web::BoardFacts{}).find("\"radio\":[]") != std::string::npos);
  }

  FINISH("test_radio_update");
}
