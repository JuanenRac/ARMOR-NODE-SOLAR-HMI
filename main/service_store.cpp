// ARMOR-NODE-SOLAR-HMI - what the battery service mode keeps in flash (ESP-IDF, NVS). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include "service_store.hpp"

#include <vector>

#include "nvs.h"

namespace armor::solarhmi::service_store {
namespace {

constexpr const char* kNamespace = "service";
constexpr const char* kKey = "book";
constexpr std::size_t kMost = 16384;   // four sessions and a short outbox are about 10 KB; more is not ours (and would crowd the settings out of their 48 KB)

}  // namespace

std::string load() {
  nvs_handle_t handle;
  if (nvs_open(kNamespace, NVS_READONLY, &handle) != ESP_OK) return std::string();
  std::size_t size = 0;
  std::string out;
  if (nvs_get_blob(handle, kKey, nullptr, &size) == ESP_OK && size > 1 && size <= kMost) {
    std::vector<char> buffer(size);
    if (nvs_get_blob(handle, kKey, buffer.data(), &size) == ESP_OK) out.assign(buffer.data(), size);
  }
  nvs_close(handle);
  return out;
}

bool save(const std::string& json) {
  if (json.size() > kMost) return false;
  nvs_handle_t handle;
  if (nvs_open(kNamespace, NVS_READWRITE, &handle) != ESP_OK) return false;
  esp_err_t err = json.empty() ? nvs_erase_key(handle, kKey) : nvs_set_blob(handle, kKey, json.data(), json.size());
  if (err == ESP_ERR_NVS_NOT_FOUND && json.empty()) err = ESP_OK;
  const bool ok = err == ESP_OK && nvs_commit(handle) == ESP_OK;
  nvs_close(handle);
  return ok;
}

}  // namespace armor::solarhmi::service_store
