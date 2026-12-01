// ARMOR-NODE-SOLAR-HMI - the look for a newer release on GitHub and the installation by a touch (see update_check.hpp). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#include "update_check.hpp"

#include <mutex>

#include "esp_app_desc.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ota.hpp"
#include "release_check.hpp"

namespace armor::solarhmi::update_check {
namespace {

constexpr const char* TAG = "solar-update";
constexpr int kFirstLookMs = 90 * 1000;
constexpr int kEveryMs = 24 * 60 * 60 * 1000;
constexpr int kRetryMs = 10 * 60 * 1000;
constexpr int kMaxAnswer = 16 * 1024;   // the tag is near the start of the answer of GitHub

std::mutex g_lock;
std::string g_available;
std::string g_state;
bool g_started = false;

// The start of the answer of GitHub for the latest release; "" when it could not be read.
std::string fetch_latest() {
  esp_http_client_config_t config{};
  config.url = release_check::kLatestUrl;
  config.timeout_ms = 15000;
  config.crt_bundle_attach = esp_crt_bundle_attach;
  esp_http_client_handle_t client = esp_http_client_init(&config);
  if (client == nullptr) return "";
  // GitHub asks every client for a name; this one carries no detail of the owner or the installation
  esp_http_client_set_header(client, "User-Agent", "ARMOR-NODE-SOLAR-HMI");
  esp_http_client_set_header(client, "Accept", "application/vnd.github+json");
  std::string body;
  if (esp_http_client_open(client, 0) == ESP_OK) {
    esp_http_client_fetch_headers(client);
    if (esp_http_client_get_status_code(client) == 200) {
      char chunk[1024];
      while (body.size() < static_cast<std::size_t>(kMaxAnswer)) {
        const int got = esp_http_client_read(client, chunk, sizeof chunk);
        if (got <= 0) break;
        body.append(chunk, static_cast<std::size_t>(got));
      }
    }
  }
  esp_http_client_cleanup(client);
  return body;
}

void look_task(void*) {
  vTaskDelay(pdMS_TO_TICKS(kFirstLookMs));
  for (;;) {
    const std::string body = fetch_latest();
    int wait = kRetryMs;
    if (!body.empty()) {
      const std::string tag = release_check::tag_of(body);
      if (!tag.empty()) {
        const std::string newer = release_check::newer_tag(body, esp_app_get_description()->version);
        { std::lock_guard<std::mutex> guard(g_lock); g_available = newer; }
        if (newer.empty()) ESP_LOGI(TAG, "the release %s is not newer than this one", tag.c_str());
        else ESP_LOGI(TAG, "a newer release is out: %s", tag.c_str());
        wait = kEveryMs;
      }
    }
    vTaskDelay(pdMS_TO_TICKS(wait));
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
  g_started = true;
  xTaskCreate(look_task, "update-look", 6144, nullptr, 3, nullptr);
}

std::string available() { std::lock_guard<std::mutex> guard(g_lock); return g_available; }
std::string state() { std::lock_guard<std::mutex> guard(g_lock); return g_state; }

bool install() {
  {
    std::lock_guard<std::mutex> guard(g_lock);
    if (g_available.empty() || g_state == "installing" || g_state == "restarting") return false;
    g_state = "installing";
  }
  if (xTaskCreate(install_task, "update-install", 10240, nullptr, 3, nullptr) != pdPASS) {
    std::lock_guard<std::mutex> guard(g_lock);
    g_state = "failed:no_task";
    return false;
  }
  return true;
}

}  // namespace armor::solarhmi::update_check
