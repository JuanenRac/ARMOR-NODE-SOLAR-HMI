// ARMOR-NODE-SOLAR-HMI host tests - what a battery says of itself: the total of its coulomb counter, the console of its bootloader, its serial number and the chip those tell.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include "check.hpp"
#include "battery_info.hpp"

using namespace armor::solar::battery;

static Identity battery(const char* model, const char* board, const char* serial) {
  Identity id;
  id.valid = true;
  id.model = model;
  id.board = board;
  id.serial = serial;
  return id;
}

int main() {
  // the total of the counter: the digits after the colon, nine at most, and -1 when there are none
  CHECK(parse_total_coul_mah("Total Coul: 50000 mAH") == 50000);
  CHECK(parse_total_coul_mah("Total Coul:1234567890123") == 123456789);
  CHECK(parse_total_coul_mah("Total Coul: abc") == -1);
  CHECK(parse_total_coul_mah("nothing here") == -1);

  // the console of a battery that stays in its bootloader
  CHECK(bootloader_text("Please updata again"));
  CHECK(bootloader_text("noise Updata is ready noise"));
  CHECK(bootloader_text("Updata error"));
  CHECK(!bootloader_text("Command completed") && !bootloader_text(""));

  // a serial number: 10 to 24 characters of letters, digits, - and _, with a digit among them
  CHECK(valid_serial("ABCDEFG1234"));
  CHECK(valid_serial("ABCDEF-1_2"));
  CHECK(!valid_serial("AB12"));
  CHECK(!valid_serial("ABCDEFGHIJK"));
  CHECK(!valid_serial("ABCDEFGH 1234"));
  CHECK(!valid_serial("ABCDEFGHIJKLMNOPQRSTUVWX1"));
  CHECK(valid_serial("ABCDEFGHIJKLMNOPQRSTUVW1"));

  // the models with the TM4C123 chip, whatever their case or separators
  CHECK(tm4c123_model("US2KBPL") && tm4c123_model("US2000B") && tm4c123_model("us-2000 plus") && tm4c123_model("US3000A") && tm4c123_model("US3000"));
  CHECK(!tm4c123_model("US3000C") && !tm4c123_model("US5000") && !tm4c123_model(""));

  // the chip: told from the model, the Board and the 8th and 9th characters of the serial number
  CHECK(chip_of(battery("US2000B", "", "")) == Chip::kTm4c123);
  CHECK(chip_of(Identity{}) == Chip::kUnknown);
  CHECK(chip_of(battery("US3000C", "", "short")) == Chip::kUnknown);
  CHECK(chip_of(battery("US3000C", "NF4.E2", "ABCDEFGE21234")) == Chip::kNewer);
  CHECK(chip_of(battery("UP5000", "NF4.E2", "ABCDEFGC31234")) == Chip::kNewer);
  CHECK(chip_of(battery("US3000C", "NF4.E2", "ABCDEFGXX1234")) == Chip::kUnknown);
  CHECK(chip_of(battery("US3000C", "", "ABCDEFGE21234")) == Chip::kUnknown);
  CHECK(chip_of(battery("US3000C", "", "ABCDEFGXX1234")) == Chip::kOlder);
  CHECK(chip_of(battery("US2000C", "ST1", "ABCDEFGXX1234")) == Chip::kOlder);
  CHECK(chip_of(battery("US3000C", "ST1", "ABCDEFGXX1234")) == Chip::kUnknown);
  CHECK(chip_of(battery("US5000", "", "ABCDEFGC21234")) == Chip::kOlder);
  CHECK(chip_of(battery("US5000", "NF4.E3", "ABCDEFGC21234")) == Chip::kUnknown);
  CHECK(chip_of(battery("US5000", "", "ABCDEFGC51234")) == Chip::kUnknown);
  CHECK(chip_of(battery("SOMETHING", "", "ABCDEFGXX1234")) == Chip::kUnknown);

  if (failures) return 1;
  std::printf("test_battery_info: %d checks, 0 failed\n", checks);
  return 0;
}
