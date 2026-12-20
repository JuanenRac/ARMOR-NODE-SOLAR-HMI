// ARMOR-NODE-SOLAR-HMI - the look for a newer release on GitHub and the installation by a touch (see update_check.hpp). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include "update_check.hpp"

#include <atomic>
#include <mutex>

#include "esp_app_desc.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ota.hpp"
#include "psram_task.hpp"
#include "release_check.hpp"

namespace armor::solarhmi::update_check {
namespace {

constexpr const char* TAG = "solar-update";
constexpr int kFirstLookMs = 90 * 1000;
constexpr int kMaxAnswer = 16 * 1024;   // the tag is near the start of the answer of GitHub

std::mutex g_lock;
std::string g_available;
std::string g_state;
bool g_started = false;                     // the task that looks exists
bool g_periodic = false;                    // it also looks by itself, every day
std::atomic<bool> g_asked{false};           // a person asked for a look now
std::atomic<bool> g_looking{false};
// The last look, for the System page and the web page: when (seconds since the start, -1 for none yet) and why it failed ("" when it worked).
long g_look_s = -1;
std::string g_look_reason;
std::string g_latest;
int g_look_failures = 0;

long uptime_s() { return static_cast<long>(esp_timer_get_time() / 1000000); }

struct Answer {
  std::string body;      // the start of the answer of GitHub for the latest release
  std::string failure;   // "" when the answer was read; otherwise why not ("no_answer", "low_memory", "http_403"...)
};

Answer fetch_latest() {
  Answer answer;
  ota::wait_for_memory();   // a look made with no memory left only fails; it waits a little and then tries anyway
  esp_http_client_config_t config{};
  config.url = release_check::kLatestUrl;
  config.timeout_ms = 15000;
  config.crt_bundle_attach = esp_crt_bundle_attach;
  config.buffer_size = release_check::header_buffer_size(heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
  config.buffer_size_tx = release_check::kRequestBuffer;
  esp_http_client_handle_t client = esp_http_client_init(&config);
  if (client == nullptr) {
    answer.failure = release_check::fetch_failure(false, false, 0, ota::memory_low());
    return answer;
  }
  // GitHub asks every client for a name; this one carries no detail of the owner or the installation
  esp_http_client_set_header(client, "User-Agent", "ARMOR-NODE-SOLAR-HMI");
  esp_http_client_set_header(client, "Accept", "application/vnd.github+json");
  if (esp_http_client_open(client, 0) == ESP_OK) {
    const auto headers = esp_http_client_fetch_headers(client);
    const int status = esp_http_client_get_status_code(client);
    if (status != 200) ESP_LOGW(TAG, "GitHub answered %d (headers: %d)", status, static_cast<int>(headers));
    if (status == 200) {
      char chunk[1024];
      while (answer.body.size() < static_cast<std::size_t>(kMaxAnswer)) {
        const int got = esp_http_client_read(client, chunk, sizeof chunk);
        if (got <= 0) break;
        answer.body.append(chunk, static_cast<std::size_t>(got));
      }
      if (answer.body.empty()) answer.failure = "no_answer";
    } else {
      answer.failure = release_check::http_reason(status);
    }
  } else {
    answer.failure = release_check::fetch_failure(true, false, 0, ota::memory_low());
  }
  esp_http_client_cleanup(client);
  return answer;
}

// What the System page says about the last look: when it was and why it failed.
void note_look(const std::string& failure) {
  std::lock_guard<std::mutex> guard(g_lock);
  g_look_s = uptime_s();
  g_look_reason = failure;
  g_look_failures = failure.empty() ? 0 : g_look_failures + 1;
}

// Waits `ms` (less than 0: for ever) or until a person asks for a look.
void pause_ms(int ms) {
  for (int waited = 0; (ms < 0 || waited < ms) && !g_asked.load(); waited += 500) vTaskDelay(pdMS_TO_TICKS(500));
}

void look_task(void*) {
  pause_ms(g_periodic ? kFirstLookMs : -1);
  for (;;) {
    g_looking.store(true);
    g_asked.store(false);
    const Answer answer = fetch_latest();
    std::string failure = answer.failure;
    std::string tag;
    if (failure.empty()) {
      tag = release_check::tag_of(answer.body);
      if (tag.empty()) failure = "bad_answer";
    }
    if (failure.empty()) {
      const std::string newer = release_check::newer_tag(answer.body, esp_app_get_description()->version);
      { std::lock_guard<std::mutex> guard(g_lock); g_available = newer; g_latest = tag; }
      if (newer.empty()) ESP_LOGI(TAG, "the release %s is not newer than this one", tag.c_str());
      else ESP_LOGI(TAG, "a newer release is out: %s", tag.c_str());
    } else {
      ESP_LOGW(TAG, "the look at GitHub failed: %s (internal memory free %u, largest block %u)", failure.c_str(),
               static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)), static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)));
    }
    note_look(failure);
    g_looking.store(false);
    int failures;
    { std::lock_guard<std::mutex> guard(g_lock); failures = g_look_failures; }
    // the room this task used: the high water mark says how much of its stack was never touched, to size it from what a board really needs
    ESP_LOGI(TAG, "look done | stack left %u of %d | next look in %d s", static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)), release_check::kLookStackBytes,
             g_periodic ? release_check::look_wait_ms(failures) / 1000 : -1);
    pause_ms(g_periodic ? release_check::look_wait_ms(failures) : -1);
  }
}

// The install itself. Apart from the task, so that its texts are freed before the task ends itself.
bool run_install() {
  std::string tag;
  { std::lock_guard<std::mutex> guard(g_lock); tag = g_available; }
  const std::string error = ota::install(release_check::image_url(tag, ota::board()));
  if (!error.empty()) {
    ESP_LOGW(TAG, "the update was not installed: %s", error.c_str());
    std::lock_guard<std::mutex> guard(g_lock);
    g_state = "failed:" + error;
    return false;
  }
  { std::lock_guard<std::mutex> guard(g_lock); g_state = "restarting"; }
  return true;
}

void install_task(void*) {
  if (!run_install()) vTaskDelete(nullptr);   // never returns
  vTaskDelay(pdMS_TO_TICKS(2500));
  esp_restart();
}

}  // namespace

void start(bool enabled) {
  if (ota::last_install_stalled()) {   // said on the system page, whatever the option to look for updates
    std::lock_guard<std::mutex> guard(g_lock);
    g_state = "failed:stalled";
  }
  if (!enabled || g_started) return;
  g_periodic = true;
  g_started = psram::start_task(look_task, "update-look", release_check::kLookStackBytes, nullptr, 3);   // it only asks GitHub (the install has its own task, on an internal stack)
}

bool check_now() {
  std::lock_guard<std::mutex> guard(g_lock);
  if (g_state == "installing" || g_state == "restarting" || g_asked.load() || g_looking.load()) return false;
  g_asked.store(true);
  if (!g_started) g_started = psram::start_task(look_task, "update-look", release_check::kLookStackBytes, nullptr, 3);
  if (!g_started) g_asked.store(false);
  return g_started;
}

bool checking() { return g_asked.load() || g_looking.load(); }

bool begin_upload() {
  std::lock_guard<std::mutex> guard(g_lock);
  if (g_state == "installing" || g_state == "restarting") return false;
  g_state = "installing";
  return true;
}

void end_upload(const std::string& error) {
  std::lock_guard<std::mutex> guard(g_lock);
  g_state = error.empty() ? "restarting" : "failed:" + error;
}

std::string available() { std::lock_guard<std::mutex> guard(g_lock); return g_available; }
std::string state() { std::lock_guard<std::mutex> guard(g_lock); return g_state; }

Look last_look() {
  std::lock_guard<std::mutex> guard(g_lock);
  Look look;
  look.age_s = g_look_s < 0 ? -1 : uptime_s() - g_look_s;
  look.reason = g_look_reason;
  look.latest = g_latest;
  return look;
}

bool install() {
  {
    std::lock_guard<std::mutex> guard(g_lock);
    if (g_available.empty() || g_state == "installing" || g_state == "restarting") return false;
    g_state = "installing";
  }
  if (xTaskCreate(install_task, "update-install", release_check::kInstallStackBytes, nullptr, 3, nullptr) != pdPASS) {
    std::lock_guard<std::mutex> guard(g_lock);
    g_state = "failed:no_task";
    return false;
  }
  return true;
}

}  // namespace armor::solarhmi::update_check
