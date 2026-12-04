// ARMOR-NODE-SOLAR-HMI - the download and the installation of an update (see ota.hpp). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#include "ota.hpp"

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <memory>
#include <mutex>

#include "esp_app_desc.h"
#include "esp_attr.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_heap_caps.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mbedtls/sha256.h"
#include "sdkconfig.h"
#include "release_check.hpp"
#include "server_pin.hpp"
#include "update_confirm.hpp"
#include "update_policy.hpp"

namespace armor::solarhmi::ota {

bool memory_low() {
  return release_check::memory_low(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT), heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
}

bool wait_for_memory() {
  for (int waited = 0; memory_low(); ++waited) {
    if (waited >= release_check::kMemoryWaits) return false;
    ESP_LOGW("solar-ota", "update: little internal memory left (%u bytes, largest block %u): waiting before the connection",
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)), static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)));
    vTaskDelay(pdMS_TO_TICKS(release_check::kMemoryWaitMs));
  }
  return true;
}

namespace {

constexpr const char* TAG = "solar-ota";
constexpr std::size_t kChunk = 4096;

// Written by the task that installs, read by whoever draws: three plain numbers, so that nobody waits for the other.
std::atomic<int> g_phase{0};
std::atomic<std::uint32_t> g_done{0};
std::atomic<std::uint32_t> g_total{0};

// ---- the watch ----
std::atomic<std::uint32_t> g_started_ms{0};
std::atomic<std::uint32_t> g_moved_ms{0};
std::atomic<std::uint32_t> g_given_up_ms{0};
std::atomic<bool> g_given_up{false};
constexpr std::uint32_t kStalledMark = 0x57A11EDu;
RTC_NOINIT_ATTR std::uint32_t g_stalled_mark;   // kept over the restart the watch makes, not over a power cut

std::uint32_t now_ms() { return static_cast<std::uint32_t>(esp_timer_get_time() / 1000); }
void moved() { g_moved_ms.store(now_ms()); }

// Where an install is and what memory is left, in the log: what a serial capture of a failed update needs.
void note(const char* where) {
  ESP_LOGI(TAG, "update: %s | %u bytes | internal free %u, largest %u, largest DMA %u | stack left %u", where, static_cast<unsigned>(g_done.load()),
           static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)), static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
           static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_DMA)),
           static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
}

// Runs every second in the timer's task, so it works even when the install, or the screen, is stuck waiting.
void watch(void*) {
  if (g_given_up.load()) {
    if (static_cast<std::uint32_t>(now_ms() - g_given_up_ms.load()) >= update_progress::kShownMs) {
      // A restart runs the shutdown handlers first, and the one of the radio talks to the ESP32-C6: if that link is what is stuck, the restart never returns. A task of
      // its own stops the chip then.
      xTaskCreate(
          [](void*) {
            vTaskDelay(pdMS_TO_TICKS(15000));
            ESP_LOGE(TAG, "update: the restart did not return, stopping the chip");
            abort();
          },
          "restart-guard", 3072, nullptr, configMAX_PRIORITIES - 2, nullptr);
      esp_restart();
    }
    return;
  }
  if (!update_progress::given_up(g_started_ms.load(), g_moved_ms.load(), now_ms())) return;
  ESP_LOGE(TAG, "update: given up after %u bytes, nothing moved or it took too long; restarting with the version that runs", static_cast<unsigned>(g_done.load()));
  g_stalled_mark = kStalledMark;
  g_given_up_ms.store(now_ms());
  g_given_up.store(true);
}

esp_timer_handle_t g_watch = nullptr;

// Back to idle on every way out of an install.
struct Tracked {
  Tracked() {
    g_done.store(0);
    g_total.store(0);
    g_phase.store(static_cast<int>(update_progress::Phase::kDownload));
    g_started_ms.store(now_ms());
    moved();
    if (g_watch == nullptr) {
      esp_timer_create_args_t args{};
      args.callback = &watch;
      args.name = "update-watch";
      if (esp_timer_create(&args, &g_watch) != ESP_OK) ESP_LOGW(TAG, "update: no watch");
    }
    if (g_watch != nullptr) esp_timer_start_periodic(g_watch, 1000 * 1000);
  }
  ~Tracked() {
    if (g_given_up.load()) return;   // the watch goes on to the restart
    if (g_watch != nullptr) esp_timer_stop(g_watch);
    g_phase.store(static_cast<int>(update_progress::Phase::kIdle));
  }
};

#if CONFIG_ESP32P4_SELECTS_REV_LESS_V3
constexpr bool kRevision3 = false;
#else
constexpr bool kRevision3 = true;
#endif
#if CONFIG_SOLAR_LCD_PANEL_OLD
constexpr bool kOldPanel = true;
#else
constexpr bool kOldPanel = false;
#endif
#if CONFIG_SOLAR_WIFI
constexpr bool kWifi = true;
#else
constexpr bool kWifi = false;
#endif

std::mutex g_one;   // the screen, the console and the web can all ask: two installs would write the same slot

// What follows a whole image written to `target`: the checks of core/update_policy.hpp and, only when they pass, the order to start it.
std::string accept(const esp_partition_t* target, esp_ota_handle_t handle, const unsigned char (&digest)[32], ImageFacts facts, bool uploaded) {
  g_phase.store(static_cast<int>(update_progress::Phase::kVerify));
  moved();
  note("verify");
  if (esp_ota_end(handle) != ESP_OK) return "image_invalid";

  esp_app_desc_t description{};
  if (esp_ota_get_partition_description(target, &description) != ESP_OK) return "image_invalid";
  const esp_app_desc_t* running = esp_app_get_description();
  facts.hash = server_pin::to_hex(digest, sizeof digest);
  facts.project = description.project_name;
  facts.running_project = running->project_name;
  facts.version = description.version;
  facts.running_version = running->version;
  facts.board = board_name(kRevision3, kOldPanel, kWifi);
  const std::string reason = uploaded ? upload_refusal(facts) : refusal(facts);
  if (!reason.empty()) return reason;   // the slot was written but is never set to start
  if (g_given_up.load()) return "stalled";
  if (esp_ota_set_boot_partition(target) != ESP_OK) return "ota_boot";
  ESP_LOGI(TAG, "version %s will start at the next restart", description.version);
  return "";
}

// Opens an address and follows the redirects GitHub makes when a release file is asked for (to objects.githubusercontent.com and the like): at most three, https only, and only to
// the hosts core/release_check.hpp allows. Anything else is an answer that is not taken. `failure` says why nothing was opened ("no_answer", "low_memory", "missing").
esp_http_client_handle_t open(const std::string& first, std::int64_t& length, std::string& failure) {
  failure.clear();
  std::string url = first;
  for (int hop = 0; hop < 4; ++hop) {
    esp_http_client_config_t config{};
    config.url = url.c_str();
    config.timeout_ms = 15000;
    config.crt_bundle_attach = esp_crt_bundle_attach;
    config.disable_auto_redirect = true;
    config.buffer_size = release_check::header_buffer_size(heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    config.buffer_size_tx = release_check::kRequestBuffer;   // the address of a redirect of GitHub does not fit the default 512 bytes
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == nullptr) {
      failure = release_check::fetch_failure(false, false, 0, memory_low());
      ESP_LOGW(TAG, "update: no client for the connection (%s)", failure.c_str());
      return nullptr;
    }
    const esp_err_t opened = esp_http_client_open(client, 0);
    if (opened != ESP_OK) {
      failure = release_check::fetch_failure(true, false, 0, memory_low());
      ESP_LOGW(TAG, "update: the connection did not open (%s, %s)", esp_err_to_name(opened), failure.c_str());
      esp_http_client_cleanup(client);
      return nullptr;
    }
    length = esp_http_client_fetch_headers(client);
    moved();   // each answer of a redirect counts as moving
    const int status = esp_http_client_get_status_code(client);
    if (status == 200) return client;
    char* location = nullptr;
    const bool redirect = status == 301 || status == 302 || status == 303 || status == 307 || status == 308;
    if (redirect && esp_http_client_get_header(client, "Location", &location) == ESP_OK && location != nullptr && release_check::redirect_allowed(location)) {
      url = location;
      esp_http_client_cleanup(client);
      continue;
    }
    failure = release_check::fetch_failure(true, true, status, false);
    ESP_LOGW(TAG, "update: the server answered %d (%s)", status, failure.c_str());
    esp_http_client_cleanup(client);
    return nullptr;
  }
  failure = "no_answer";
  return nullptr;
}

// `open`, with a pause and another try when the fault is one that can pass (no answer, little memory): GitHub, the radio or the memory may only be busy for a moment.
esp_http_client_handle_t open_retrying(const std::string& url, std::int64_t& length, std::string& failure) {
  wait_for_memory();
  for (int attempt = 0; attempt < release_check::kFetchAttempts; ++attempt) {
    esp_http_client_handle_t client = open(url, length, failure);
    if (client != nullptr) return client;
    ESP_LOGW(TAG, "update: try %d of %d failed: %s", attempt + 1, release_check::kFetchAttempts, failure.c_str());
    if (!release_check::worth_retrying(failure) || attempt + 1 >= release_check::kFetchAttempts) break;
    note("retry");
    vTaskDelay(pdMS_TO_TICKS(release_check::retry_wait_ms(attempt)));
    moved();
    wait_for_memory();
  }
  return nullptr;
}

struct Text {
  std::string body;
  std::string failure;   // "" when the file was read; otherwise why not
};

// A small text file next to the image.
Text text_of(const std::string& url) {
  std::int64_t length = 0;
  Text text;
  esp_http_client_handle_t client = open_retrying(url, length, text.failure);
  if (client == nullptr) return text;
  char buffer[256];
  int total = 0;
  while (total < static_cast<int>(sizeof buffer)) {
    const int got = esp_http_client_read(client, buffer + total, static_cast<int>(sizeof buffer) - total);
    if (got <= 0) break;
    total += got;
  }
  esp_http_client_cleanup(client);
  text.body.assign(buffer, static_cast<std::size_t>(total));
  return text;
}

}  // namespace

std::string install(const std::string& url) {
  if (g_given_up.load()) return "stalled";
  const std::unique_lock<std::mutex> only(g_one, std::try_to_lock);
  if (!only.owns_lock()) return "busy";
  const Tracked tracked;
  note("start");
  ImageFacts facts;
  // A file that could not be read is told as such (no answer, little memory, not there); "no_published_hash" and "no_signature" mean the file came and says nothing usable.
  const Text hash_file = text_of(url + ".sha256");
  if (!hash_file.failure.empty()) return release_check::asset_reason(hash_file.failure, "hash");
  facts.published = published_hash(hash_file.body);
  if (facts.published.empty()) return "no_published_hash";
  const Text signature_file = text_of(url + ".sig2");
  if (!signature_file.failure.empty()) return release_check::asset_reason(signature_file.failure, "sig");
  facts.signature = signature_file.body;
  if (facts.signature.empty()) return "no_signature";

  const esp_partition_t* target = esp_ota_get_next_update_partition(nullptr);
  if (target == nullptr) return "no_slot";
  std::int64_t length = 0;
  std::string image_failure;
  esp_http_client_handle_t client = open_retrying(url, length, image_failure);
  if (client == nullptr) return release_check::asset_reason(image_failure, "image");
  if (length > static_cast<std::int64_t>(target->size)) {
    esp_http_client_cleanup(client);
    return "too_big";
  }
  g_total.store(update_progress::total_of(length));
  esp_ota_handle_t handle = 0;
  note("image answered");
  // Each part of the slot is erased just before it is written: erasing all of it at once (6 MB) keeps the flash busy for a long time in one go.
  if (esp_ota_begin(target, OTA_WITH_SEQUENTIAL_WRITES, &handle) != ESP_OK) {
    esp_http_client_cleanup(client);
    return "ota_begin";
  }
  std::unique_ptr<char[]> chunk(new char[kChunk]);
  mbedtls_sha256_context sha;
  mbedtls_sha256_init(&sha);
  mbedtls_sha256_starts(&sha, 0);
  std::size_t total = 0;
  std::string error;
  while (true) {
    const int got = esp_http_client_read(client, chunk.get(), static_cast<int>(kChunk));
    if (got < 0) { error = "cut"; break; }
    if (got == 0) {
      if (!esp_http_client_is_complete_data_received(client)) error = "cut";
      break;
    }
    total += static_cast<std::size_t>(got);
    if (total > target->size) { error = "too_big"; break; }
    mbedtls_sha256_update(&sha, reinterpret_cast<const unsigned char*>(chunk.get()), static_cast<std::size_t>(got));
    if (esp_ota_write(handle, chunk.get(), static_cast<std::size_t>(got)) != ESP_OK) { error = "ota_write"; break; }
    g_done.store(static_cast<std::uint32_t>(total));
    moved();
    if (total / (256u * 1024u) != (total - static_cast<std::size_t>(got)) / (256u * 1024u)) note("download");
    if (g_given_up.load()) { error = "stalled"; break; }
    vTaskDelay(1);   // the screen and the touch get their turn between two pieces
  }
  unsigned char digest[32];
  mbedtls_sha256_finish(&sha, digest);
  mbedtls_sha256_free(&sha);
  esp_http_client_cleanup(client);
  if (!error.empty()) {
    esp_ota_abort(handle);
    return error;
  }
  return accept(target, handle, digest, facts, false);
}

std::string install_upload(std::size_t length, const std::string& signature, const Receive& receive) {
  if (g_given_up.load()) return "stalled";
  const std::unique_lock<std::mutex> only(g_one, std::try_to_lock);
  if (!only.owns_lock()) return "busy";
  ImageFacts facts;
  facts.signature = signature;
  if (facts.signature.empty()) return "no_signature";
  const esp_partition_t* target = esp_ota_get_next_update_partition(nullptr);
  if (target == nullptr) return "no_slot";
  if (length < kMinImageBytes) return "image_invalid";
  if (length > target->size) return "too_big";
  const Tracked tracked;
  note("upload");
  g_total.store(static_cast<std::uint32_t>(length));
  esp_ota_handle_t handle = 0;
  if (esp_ota_begin(target, OTA_WITH_SEQUENTIAL_WRITES, &handle) != ESP_OK) return "ota_begin";
  std::unique_ptr<char[]> chunk(new char[kChunk]);
  mbedtls_sha256_context sha;
  mbedtls_sha256_init(&sha);
  mbedtls_sha256_starts(&sha, 0);
  std::size_t total = 0;
  std::string error;
  while (total < length) {
    const int got = receive(chunk.get(), std::min(kChunk, length - total));
    if (got < 0) { error = got == kSlow ? "stalled" : "cut"; break; }
    if (got == 0) {
      if (g_given_up.load()) { error = "stalled"; break; }
      continue;
    }
    if (total == 0 && static_cast<unsigned char>(chunk[0]) != 0xE9) { error = "image_invalid"; break; }   // the first byte of an image of this chip
    mbedtls_sha256_update(&sha, reinterpret_cast<const unsigned char*>(chunk.get()), static_cast<std::size_t>(got));
    if (esp_ota_write(handle, chunk.get(), static_cast<std::size_t>(got)) != ESP_OK) { error = "ota_write"; break; }
    total += static_cast<std::size_t>(got);
    g_done.store(static_cast<std::uint32_t>(total));
    moved();
    if (g_given_up.load()) { error = "stalled"; break; }
    vTaskDelay(1);
  }
  unsigned char digest[32];
  mbedtls_sha256_finish(&sha, digest);
  mbedtls_sha256_free(&sha);
  if (!error.empty()) {
    esp_ota_abort(handle);
    return error;
  }
  return accept(target, handle, digest, facts, true);
}

update_progress::Progress progress() {
  return {static_cast<update_progress::Phase>(g_phase.load()), g_done.load(), g_total.load(), g_given_up.load()};
}

bool last_install_stalled() {
  const bool stalled = g_stalled_mark == kStalledMark && (esp_reset_reason() == ESP_RST_SW || esp_reset_reason() == ESP_RST_PANIC);
  g_stalled_mark = 0;
  return stalled;
}

std::string board() { return board_name(kRevision3, kOldPanel, kWifi); }

namespace {
bool on_probation() {
  esp_ota_img_states_t state;
  return esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK && state == ESP_OTA_IMG_PENDING_VERIFY;
}
}  // namespace

void report_probation() {
  if (on_probation()) {
    ESP_LOGW(TAG, "this version was installed over the network and is on probation: confirmed once the screen is up and the network gives an address, rolled back after %d s without",
             CONFIG_SOLAR_OTA_CONFIRM_DEADLINE_S);
  } else if (esp_ota_get_last_invalid_partition() != nullptr) {
    ESP_LOGW(TAG, "the other slot holds an update that was not confirmed: the version that runs is not that one");
  }
}

bool settle_probation(bool screen_up, bool needs_address, bool has_address) {
  update_confirm::Facts facts;
  facts.pending = on_probation();
  facts.screen_up = screen_up;
  facts.needs_address = needs_address;
  facts.has_address = has_address;
  facts.up_s = now_ms() / 1000;
  switch (update_confirm::judge(facts, CONFIG_SOLAR_OTA_CONFIRM_DEADLINE_S)) {
    case update_confirm::Verdict::kNothing:
      return true;
    case update_confirm::Verdict::kWait:
      if (facts.up_s >= update_confirm::kMinRunS) ESP_LOGW(TAG, "the new version is not confirmed yet after %u s: %s", static_cast<unsigned>(facts.up_s), update_confirm::missing(facts));
      return false;
    case update_confirm::Verdict::kConfirm:
      if (esp_ota_mark_app_valid_cancel_rollback() != ESP_OK) return false;
      ESP_LOGI(TAG, "the new version is confirmed after %u s%s", static_cast<unsigned>(facts.up_s), needs_address ? ", with an address from the network" : "");
      return true;
    case update_confirm::Verdict::kGoBack: {
      ESP_LOGE(TAG, "the new version is not confirmed after %u s (%s): going back to the previous one", static_cast<unsigned>(facts.up_s), update_confirm::missing(facts));
      const esp_err_t error = esp_ota_mark_app_invalid_rollback_and_reboot();   // returns only when it could not
      ESP_LOGE(TAG, "there is no previous version to go back to (%s): this one stays", esp_err_to_name(error));
      return true;
    }
  }
  return true;
}

}  // namespace armor::solarhmi::ota
