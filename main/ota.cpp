// ARMOR-NODE-SOLAR-HMI - the download and the installation of an update (see ota.hpp). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include "ota.hpp"

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>

#include "update_gate.hpp"
#include "esp_app_desc.h"
#include "esp_attr.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_image_format.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "esp_heap_caps.h"
#include "esp_system.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mbedtls/sha256.h"
#include "sdkconfig.h"
#include "ota_pacing.hpp"
#include "release_check.hpp"
#include "server_pin.hpp"
#include "slot_trust.hpp"
#include "store.hpp"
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

// ---- the breadcrumb and the pace of the writing (core/ota_pacing.hpp) ----
// The last step and byte of an install, in memory that a restart without power loss keeps: when the chip is reset by a hardware watchdog nothing else is left to say where it was.
RTC_NOINIT_ATTR ota_pacing::Crumb g_crumb;
std::string g_trace;   // what the crumb of the run before said, read once at the start
std::atomic<std::uint32_t> g_install_began_ms{0};

struct ChipHooks : ota_pacing::Hooks {
  void delay_ticks(std::uint32_t ticks) override { vTaskDelay(ticks); }
  void feed() override {
    // the watchdog of the task, when this task is watched; the one of the chip is served by the idle tasks, which the delay above lets run
    if (esp_task_wdt_status(nullptr) == ESP_OK) esp_task_wdt_reset();
  }
  void mark(ota_pacing::Step step, std::uint32_t bytes, std::uint32_t blocks) override {
    g_crumb = ota_pacing::make_crumb(step, bytes, blocks, static_cast<std::uint32_t>(now_ms() - g_install_began_ms.load()));
  }
};

ota_pacing::Settings pace_settings() {
  ota_pacing::Settings settings;
  settings.block_bytes = ota_pacing::clamp_block(CONFIG_SOLAR_OTA_BLOCK_BYTES);
  settings.pause_ms = static_cast<std::uint32_t>(CONFIG_SOLAR_OTA_PAUSE_MS);
  settings.tick_hz = static_cast<std::uint32_t>(configTICK_RATE_HZ);
  return settings;
}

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
    g_install_began_ms.store(now_ms());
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
    if (g_given_up.load()) return;   // the watch goes on to the restart; its crumb stays
    g_crumb = ota_pacing::Crumb{};   // the install ended by itself (well or with a reason): nothing to tell at the next start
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

// ---- what a slot holds ----
// The SHA-256 of the whole image in a slot, as the file it was written from; "" when it holds no whole image.
std::string slot_hash(const esp_partition_t* slot, std::size_t* length = nullptr) {
  const esp_partition_pos_t where{slot->address, slot->size};
  esp_image_metadata_t image{};
  if (esp_image_get_metadata(&where, &image) != ESP_OK || image.image_len == 0 || image.image_len > slot->size) return "";
  std::unique_ptr<char[]> chunk(new char[kChunk]);
  mbedtls_sha256_context sha;
  mbedtls_sha256_init(&sha);
  mbedtls_sha256_starts(&sha, 0);
  bool ok = true;
  for (std::size_t at = 0; ok && at < image.image_len; at += kChunk) {
    const std::size_t now = std::min<std::size_t>(kChunk, image.image_len - at);
    ok = esp_partition_read(slot, at, chunk.get(), now) == ESP_OK;
    if (ok) mbedtls_sha256_update(&sha, reinterpret_cast<const unsigned char*>(chunk.get()), now);
    if (at % (256u * 1024u) == 0) vTaskDelay(1);
  }
  unsigned char digest[32];
  mbedtls_sha256_finish(&sha, digest);
  mbedtls_sha256_free(&sha);
  if (length != nullptr) *length = image.image_len;
  return ok ? server_pin::to_hex(digest, sizeof digest) : std::string();
}

void keep_record(const esp_partition_t* slot, const armor::slots::Record& record) {
  if (!store::save_slot_record(slot->label, armor::slots::record_json(record))) ESP_LOGW(TAG, "the record of %s could not be saved", slot->label);
}

// A slot that is about to be written says nothing any more.
void forget_record(const esp_partition_t* slot) { keep_record(slot, armor::slots::Record{}); }

// An image that was written and is not accepted is made unable to start: its first sector (the header) is erased. Never the slot that runs.
void spoil(const esp_partition_t* slot) {
  const esp_partition_t* running = esp_ota_get_running_partition();
  if (running == nullptr || slot->address == running->address) return;
  if (esp_partition_erase_range(slot, 0, slot->erase_size) != ESP_OK) ESP_LOGE(TAG, "the refused image in %s could not be erased", slot->label);
  forget_record(slot);
}

// What follows a whole image written to `target`: the checks of core/update_policy.hpp and, only when they pass, the order to start it.
std::string accept(const esp_partition_t* target, esp_ota_handle_t handle, const unsigned char (&digest)[32], ImageFacts facts, bool uploaded) {
  g_phase.store(static_cast<int>(update_progress::Phase::kVerify));
  moved();
  note("verify");
  // whatever is refused from here on does not stay able to start
  struct Refused {
    const esp_partition_t* slot;
    ~Refused() {
      if (slot != nullptr) spoil(slot);
    }
  } refused{target};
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
  refused.slot = nullptr;
  keep_record(target, {facts.hash, facts.signature, false});
  ESP_LOGI(TAG, "version %s will start at the next restart", description.version);
  return "";
}

// The HTTP client gives the headers of an ANSWER only to its event handler (esp_http_client_get_header reads the headers of the request): the "Location" of a redirect is caught here.
esp_err_t on_answer_header(esp_http_client_event_t* event) {
  auto* catcher = static_cast<release_check::LocationCatcher*>(event->user_data);
  if (catcher != nullptr && event->event_id == HTTP_EVENT_ON_HEADER && event->header_key != nullptr && event->header_value != nullptr) catcher->offer(event->header_key, event->header_value);
  return ESP_OK;
}

// Opens an address and follows the redirects GitHub makes when a release file is asked for (to release-assets.githubusercontent.com and the like): at most three, https only, and only to
// the hosts core/release_check.hpp allows. Anything else is an answer that is not taken. `failure` says why nothing was opened ("no_connect", "no_answer", "low_memory", "missing",
// "redirect_refused", "http_NNN"). The log names the host of each step, never the whole address: the one of a release file carries a signed token.
esp_http_client_handle_t open(const std::string& first, std::int64_t& length, std::string& failure) {
  failure.clear();
  std::string url = first;
  for (int hop = 0; hop <= release_check::kMaxRedirects; ++hop) {
    const std::string host(release_check::host_of(url));
    if (hop > 0) wait_for_memory();   // the connection of the step before was closed a moment ago: its memory is back before the next handshake
    release_check::LocationCatcher answer;   // the "Location" of this step's answer, filled while the headers are read
    esp_http_client_config_t config{};
    config.url = url.c_str();
    config.event_handler = on_answer_header;
    config.user_data = &answer;
    config.timeout_ms = 15000;
    config.crt_bundle_attach = esp_crt_bundle_attach;
    config.disable_auto_redirect = true;
    config.buffer_size = release_check::header_buffer_size(heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    config.buffer_size_tx = release_check::kRequestBuffer;   // the address of a redirect of GitHub does not fit the default 512 bytes
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == nullptr) {
      failure = release_check::fetch_failure(false, false, 0, memory_low());
      ESP_LOGW(TAG, "update: step %d, %s: no client for the connection (%s)", hop, host.c_str(), failure.c_str());
      return nullptr;
    }
    esp_http_client_set_header(client, "User-Agent", "ARMOR-NODE-SOLAR-HMI");   // the same bare name as the look at GitHub
    const esp_err_t opened = esp_http_client_open(client, 0);
    if (opened != ESP_OK) {
      failure = release_check::fetch_failure(true, false, 0, memory_low());
      ESP_LOGW(TAG, "update: step %d, %s: the connection did not open (%s, errno %d, %s; internal free %u, largest %u)", hop, host.c_str(), esp_err_to_name(opened), esp_http_client_get_errno(client),
               failure.c_str(), static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)), static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)));
      esp_http_client_cleanup(client);
      return nullptr;
    }
    length = esp_http_client_fetch_headers(client);
    moved();   // each answer of a redirect counts as moving
    const int status = esp_http_client_get_status_code(client);
    if (status == 200) {
      esp_http_client_set_user_data(client, nullptr);   // `answer` ends with this step; the later events of the client (data, finish) must not see it
      return client;
    }
    if (release_check::is_redirect(status)) {
      const std::string location = answer.location;   // a copy: the client is cleaned up before the next step
      const bool given = !location.empty();
      if (given && release_check::redirect_allowed(location)) {
        ESP_LOGI(TAG, "update: step %d, %s: sent to %s (%u characters)", hop, host.c_str(), std::string(release_check::host_of(location)).c_str(), static_cast<unsigned>(location.size()));
        url = location;
        esp_http_client_cleanup(client);
        continue;
      }
      // refused: no address, not https, a host that is not GitHub's, or longer than the request buffer holds
      ESP_LOGW(TAG, "update: step %d, %s: answered %d and sent to a place that is not followed (%s, %u characters%s)", hop, host.c_str(), status,
               given ? std::string(release_check::host_of(location)).c_str() : "no address", static_cast<unsigned>(location.size()), answer.too_long ? ", too long" : "");
    }
    failure = release_check::fetch_failure(true, true, status, false);
    ESP_LOGW(TAG, "update: step %d, %s: answered %d (headers %d, %s)", hop, host.c_str(), status, static_cast<int>(length), failure.c_str());
    esp_http_client_cleanup(client);
    return nullptr;
  }
  failure = "redirect_refused";   // more steps than a download may take
  ESP_LOGW(TAG, "update: more than %d redirects", release_check::kMaxRedirects);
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
  const update_gate::Hold turn(update_gate::screen());   // not while the radio chip is being updated
  if (!turn.owns()) return "busy";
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
  forget_record(target);
  ChipHooks hooks;
  ota_pacing::Pacer pacer(hooks, pace_settings());
  std::unique_ptr<char[]> chunk(new char[pacer.block()]);
  mbedtls_sha256_context sha;
  mbedtls_sha256_init(&sha);
  mbedtls_sha256_starts(&sha, 0);
  std::size_t written = 0;
  // Each block: read, hash, write, then the pause and the feed of the pacer (a processor given away for CONFIG_SOLAR_OTA_PAUSE_MS, so that the flash, which stops the caches while it
  // erases and writes, is not worked back to back with the radio and the screen).
  const ota_pacing::Outcome outcome = ota_pacing::pump(
      pacer, chunk.get(), target->size,
      [&](char* at, std::size_t size) { return esp_http_client_read(client, at, static_cast<int>(size)); },
      [&](const char* at, std::size_t size) {
        mbedtls_sha256_update(&sha, reinterpret_cast<const unsigned char*>(at), size);
        if (esp_ota_write(handle, at, size) != ESP_OK) return false;
        const std::size_t before = written;
        written += size;
        g_done.store(static_cast<std::uint32_t>(written));
        moved();
        if (written / (256u * 1024u) != before / (256u * 1024u)) note("download");
        return true;
      },
      [&] { return g_given_up.load(); }, [&] { return esp_http_client_is_complete_data_received(client); });
  std::string error = outcome.error;
  if (error.empty()) pacer.verifying(outcome.total);
  unsigned char digest[32];
  mbedtls_sha256_finish(&sha, digest);
  mbedtls_sha256_free(&sha);
  esp_http_client_cleanup(client);
  if (!error.empty()) {
    esp_ota_abort(handle);
    spoil(target);
    return error;
  }
  const std::string verdict = accept(target, handle, digest, facts, false);
  if (verdict.empty()) pacer.done(outcome.total);
  return verdict;
}

std::string install_upload(std::size_t length, const std::string& signature, const Receive& receive) {
  if (g_given_up.load()) return "stalled";
  const std::unique_lock<std::mutex> only(g_one, std::try_to_lock);
  if (!only.owns_lock()) return "busy";
  const update_gate::Hold turn(update_gate::screen());   // not while the radio chip is being updated
  if (!turn.owns()) return "busy";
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
  forget_record(target);
  ChipHooks hooks;
  ota_pacing::Pacer pacer(hooks, pace_settings());
  const std::size_t block = pacer.block();
  std::unique_ptr<char[]> chunk(new char[block]);
  mbedtls_sha256_context sha;
  mbedtls_sha256_init(&sha);
  mbedtls_sha256_starts(&sha, 0);
  std::size_t total = 0;
  std::string error;
  pacer.begin();
  while (total < length) {
    pacer.reading(total);
    const int got = receive(chunk.get(), std::min(block, length - total));
    if (got < 0) { error = got == kSlow ? "stalled" : "cut"; break; }
    if (got == 0) {
      if (g_given_up.load()) { error = "stalled"; break; }
      continue;
    }
    if (total == 0 && static_cast<unsigned char>(chunk[0]) != 0xE9) { error = "image_invalid"; break; }   // the first byte of an image of this chip
    mbedtls_sha256_update(&sha, reinterpret_cast<const unsigned char*>(chunk.get()), static_cast<std::size_t>(got));
    pacer.writing(total + static_cast<std::size_t>(got));
    if (esp_ota_write(handle, chunk.get(), static_cast<std::size_t>(got)) != ESP_OK) { error = "ota_write"; break; }
    total += static_cast<std::size_t>(got);
    g_done.store(static_cast<std::uint32_t>(total));
    moved();
    if (g_given_up.load()) { error = "stalled"; break; }
    pacer.written(total);
  }
  if (error.empty()) pacer.verifying(total);
  unsigned char digest[32];
  mbedtls_sha256_finish(&sha, digest);
  mbedtls_sha256_free(&sha);
  if (!error.empty()) {
    esp_ota_abort(handle);
    spoil(target);
    return error;
  }
  const std::string verdict = accept(target, handle, digest, facts, true);
  if (verdict.empty()) pacer.done(total);
  return verdict;
}

update_progress::Progress progress() {
  return {static_cast<update_progress::Phase>(g_phase.load()), g_done.load(), g_total.load(), g_given_up.load()};
}

bool last_install_stalled() {
  const bool stalled = g_stalled_mark == kStalledMark && (esp_reset_reason() == ESP_RST_SW || esp_reset_reason() == ESP_RST_PANIC);
  g_stalled_mark = 0;
  return stalled;
}

void report_install_trace() {
  const ota_pacing::Crumb crumb = g_crumb;
  g_crumb = ota_pacing::Crumb{};
  const esp_reset_reason_t reason = esp_reset_reason();
  if (reason == ESP_RST_POWERON || !ota_pacing::interrupted(crumb)) return;
  g_trace = ota_pacing::describe(crumb);
  ESP_LOGE(TAG, "the run before: %s (reset reason %d)", g_trace.c_str(), static_cast<int>(reason));
}

std::string install_trace() { return g_trace; }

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

namespace {
// The image that runs and is confirmed is written down as proved, so that it can be gone back to by hand.
void remember_running() {
  const esp_partition_t* running = esp_ota_get_running_partition();
  if (running == nullptr) return;
  const std::string hash = slot_hash(running);
  if (hash.empty()) return;
  const armor::slots::Record before = armor::slots::read_record(store::load_slot_record(running->label));
  if (before.ran && before.sha256 == hash) return;
  keep_record(running, armor::slots::confirmed(before, hash));
}

const char* state_name(const esp_partition_t* slot) {
  esp_ota_img_states_t state;
  if (esp_ota_get_state_partition(slot, &state) != ESP_OK) return "";
  switch (state) {
    case ESP_OTA_IMG_NEW: return "new";
    case ESP_OTA_IMG_PENDING_VERIFY: return "pending";
    case ESP_OTA_IMG_VALID: return "valid";
    case ESP_OTA_IMG_INVALID: return "invalid";
    case ESP_OTA_IMG_ABORTED: return "aborted";
    default: return "";
  }
}

std::mutex g_copy_lock;
std::string g_copy_result;
void copy_said(const std::string& result) {
  const std::lock_guard<std::mutex> guard(g_copy_lock);
  g_copy_result = result;
}

std::string copy_now() {
  const std::unique_lock<std::mutex> only(g_one, std::try_to_lock);
  if (!only.owns_lock()) return "busy";
  const update_gate::Hold turn(update_gate::screen());   // not while the radio chip is being updated
  if (!turn.owns()) return "busy";
  if (on_probation()) return "on_probation";   // the other slot is the way back until this one is confirmed
  const esp_partition_t* running = esp_ota_get_running_partition();
  const esp_partition_t* target = esp_ota_get_next_update_partition(nullptr);
  if (running == nullptr || target == nullptr || target->address == running->address) return "no_slot";
  std::size_t length = 0;
  const std::string hash = slot_hash(running, &length);
  if (hash.empty() || length > target->size) return "image_invalid";
  const Tracked tracked;
  note("copy");
  g_total.store(static_cast<std::uint32_t>(length));
  esp_ota_handle_t handle = 0;
  if (esp_ota_begin(target, OTA_WITH_SEQUENTIAL_WRITES, &handle) != ESP_OK) return "ota_begin";
  forget_record(target);
  std::unique_ptr<char[]> chunk(new char[kChunk]);
  std::string error;
  for (std::size_t at = 0; error.empty() && at < length; at += kChunk) {
    const std::size_t now = std::min<std::size_t>(kChunk, length - at);
    if (esp_partition_read(running, at, chunk.get(), now) != ESP_OK) error = "image_invalid";
    else if (esp_ota_write(handle, chunk.get(), now) != ESP_OK) error = "ota_write";
    g_done.store(static_cast<std::uint32_t>(at + now));
    moved();
    if (g_given_up.load()) error = "stalled";
    // a pause after every block: each erase and write of the flash stops the caches for a moment, and back to back they made the panel flicker blue while the copy ran (the
    // screen redraws from external RAM). With the pause the drawing task and the panel catch up between two blocks. NOT VERIFIED ON A BOARD.
    vTaskDelay(pdMS_TO_TICKS(CONFIG_SOLAR_SLOT_COPY_PAUSE_MS) > 0 ? pdMS_TO_TICKS(CONFIG_SOLAR_SLOT_COPY_PAUSE_MS) : 1);
  }
  if (!error.empty()) {
    esp_ota_abort(handle);
    spoil(target);
    return error;
  }
  g_phase.store(static_cast<int>(update_progress::Phase::kVerify));
  if (esp_ota_end(handle) != ESP_OK || slot_hash(target) != hash) {
    spoil(target);
    return "image_invalid";
  }
  // the same bytes as the one that runs, so the same proof
  keep_record(target, armor::slots::confirmed(armor::slots::read_record(store::load_slot_record(running->label)), hash));
  return "";
}

void copy_task(void*) {
  const std::string error = copy_now();
  copy_said(error.empty() ? "done" : error);
  vTaskDelete(nullptr);
}
}  // namespace

std::vector<web::Slot> slots() {
  std::vector<web::Slot> out;
  const esp_partition_t* running = esp_ota_get_running_partition();
  const esp_partition_t* next = esp_ota_get_boot_partition();
  for (const esp_partition_subtype_t subtype : {ESP_PARTITION_SUBTYPE_APP_OTA_0, ESP_PARTITION_SUBTYPE_APP_OTA_1}) {
    const esp_partition_t* partition = esp_partition_find_first(ESP_PARTITION_TYPE_APP, subtype, nullptr);
    if (partition == nullptr) continue;
    web::Slot slot;
    slot.name = partition->label;
    esp_app_desc_t description{};
    if (esp_ota_get_partition_description(partition, &description) == ESP_OK) slot.version = description.version;
    slot.running = running != nullptr && partition->address == running->address;
    slot.next_boot = next != nullptr && partition->address == next->address;
    slot.state = state_name(partition);
    out.push_back(slot);
  }
  return out;
}

std::string switch_slot() {
  const std::unique_lock<std::mutex> only(g_one, std::try_to_lock);
  if (!only.owns_lock()) return "busy";
  const update_gate::Hold turn(update_gate::screen());   // not while the radio chip is being updated
  if (!turn.owns()) return "busy";
  if (on_probation()) return "on_probation";
  const esp_partition_t* other = esp_ota_get_next_update_partition(nullptr);
  if (other == nullptr) return "no_slot";
  armor::slots::Image image;
  esp_app_desc_t description{};
  if (esp_ota_get_partition_description(other, &description) == ESP_OK) {
    image.present = true;
    image.project = description.project_name;
    image.version = description.version;
    image.hash = slot_hash(other);
  }
  const std::string reason = armor::slots::refusal(image, armor::slots::read_record(store::load_slot_record(other->label)), board_name(kRevision3, kOldPanel, kWifi),
                                                            esp_app_get_description()->project_name);
  if (!reason.empty()) return reason;
  if (esp_ota_set_boot_partition(other) != ESP_OK) return "ota_boot";
  ESP_LOGW(TAG, "boot slot changed by hand to %s (version %s): it starts at the next restart", other->label, image.version.c_str());
  return "";
}

std::string start_copy() {
  if (g_given_up.load()) return "stalled";
  if (on_probation()) return "on_probation";
  {
    const std::lock_guard<std::mutex> guard(g_copy_lock);
    if (g_copy_result == "copying") return "busy";
    g_copy_result = "copying";
  }
  // its stack stays in the internal memory: the task writes the flash
  const BaseType_t made = xTaskCreate(copy_task, "slot-copy", 8192, nullptr, 1, nullptr);   // below the drawing of the screen: the copy waits, the panel does not
  if (made != pdPASS) {
    copy_said("low_memory");
    return "low_memory";
  }
  return "";
}

std::string copy_result() {
  const std::lock_guard<std::mutex> guard(g_copy_lock);
  return g_copy_result;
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
      remember_running();
      return true;
    case update_confirm::Verdict::kWait:
      if (facts.up_s >= update_confirm::kMinRunS) ESP_LOGW(TAG, "the new version is not confirmed yet after %u s: %s", static_cast<unsigned>(facts.up_s), update_confirm::missing(facts));
      return false;
    case update_confirm::Verdict::kConfirm:
      if (esp_ota_mark_app_valid_cancel_rollback() != ESP_OK) return false;
      remember_running();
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
