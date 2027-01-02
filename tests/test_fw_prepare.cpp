// ARMOR-NODE-SOLAR-HMI host tests - preparing a firmware update: the description is taken whole or not at all, "unknown" never passes, and the code has no way to send anything.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <fstream>
#include <iterator>
#include <string>

#include "check.hpp"
#include "fw_prepare.hpp"

using namespace armor::solarhmi;

int main() {
  const std::string hash(64, 'a');
  const std::string tail = ",\"version\":\"2.0\",\"size\":4,\"sha256\":\"" + hash + "\"}";
  const std::string good = "{\"schema\":1,\"kind\":\"battery\",\"models\":[\"pylontech-up2500\"],\"chips\":[\"newer\"]" + tail;
  fw::Manifest manifest;
  CHECK(fw::parse_manifest(good, manifest) && manifest.size == 4 && manifest.chips.size() == 1);
  for (const std::string& bad : {std::string("{"), std::string("[]"), "{\"schema\":2,\"kind\":\"battery\",\"models\":[\"m\"]" + tail, "{\"schema\":1,\"kind\":\"battery\",\"models\":[]" + tail,
                                 "{\"schema\":1,\"kind\":\"inverter\",\"models\":[\"m\"],\"chips\":[\"c\"]" + tail, "{\"schema\":1,\"kind\":\"battery\",\"models\":[\"m\"],\"extra\":1" + tail,
                                 "{\"schema\":1,\"kind\":\"battery\",\"models\":[\"m\"],\"version\":\"2\",\"size\":0,\"sha256\":\"" + hash + "\"}",
                                 "{\"schema\":1,\"kind\":\"battery\",\"models\":[\"m\"],\"version\":\"2\",\"size\":4,\"sha256\":\"" + std::string(64, 'A') + "\"}",
                                 good + std::string(fw::kMaxManifest, ' ')})
    CHECK(!fw::parse_manifest(bad, manifest));

  fw::Reading file;
  file.size = 4;
  file.sha256 = hash;
  const fw::Equipment row{"battery", "n/d/1", "Pylontech UP2500", "1.0", "newer", true};
  CHECK(!fw::prepared(fw::compatibility(file, row)));   // no description: nothing is known
  CHECK(fw::parse_manifest(good, file.manifest));
  file.description = fw::Description::kValid;
  CHECK(fw::prepared(fw::compatibility(file, row)));
  for (const fw::Equipment& other : {fw::Equipment{"inverter", "x", row.model, "1.0", "newer", true}, fw::Equipment{"battery", "x", "US3000", "1.0", "newer", true},
                                     fw::Equipment{"battery", "x", row.model, "2.0", "newer", true}, fw::Equipment{"battery", "x", row.model, "1.0", "older", true},
                                     fw::Equipment{"battery", "x", row.model, "1.0", "unknown", true}, fw::Equipment{"battery", "x", row.model, "", "newer", true},
                                     fw::Equipment{"battery", "x", row.model, "1.0", "newer", false}})
    CHECK(!fw::prepared(fw::compatibility(file, other)));
  file.sha256 = std::string(64, 'b');
  CHECK(!fw::prepared(fw::compatibility(file, row)));

  {   // the entries of a folder of an exFAT card as the directory gives them: long names, folders, descriptions and files whose size cannot be read
    std::vector<fw::File> files;
    fw::FolderCount root, firmware;
    fw::take_entry("/firmware", "Pylontech US5000 V1.9 long name.bin", false, true, 524288, files, firmware);
    fw::take_entry("/firmware", "Pylontech US5000 V1.9 long name.bin.armor-fw.json", false, true, 300, files, firmware);
    fw::take_entry("", "System Volume Information", true, false, 0, files, root);
    fw::take_entry("", "inverter.hex", false, true, 1000, files, root);
    fw::take_entry("", "._inverter.hex", false, true, 4096, files, root);
    fw::take_entry("", "broken.bin", false, false, 0, files, root);
    CHECK(files.size() == 2 && files[0].name == "/firmware/Pylontech US5000 V1.9 long name.bin" && files[0].size == 524288 && files[1].name == "/inverter.hex");
    CHECK(firmware.seen == 2 && firmware.offered == 1 && firmware.refused == 1);
    CHECK(root.seen == 4 && root.folders == 1 && root.offered == 1 && root.refused == 1 && root.unreadable == 1);
    fw::FolderCount many;
    for (int i = 0; i < 80; ++i) fw::take_entry("", "f" + std::to_string(i) + ".bin", false, true, 1, files, many);
    CHECK(files.size() == fw::kMaxFiles && many.seen == 80 && many.offered == fw::kMaxFiles - 2 && many.over == 80 - (fw::kMaxFiles - 2));
  }
  {   // a folder /firmware that holds only folders with the binaries: the folders are kept to be gone into, hidden ones and the one of Windows are not
    std::vector<fw::File> files;
    std::vector<std::string> folders;
    fw::FolderCount count;
    fw::take_entry("/firmware", "US5000", true, false, 0, files, count, &folders);
    fw::take_entry("/firmware", "Voltronic 11 kW", true, false, 0, files, count, &folders);
    fw::take_entry("/firmware", ".Trashes", true, false, 0, files, count, &folders);
    fw::take_entry("", "System Volume Information", true, false, 0, files, count, &folders);
    fw::take_entry("/firmware", "bad:name", true, false, 0, files, count, &folders);
    CHECK(files.empty() && folders.size() == 2 && folders[0] == "US5000" && folders[1] == "Voltronic 11 kW" && count.folders == 5);
    CHECK(fw::parent("/firmware/US5000") == "/firmware" && fw::parent("/firmware").empty() && fw::parent("").empty());
    CHECK(fw::folder_ok("") && fw::folder_ok("/firmware/US5000") && !fw::folder_ok("/firmware/..") && !fw::folder_ok("firmware"));
  }
  CHECK(fw::offered("a.bin") &&!fw::offered("a.bin.armor-fw.json") && !fw::offered("a.part") && !fw::offered(".x") && !fw::offered(fw::kRecordName));
  CHECK(fw::manifest_names("/f.v/a.bin").size() == 2 && fw::manifest_names("/f.v/a.bin")[1] == "/f.v/a.armor-fw.json" && fw::manifest_names("/f.v/a").size() == 1);

  Snapshot snapshot;
  snapshot.inverters.push_back({});
  snapshot.inverters[0].node = "s";
  snapshot.inverters[0].device = "inv";
  snapshot.inverters[0].facts = {{"x_firmware", "00072.70", ""}, {"x_serial", "SECRET", ""}};
  const std::vector<fw::Equipment> rows = fw::inventory(snapshot, true);
  CHECK(rows.size() == 1 && rows[0].version == "00072.70" && rows[0].fresh && !fw::inventory(snapshot, false)[0].fresh);
  const std::string line = fw::record_line(file, rows);
  CHECK(line.find("\"sent\":false") != std::string::npos && line.find("SECRET") == std::string::npos && line.find('\n') == std::string::npos);

  // nothing in the preparation can reach a network, a serial port, a bus or the flash
  for (const char* name : {"/core/fw_prepare.hpp", "/main/fw_files.cpp", "/main/fw_files.hpp"}) {
    std::ifstream source(std::string(SOURCE_ROOT) + name);
    const std::string text((std::istreambuf_iterator<char>(source)), std::istreambuf_iterator<char>());
    CHECK(!text.empty());
    for (const char* forbidden : {"esp_http", "esp_ota", "esp_partition", "uart_", "twai_", "usb_host", "socket", "esp_tls", "link.hpp", "mqtt"}) CHECK(text.find(forbidden) == std::string::npos);
  }
  {   // the chip comes from the facts of the node as a word: the description matches it by name or by "newer"
    CHECK(fw::chip_name({{"x_chip", "@x_chip_newer", ""}}) == "N32G455VEL7" && fw::chip_name({{"x_chip", "@x_chip_older", ""}}) == "STM32F107");
    CHECK(fw::chip_name({{"x_chip", "GD32F305", ""}}) == "GD32F305" && fw::chip_name({}).empty() && fw::chip_name({{"x_chip", "@value_on", ""}}).empty());
    fw::Equipment said = row;
    said.chip = fw::chip_name({{"x_chip", "@x_chip_newer", ""}});
    bool chip_passes = false;
    for (const fw::Check& check : fw::compatibility(file, said)) chip_passes = chip_passes || (std::string(check.id) == "chip" && check.result == fw::Result::kPass);
    CHECK(chip_passes);
  }
  FINISH("test_fw_prepare");
}
