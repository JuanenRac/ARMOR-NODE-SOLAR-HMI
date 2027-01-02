// ARMOR-NODE-SOLAR-HMI - the settings in flash (see store.hpp). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include "store.hpp"

#include <mutex>
#include <string>

#include "bootloader_random.h"
#include "esp_log.h"
#include "esp_partition.h"
#include "esp_random.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "node_store.hpp"
#include "secret_seal.hpp"

namespace armor::solarhmi::store {
namespace {

constexpr const char* TAG = "solar-store";
constexpr const char* kSpace = "solarhmi";
constexpr std::size_t kMaxStored = kMaxStoredText;   // a full configuration (two networks, a public address) is past 2000 bytes
constexpr std::size_t kMaxBlob = 3072;

seal::Key g_key{};
bool g_ready = false;

bool load_key() {
  const esp_partition_t* part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS_KEYS, nullptr);
  if (part == nullptr) return false;
  std::uint8_t record[seal::kRecordBytes];
  if (esp_partition_read(part, 0, record, sizeof record) != ESP_OK) return false;
  if (seal::parse_key_record(record, sizeof record, g_key)) return true;
  random_bytes(g_key.data(), g_key.size());
  const auto made = seal::key_record(g_key);
  return esp_partition_erase_range(part, 0, part->size) == ESP_OK && esp_partition_write(part, 0, made.data(), made.size()) == ESP_OK;
}

// The stored text with its sealed values opened; false when there is none.
bool read_text(const char* name, std::string& out, bool& bad) {
  bad = false;
  if (!g_ready) return false;
  nvs_handle_t handle = 0;
  if (nvs_open(kSpace, NVS_READONLY, &handle) != ESP_OK) return false;
  std::size_t size = 0;
  std::string stored;
  bool found = nvs_get_str(handle, name, nullptr, &size) == ESP_OK && size > 1 && size <= kMaxStored;
  if (found) {
    stored.resize(size);
    found = nvs_get_str(handle, name, stored.data(), &size) == ESP_OK;
    stored.resize(size > 0 ? size - 1 : 0);
  }
  nvs_close(handle);
  if (!found) return false;
  if (seal::open_json(g_key, stored, out) == seal::Open::kBad) {
    ESP_LOGE(TAG, "the stored %s cannot be opened with the key of this board", name);
    bad = true;
    return false;
  }
  return true;
}

bool write_text(const char* name, const std::string& plain) {
  if (!g_ready) return false;
  const std::string stored = seal::seal_json(g_key, plain, [](std::uint8_t* nonce) { random_bytes(nonce, seal::kNonceBytes); });
  if (stored.size() >= kMaxStored) {
    ESP_LOGE(TAG, "%s is %u bytes sealed, more than the flash keeps in one value: not saved", name, static_cast<unsigned>(stored.size()));
    return false;
  }
  nvs_handle_t handle = 0;
  if (nvs_open(kSpace, NVS_READWRITE, &handle) != ESP_OK) return false;
  const bool ok = nvs_set_str(handle, name, stored.c_str()) == ESP_OK && nvs_commit(handle) == ESP_OK;
  nvs_close(handle);
  return ok;
}

PinRecord unopenable() {
  PinRecord record;
  record.set = true;
  record.iterations = 1;   // no digits give the digest of zeros
  return record;
}

}  // namespace

void random_bytes(std::uint8_t* out, std::size_t size) {
  static std::mutex one;   // the screen, the console and the web access ask from their own tasks
  std::lock_guard<std::mutex> guard(one);
  bootloader_random_enable();   // this chip has no radio of its own to feed its generator, and the screen uses no analogue input
  esp_fill_random(out, size);
  bootloader_random_disable();
}

bool start() {
  esp_err_t error = nvs_flash_init();
  if (error == ESP_ERR_NVS_NO_FREE_PAGES || error == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    if (nvs_flash_erase() == ESP_OK) error = nvs_flash_init();
  }
  g_ready = error == ESP_OK && load_key();
  if (!g_ready) ESP_LOGE(TAG, "the settings cannot be used: nothing will be saved");
  return g_ready;
}

PanelConfig load_config() {
  std::string text;
  bool bad = false;
  return read_text("config", text, bad) ? read_config(text) : PanelConfig{};
}

bool save_config(const PanelConfig& config) { return write_text("config", config_json(config)); }

PinRecord load_pin() {
  std::string text;
  bool bad = false;
  if (!read_text("pin", text, bad)) return bad ? unopenable() : PinRecord{};
  PinRecord record;
  return read_pin(text, record) ? record : unopenable();
}

bool save_pin(const PinRecord& record) { return write_text("pin", pin_json(record)); }

auth::UserStore load_web_account() {
  auth::UserStore users;
  std::string text;
  bool bad = false;
  if (read_text("web_users", text, bad) && !users.from_json(text)) users.clear();
  return users;
}

bool save_web_account(const auth::UserStore& users) { return write_text("web_users", users.to_json()); }

std::string load_slot_record(const std::string& label) {
  std::string text;
  bool bad = false;
  return read_text(("slot_" + label).c_str(), text, bad) ? text : std::string();
}

bool save_slot_record(const std::string& label, const std::string& text) { return write_text(("slot_" + label).c_str(), text); }

bool forget() {
  if (!g_ready) return false;
  // the settings, the history of the orders, the book of the service mode and what the checker keeps
  bool ok = true;
  for (const char* space : {static_cast<const char*>(kSpace), "orders", "service", "checker"}) {
    nvs_handle_t handle = 0;
    if (nvs_open(space, NVS_READWRITE, &handle) != ESP_OK) {
      ok = false;
      continue;
    }
    ok = nvs_erase_all(handle) == ESP_OK && nvs_commit(handle) == ESP_OK && ok;
    nvs_close(handle);
  }
  return ok;
}

}  // namespace armor::solarhmi::store

// The certificate of the web access and its key (main/tls_cert.cpp, shared with the field nodes). The key is sealed like the passwords; both are erased with the settings.
namespace armor::store {
namespace {
bool secret_blob(const char* key) { return std::string_view(key) == "tls_key"; }
}  // namespace

bool blob_read(const char* key, std::string& out) {
  namespace own = armor::solarhmi::store;
  if (!own::g_ready) return false;
  nvs_handle_t handle = 0;
  if (nvs_open(own::kSpace, NVS_READONLY, &handle) != ESP_OK) return false;
  std::size_t size = 0;
  std::string stored;
  bool found = nvs_get_blob(handle, key, nullptr, &size) == ESP_OK && size > 0 && size <= own::kMaxBlob;
  if (found) {
    stored.resize(size);
    found = nvs_get_blob(handle, key, stored.data(), &size) == ESP_OK;
  }
  nvs_close(handle);
  if (!found) return false;
  if (!secret_blob(key)) {
    out = std::move(stored);
    return true;
  }
  return seal::is_sealed(stored) && seal::open_value(own::g_key, stored, key, out) == seal::Open::kOpened;
}

bool blob_write(const char* key, const std::string& value) {
  namespace own = armor::solarhmi::store;
  if (!own::g_ready) return false;
  std::string stored = value;
  if (secret_blob(key)) {
    std::uint8_t nonce[seal::kNonceBytes];
    own::random_bytes(nonce, sizeof nonce);
    stored = seal::seal_value(own::g_key, nonce, key, value);
  }
  if (stored.size() > own::kMaxBlob) return false;
  nvs_handle_t handle = 0;
  if (nvs_open(own::kSpace, NVS_READWRITE, &handle) != ESP_OK) return false;
  const bool ok = nvs_set_blob(handle, key, stored.data(), stored.size()) == ESP_OK && nvs_commit(handle) == ESP_OK;
  nvs_close(handle);
  return ok;
}

}  // namespace armor::store
