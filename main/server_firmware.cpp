// ARMOR-NODE-SOLAR-HMI - the newer firmware of the screen taken from ARMOR-SERVER (see server_firmware.hpp). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include "server_firmware.hpp"

#include <memory>
#include <mutex>

#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "link.hpp"
#include "ota.hpp"
#include "update_check.hpp"

namespace armor::solarhmi::serverfw {
namespace {

constexpr const char* TAG = "server-fw";
constexpr int kStackBytes = 12288;   // a TLS connection and an install: it writes the flash, so the stack stays in the internal memory

std::mutex g_lock;
Status g_status;   // under g_lock

struct Job {
  PanelConfig config;
  bool install = false;
};

void say(const std::string& state, const std::string& version = std::string()) {
  std::lock_guard<std::mutex> guard(g_lock);
  g_status = {state, version};
}

// True when the new image is set to start.
bool run(const Job& job) {
  const std::string board = ota::board(), running = esp_app_get_description()->version;
  serverupdate::Offer offer;
  bool installed = false;
  net::Take take;
  if (job.install)
    take = [&offer, &installed](std::size_t size, const std::string& signature, const net::Read& read) {
      if (!update_check::begin_upload()) return std::string("busy");
      say("installing", offer.version);
      const std::string error = ota::install_upload(size, signature, read);
      update_check::end_upload(error);
      installed = error.empty();
      return error;
    };
  const std::string reason = net::server_firmware(job.config, board, running, offer, take);
  if (!reason.empty()) {
    ESP_LOGW(TAG, "the firmware of the server: %s", reason.c_str());
    say("failed:" + reason, offer.version);
  } else if (installed) {
    say("restarting", offer.version);
  } else {
    say(offer.version.empty() ? "none" : "found", offer.version);
  }
  return installed;
}

void task(void* argument) {
  bool restart = false;
  {
    const std::unique_ptr<Job> job(static_cast<Job*>(argument));   // freed before the task ends itself
    restart = run(*job);
  }
  if (restart) {
    vTaskDelay(pdMS_TO_TICKS(2500));
    esp_restart();
  }
  vTaskDelete(nullptr);
}

bool start(const PanelConfig& config, bool install) {
  {
    std::lock_guard<std::mutex> guard(g_lock);
    if (g_status.state == "looking" || g_status.state == "installing" || g_status.state == "restarting") return false;
    g_status = {install ? "installing" : "looking", g_status.version};
  }
  auto* job = new Job{config, install};
  if (xTaskCreate(task, "server-fw", kStackBytes, job, 3, nullptr) != pdPASS) {
    delete job;
    say("failed:no_task");
    return false;
  }
  return true;
}

}  // namespace

Status status() {
  std::lock_guard<std::mutex> guard(g_lock);
  return g_status;
}

bool look(const PanelConfig& config) { return start(config, false); }
bool install(const PanelConfig& config) { return start(config, true); }

}  // namespace armor::solarhmi::serverfw
