// ARMOR-NODE-SOLAR-HMI - what the checker keeps in flash (ESP-IDF, NVS).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include "tester_store.hpp"

#include <vector>

#include "nvs.h"

namespace armor::solarhmi::tester::store {
namespace {

constexpr const char* kNamespace = "checker";
constexpr std::size_t kMostText = 6000;   // a thresholds file is about 2 KB and a report about 2 KB: a value above this is not ours

std::string get(const char* key) {
  nvs_handle_t handle;
  if (nvs_open(kNamespace, NVS_READONLY, &handle) != ESP_OK) return "";
  std::size_t size = 0;
  std::string out;
  if (nvs_get_str(handle, key, nullptr, &size) == ESP_OK && size > 1 && size <= kMostText) {
    std::vector<char> buffer(size);
    if (nvs_get_str(handle, key, buffer.data(), &size) == ESP_OK) out.assign(buffer.data());
  }
  nvs_close(handle);
  return out;
}

bool put(const char* key, const std::string& text) {
  if (text.size() >= kMostText) return false;
  nvs_handle_t handle;
  if (nvs_open(kNamespace, NVS_READWRITE, &handle) != ESP_OK) return false;
  const bool ok = nvs_set_str(handle, key, text.c_str()) == ESP_OK && nvs_commit(handle) == ESP_OK;
  nvs_close(handle);
  return ok;
}

}  // namespace

std::string load_thresholds_text() { return get("thresholds"); }
bool save_thresholds_text(const std::string& text) { return put("thresholds", text); }

Thresholds load_thresholds(std::vector<std::string>* problems) {
  Thresholds t;
  std::string text = load_thresholds_text();
  if (text.empty()) {
    save_thresholds_text(default_thresholds_json());   // the first time: write the defaults so that they can be read and edited
    return t;
  }
  tester::load_thresholds(text, t, problems);
  return t;
}

bool save_report(const std::string& kind, const std::string& text, const std::string& json) {
  const std::string base = kind == "inverter" ? "rep_inv" : "rep_bat";
  return put((base + "_t").c_str(), text) && put((base + "_j").c_str(), json);
}
std::string load_report_text(const std::string& kind) { return get(kind == "inverter" ? "rep_inv_t" : "rep_bat_t"); }
std::string load_report_json(const std::string& kind) { return get(kind == "inverter" ? "rep_inv_j" : "rep_bat_j"); }

std::string load_choice(const std::string& kind) { return get(kind == "inverter" ? "sel_inv" : "sel_bat"); }
void save_choice(const std::string& kind, const std::string& value) {
  if (load_choice(kind) != value) put(kind == "inverter" ? "sel_inv" : "sel_bat", value);
}

}  // namespace armor::solarhmi::tester::store
