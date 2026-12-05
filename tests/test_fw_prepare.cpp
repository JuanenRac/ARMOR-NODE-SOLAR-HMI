// ARMOR-NODE-SOLAR-HMI host tests - preparing a firmware update: the description is taken whole or not at all, "unknown" never passes, and the code has no way to send anything.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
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

  CHECK(fw::offered("a.bin") && !fw::offered("a.bin.armor-fw.json") && !fw::offered("a.part") && !fw::offered(".x") && !fw::offered(fw::kRecordName));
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
  FINISH("test_fw_prepare");
}
