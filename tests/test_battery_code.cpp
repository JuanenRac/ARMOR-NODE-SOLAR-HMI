// ARMOR-NODE-SOLAR-HMI host tests - the code in the QR of a battery label (core/battery_code.hpp): the vectors of tests/battery_code_vectors.json, which tests/test_labels.js checks the
// encoder of the web page against too, the round trip of every byte, and the codes it refuses.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <fstream>
#include <sstream>
#include <string>

#include "battery_code.hpp"
#include "check.hpp"
#include "json.hpp"

using namespace armor::solarhmi;

namespace {

std::string read_file(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  std::ostringstream text;
  text << in.rdbuf();
  return text.str();
}

}  // namespace

int main() {
  armor::json::Value vectors;
  CHECK(armor::json::parse(read_file(std::string(SOURCE_ROOT) + "/tests/battery_code_vectors.json"), vectors));
  const armor::json::Value* encode = vectors.get("encode");
  const armor::json::Value* decode = vectors.get("decode");
  const armor::json::Value* reject = vectors.get("reject");
  const armor::json::Value* brands = vectors.get("brand_id");
  CHECK(encode != nullptr && decode != nullptr && reject != nullptr && brands != nullptr);
  if (encode == nullptr || decode == nullptr || reject == nullptr || brands == nullptr) FINISH("test_battery_code");
  CHECK(encode->items.size() >= 10 && reject->items.size() >= 10);

  // the same text as the web page, and back
  for (const armor::json::Value& v : encode->items) {
    const std::string brand = v.string_or("brand", ""), serial = v.string_or("serial", ""), code = v.string_or("code", "");
    CHECK(battery_code::encode(brand, serial) == code);
    const auto back = battery_code::decode(code);
    CHECK(back && back->brand == brand && back->serial == serial);
    if (battery_code::encode(brand, serial) != code) std::printf("  encode %s %s -> %s\n", brand.c_str(), serial.c_str(), battery_code::encode(brand, serial).c_str());
  }
  for (const armor::json::Value& v : decode->items) {
    const auto back = battery_code::decode(v.string_or("code", ""));
    CHECK(back && back->brand == v.string_or("brand", "") && back->serial == v.string_or("serial", ""));
  }
  for (const armor::json::Value& v : reject->items) {
    CHECK(v.is_string() && !battery_code::decode(v.text));
    if (battery_code::decode(v.text)) std::printf("  taken: %s\n", v.text.c_str());
  }
  for (const armor::json::Value& v : brands->items) CHECK(battery_code::brand_id(v.string_or("maker", "")) == v.string_or("brand", ""));

  // every byte survives the round trip, and only the printable ones but ':' '%' and the space stay as they are
  std::string every;
  for (int b = 1; b < 256; ++b) every += static_cast<char>(b);
  const std::string code = battery_code::encode("pylontech", every);
  CHECK(code.size() == battery_code::kPrefix.size() + 10 + (255 - 92) * 3 + 92);
  for (const char c : code) CHECK(c > 0x20 && c < 0x7F);
  CHECK(code.find(' ') == std::string::npos && code.find(':', battery_code::kPrefix.size() + 10) == std::string::npos);
  std::string short_one(every.substr(0, 64));
  auto back = battery_code::decode(battery_code::encode("pylontech", short_one));
  CHECK(back && back->serial == short_one);
  back = battery_code::decode(battery_code::encode(std::string(1, '\0'), "x"));
  CHECK(back && back->brand == std::string(1, '\0'));

  // the limits of a field and the escapes it refuses
  CHECK(battery_code::decode("ARMOR-BAT:pylontech:" + std::string(64, 'A')));
  CHECK(!battery_code::decode("ARMOR-BAT:pylontech:" + std::string(65, 'A')));
  std::string escaped;
  for (int i = 0; i < 65; ++i) escaped += "%41";
  CHECK(!battery_code::decode("ARMOR-BAT:pylontech:" + escaped));
  CHECK(!battery_code::decode(std::string("ARMOR-BAT:pylontech:a\xff", 22)));
  CHECK(!battery_code::decode(std::string("ARMOR-BAT:pylon\0tech:a", 22)));
  CHECK(!battery_code::decode("ARMOR-BAT:pylontech:%2"));
  CHECK(battery_code::decode("ARMOR-BAT:pylontech:%25")->serial == "%");

  // what can be printed as a code the screen takes back: a field longer than the limit, or an empty one, is not
  CHECK(battery_code::encodable("pylontech", std::string(64, 'A')));
  CHECK(!battery_code::encodable("pylontech", std::string(65, 'A')));
  CHECK(!battery_code::encodable(std::string(65, 'p'), "A"));
  CHECK(!battery_code::encodable("", "A") && !battery_code::encodable("pylontech", ""));
  for (const armor::json::Value& v : encode->items) CHECK(battery_code::encodable(v.string_or("brand", ""), v.string_or("serial", "")));
  // the code of a slot sticker: the vectors the web page is held to as well, the limits of its fields and that it is never taken for a battery label
  const armor::json::Value* slots = vectors.get("slot_encode");
  const armor::json::Value* slot_reject = vectors.get("slot_reject");
  CHECK(slots != nullptr && slot_reject != nullptr);
  if (slots == nullptr || slot_reject == nullptr) FINISH("test_battery_code");
  CHECK(slots->items.size() >= 4 && slot_reject->items.size() >= 10);
  for (const armor::json::Value& v : slots->items) {
    const std::string node = v.string_or("node", ""), device = v.string_or("device", ""), code = v.string_or("code", "");
    const int position = static_cast<int>(v.number_or("position", 0));
    CHECK(battery_code::slot_encodable(node, device, position));
    CHECK(battery_code::slot_encode(node, device, position) == code);
    const auto back = battery_code::slot_decode(code);
    CHECK(back && back->node == node && back->device == device && back->position == position);
    CHECK(!battery_code::decode(code));
  }
  for (const armor::json::Value& v : slot_reject->items) {
    CHECK(v.is_string() && !battery_code::slot_decode(v.text));
    if (battery_code::slot_decode(v.text)) std::printf("  slot taken: %s\n", v.text.c_str());
  }
  CHECK(!battery_code::slot_decode(battery_code::encode("pylontech", "PPT1")));
  CHECK(battery_code::slot_decode("ARMOR-SLOT:" + std::string(64, 'a') + ":battery-1:16"));
  CHECK(!battery_code::slot_decode("ARMOR-SLOT:" + std::string(65, 'a') + ":battery-1:16"));
  CHECK(!battery_code::slot_encodable("solar-1", "battery-1", 0) && !battery_code::slot_encodable("solar-1", "battery-1", 17));
  CHECK(!battery_code::slot_encodable("Solar-1", "battery-1", 4) && !battery_code::slot_encodable("", "battery-1", 4) && !battery_code::slot_encodable("solar-1", "", 4));
  for (int position = battery_code::kSlotMin; position <= battery_code::kSlotMax; ++position) {
    const auto back = battery_code::slot_decode(battery_code::slot_encode("solar-1", "battery-3", position));
    CHECK(back && back->position == position && back->device == "battery-3");
  }
  FINISH("test_battery_code");
}
