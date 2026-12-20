// ARMOR-NODE-SOLAR-HMI host tests - the update of the radio chip (ESP32-C6) from the screen: when it is warned about and offered, the proof of the image before anything is sent, and every
// step of the update against a double of the link, with cuts at each of them.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <cstdint>
#include <string>
#include <vector>

#include "../core/demo_plant.hpp"
#include "../core/radio_about.hpp"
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
  // ---- the card of the microSD card: what the screen offers ----
  // A key made only for these tests (its private half is not anywhere in the repository); the key of the releases is never used here.
  const std::uint8_t kTestKey[32] = {0x9c, 0xa0, 0xda, 0x86, 0x72, 0x6d, 0x82, 0x82, 0xce, 0x4e, 0x07, 0x19, 0xdf, 0x6d, 0x1f, 0x4d,
                                     0xb2, 0x90, 0x2b, 0xdf, 0xe7, 0x86, 0x32, 0xac, 0x48, 0x90, 0xd0, 0xb9, 0xa8, 0xe3, 0x8e, 0x27};
  const std::string kCardSha = "0ccbebe457cb46a35665fe14df6ac3eb1f494dea1965f6cb7c2610bcf2071847";
  const std::string kCardSig =
      "49d619eed751a34097a3c866f9c48a6518be23fc8903799d3abff760370a20dfe53385fa4b31e53c9a04104971b72452119cca342e91c5cb35fc66d5d85eed0c";
  const std::string kOtherBoardSig =
      "6e8f6a2d795d442a6fa03517b8387f81b93716d746ec19d4b89654d9258320b37c4a3153c8e782a53c93f057135f4b25783d392a3370548f9a3ae8c1a19d3603";
  const auto card_text = [&](const std::string& version, const std::string& sha, const std::string& signature, const std::string& file = "radio-c6-3.2.0.bin",
                             const std::string& project = "armor-solar-radio-c6", const std::string& board = "esp32c6", long size = 5000) {
    return "{\"project\":\"" + project + "\",\"board\":\"" + board + "\",\"version\":\"" + version + "\",\"sha256\":\"" + sha + "\",\"size\":" + std::to_string(size) + ",\"file\":\"" + file +
           "\",\"signature\":\"" + signature + "\"}";
  };
  radio::Card card;
  CHECK(radio::parse_card(card_text("3.2.0", kCardSha, kCardSig), card));
  CHECK(card.version == "3.2.0" && card.size == 5000 && card.file == "radio-c6-3.2.0.bin" && card.sha256 == kCardSha);
  // a card that is not exactly of this shape is no card
  radio::Card none;
  CHECK(!radio::parse_card("", none) && !radio::parse_card("not json", none) && !radio::parse_card("[]", none) && !radio::parse_card(std::string(3000, ' '), none));
  CHECK(!radio::parse_card(card_text("3.2.0", kCardSha, kCardSig, "radio-c6-3.2.0.bin", "other-project"), none));
  CHECK(!radio::parse_card(card_text("3.2.0", kCardSha, kCardSig, "radio-c6-3.2.0.bin", "armor-solar-radio-c6", "esp32c3"), none));
  CHECK(!radio::parse_card(card_text("three", kCardSha, kCardSig), none));
  CHECK(!radio::parse_card(card_text("3.2.0", kCardSha.substr(1), kCardSig), none));
  CHECK(!radio::parse_card(card_text("3.2.0", "0CCBEBE457CB46A35665FE14DF6AC3EB1F494DEA1965F6CB7C2610BCF2071847", kCardSig), none));   // capitals: the hash is written in lower case
  CHECK(!radio::parse_card(card_text("3.2.0", kCardSha, kCardSig.substr(2)), none));
  CHECK(!radio::parse_card(card_text("3.2.0", kCardSha, kCardSig, "../radio.bin"), none) && !radio::parse_card(card_text("3.2.0", kCardSha, kCardSig, "a/b.bin"), none));
  CHECK(!radio::parse_card(card_text("3.2.0", kCardSha, kCardSig, ".hidden"), none) && !radio::parse_card(card_text("3.2.0", kCardSha, kCardSig, ""), none));
  CHECK(!radio::parse_card(card_text("3.2.0", kCardSha, kCardSig, "radio-c6-3.2.0.bin", "armor-solar-radio-c6", "esp32c6", 0), none));
  CHECK(!radio::parse_card(card_text("3.2.0", kCardSha, kCardSig, "radio-c6-3.2.0.bin", "armor-solar-radio-c6", "esp32c6", 3 * 1024 * 1024), none));

  // a valid signature and a newer version: ready
  using radio::Verdict;
  CHECK(radio::judge(card, "3.1.0", kTestKey) == Verdict::kReady);
  CHECK(radio::judge(card, "2.3.2", kTestKey) == Verdict::kReady);
  CHECK(radio::judge(card, "3.1.9", kTestKey) == Verdict::kReady);
  // the same version, a newer one and an older card are never offered
  CHECK(radio::judge(card, "3.2.0", kTestKey) == Verdict::kNotNewer);
  CHECK(radio::judge(card, "3.2.1", kTestKey) == Verdict::kNotNewer);
  CHECK(radio::judge(card, "4.0.0", kTestKey) == Verdict::kNotNewer);
  // a C6 that does not say its version, or says something that is not a version: nothing to compare with
  CHECK(radio::judge(card, "", kTestKey) == Verdict::kUnknownRunning && radio::judge(card, "unknown", kTestKey) == Verdict::kUnknownRunning);
  // the signature is judged first, whatever the version
  CHECK(radio::judge(card, "3.2.0", kTestKey) != Verdict::kBadSignature);
  {
    radio::Card bad = card;
    bad.version = "3.3.0";   // a signed card whose version was raised by hand: the signature covers the version
    CHECK(radio::judge(bad, "3.1.0", kTestKey) == Verdict::kBadSignature);
    bad = card;
    bad.sha256[0] = bad.sha256[0] == '0' ? '1' : '0';
    CHECK(radio::judge(bad, "3.1.0", kTestKey) == Verdict::kBadSignature);
    bad = card;
    bad.signature = kOtherBoardSig;   // the signature of the same image made for another chip
    CHECK(radio::judge(bad, "3.1.0", kTestKey) == Verdict::kBadSignature);
    bad = card;
    bad.signature[10] = bad.signature[10] == 'a' ? 'b' : 'a';
    CHECK(radio::judge(bad, "3.1.0", kTestKey) == Verdict::kBadSignature);
    bad = card;
    bad.board = "esp32c3";
    CHECK(radio::judge(bad, "3.1.0", kTestKey) == Verdict::kBadCard);
    bad = card;
    bad.signature = std::string(128, '0');
    CHECK(radio::judge(bad, "3.1.0", kTestKey) == Verdict::kBadSignature);
    bad = card;
    bad.signature = std::string(128, 'z');
    CHECK(radio::judge(bad, "3.1.0", kTestKey) == Verdict::kBadSignature);
    bad = card;
    bad.version = "3.2.0|3.9.9";   // a part that could be read as another part
    CHECK(radio::judge(bad, "3.1.0", kTestKey) == Verdict::kBadSignature);
  }
  // the key of the releases is the one the screen uses: a card signed with the test key is not accepted by it
  CHECK(radio::judge(card, "3.1.0") == Verdict::kBadSignature);
  CHECK(std::string(radio::verdict_word(Verdict::kReady)).empty() && std::string(radio::verdict_word(Verdict::kBadSignature)) == "sign" && std::string(radio::verdict_word(Verdict::kNotNewer)) == "same" &&
        std::string(radio::verdict_word(Verdict::kUnknownRunning)) == "unknown" && std::string(radio::verdict_word(Verdict::kBadCard)) == "bad");

  // the offer needs a radio and a card that was judged ready
  CHECK(radio::may_offer("major", true) && radio::may_offer("match", true) && radio::may_offer("no_answer", true));
  CHECK(!radio::may_offer("major", false));   // no card, no signature, nothing newer: never
  CHECK(!radio::may_offer("none", true));     // a build with no radio

  // the image of the card: the same bytes the card signed (size, hash, chip and the version inside)
  {
    std::vector<std::uint8_t> signed_image = make_image(5000, radio::kChipEsp32C6, "3.2.0");
    CHECK(sha_of(signed_image) == kCardSha);   // the fixture and the test build the same bytes
    const radio::Pinned from_card = radio::pinned_of(card);
    CHECK(radio::check_image(signed_image.data(), signed_image.size(), from_card) == radio::ImageError::kNone);
    // an image whose version inside is not the card's (the card was copied beside another image) is refused before anything is sent
    const std::vector<std::uint8_t> other = make_image(5000, radio::kChipEsp32C6, "3.1.5");
    CHECK(radio::check_image(other.data(), other.size(), from_card) == radio::ImageError::kHash);
    // the whole update of the image of the card against a C6 of the factory (2.3.2), and the refusal when the C6 already runs it
    FakeLink link;
    const radio::Progress done = radio::run(link, signed_image.data(), signed_image.size(), from_card, nullptr);
    CHECK(done.step == Step::kDone && link.received == signed_image && link.activates == 0);
    FakeLink same;
    same.running[0] = 3; same.running[1] = 2; same.running[2] = 0;
    const radio::Progress equal = radio::run(same, signed_image.data(), signed_image.size(), from_card, nullptr);
    CHECK(equal.step == Step::kFailed && equal.reason == "radio_not_needed" && same.begins == 0 && same.received.empty());
    FakeLink newer;
    newer.running[0] = 3; newer.running[1] = 4; newer.running[2] = 1;
    const radio::Progress older = radio::run(newer, signed_image.data(), signed_image.size(), from_card, nullptr);
    CHECK(older.step == Step::kFailed && older.reason == "radio_not_needed" && newer.begins == 0);
    FakeLink silent;
    silent.answers_version = false;   // a C6 that does not say its version is never written
    const radio::Progress unknown = radio::run(silent, signed_image.data(), signed_image.size(), from_card, nullptr);
    CHECK(unknown.step == Step::kFailed && unknown.reason == "radio_card_unknown" && silent.begins == 0 && silent.received.empty());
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
  // a C6 that does not say its version is never written: there is nothing to say the image is newer than
  {
    FakeLink link;
    link.answers_version = false;
    const radio::Progress p = radio::run(link, image.data(), image.size(), pinned, nullptr);
    CHECK(p.step == Step::kFailed && p.reason == "radio_card_unknown");
    CHECK(link.begins == 0 && link.received.empty() && link.activates == 0);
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
  board.radio.card = "ready";
  board.radio.offer = true;
  board.radio.update = "writing";
  board.radio.sent = 2048;
  board.radio.total = 5000;
  const std::string text = web::board_json(board);
  CHECK(text.find("\"image\":\"3.1.0\"") != std::string::npos);
  CHECK(text.find("\"card\":\"ready\"") != std::string::npos);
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
