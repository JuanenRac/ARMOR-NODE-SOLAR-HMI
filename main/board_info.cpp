// ARMOR-NODE-SOLAR-HMI - what is read of the board for the web pages (see board_info.hpp). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include "board_info.hpp"

#include "ota.hpp"
#include "radio_ota.hpp"

#include <cstdio>
#include <mutex>
#include <string>

#include "esp_app_desc.h"
#include "esp_chip_info.h"
#include "esp_core_dump.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_ota_ops.h"
#include "esp_psram.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "sdkconfig.h"
#include "soc/soc_caps.h"
#if SOC_TEMP_SENSOR_SUPPORTED
#include "driver/temperature_sensor.h"
#endif
#if CONFIG_SOLAR_WIFI
#include "solar_wifi.h"
#endif

namespace armor::solarhmi::board_info {
namespace {

// The chip's own sensor. The web server and the system page of the screen both ask, from different tasks: the sensor is installed once under a lock, so a second
// caller never sees it half made (it used to get nothing and show "--"), and a reading outside what the sensor can measure is not shown.
std::optional<float> temperature() {
#if SOC_TEMP_SENSOR_SUPPORTED
  static std::mutex lock;
  static temperature_sensor_handle_t handle = nullptr;
  static bool tried = false;
  const std::lock_guard<std::mutex> guard(lock);
  if (!tried) {
    tried = true;
    temperature_sensor_config_t config = TEMPERATURE_SENSOR_CONFIG_DEFAULT(-10, 80);
    esp_err_t result = temperature_sensor_install(&config, &handle);
    if (result == ESP_OK) {
      result = temperature_sensor_enable(handle);
      if (result != ESP_OK) {
        temperature_sensor_uninstall(handle);
        handle = nullptr;
      }
    } else {
      handle = nullptr;
    }
    if (result != ESP_OK) ESP_LOGW("board", "the temperature sensor of the chip could not be started: %s", esp_err_to_name(result));
  }
  float celsius = 0.0f;
  if (handle != nullptr && temperature_sensor_get_celsius(handle, &celsius) == ESP_OK && celsius >= -40.0f && celsius <= 125.0f) return celsius;
#endif
  return std::nullopt;
}

const char* reset_text(esp_reset_reason_t reason) {
  switch (reason) {
    case ESP_RST_POWERON: return "power on";
    case ESP_RST_EXT: return "reset pin";
    case ESP_RST_SW: return "restart";
    case ESP_RST_PANIC: return "crash";
    case ESP_RST_INT_WDT: return "interrupt watchdog";
    case ESP_RST_TASK_WDT: return "task watchdog";
    case ESP_RST_WDT: return "watchdog";
    case ESP_RST_DEEPSLEEP: return "deep sleep";
    case ESP_RST_BROWNOUT: return "low supply";
    default: return "unknown";
  }
}

std::string ip_text(const esp_ip4_addr_t& address) {
  if (address.addr == 0) return {};
  char text[20];
  std::snprintf(text, sizeof text, IPSTR, IP2STR(&address));
  return text;
}

// The interface of that key, when it was made.
void add_interface(web::Board& board, const char* key, const char* name) {
  esp_netif_t* netif = esp_netif_get_handle_from_ifkey(key);
  if (netif == nullptr) return;
  web::Interface found;
  found.name = name;
  esp_netif_ip_info_t info{};
  if (esp_netif_get_ip_info(netif, &info) == ESP_OK) {
    found.address = ip_text(info.ip);
    found.mask = ip_text(info.netmask);
    found.gateway = ip_text(info.gw);
  }
  std::uint8_t mac[6] = {0};
  if (esp_netif_get_mac(netif, mac) == ESP_OK) {
    char text[20];
    std::snprintf(text, sizeof text, "%02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    found.mac = text;
  }
#if CONFIG_SOLAR_WIFI
  if (std::string(name) == "Wi-Fi" && !found.address.empty()) {
    int rssi = 0, channel = 0;
    if (solar_wifi_signal(&rssi, &channel) == ESP_OK) {
      found.rssi = rssi;
      found.channel = channel;
    }
  }
#endif
  board.interfaces.push_back(found);
}

void radio(web::Radio& out) {
#if CONFIG_SOLAR_WIFI
  solar_wifi_versions_t versions{};
  const esp_err_t error = solar_wifi_versions(&versions);
  const auto text = [](const std::uint32_t* v) { return std::to_string(v[0]) + "." + std::to_string(v[1]) + "." + std::to_string(v[2]); };
  out.host = text(versions.host);
  if (error == ESP_ERR_INVALID_STATE) {
    out.state = "not_started";
  } else if (error != ESP_OK) {
    out.state = "no_answer";
  } else {
    out.coprocessor = text(versions.coprocessor);
    out.state = web::radio_verdict(versions.host[0], versions.host[1], versions.host[2], versions.coprocessor[0], versions.coprocessor[1], versions.coprocessor[2]);
  }
#else
  out.state = "none";
#endif
  radio_ota::fill(out);
}

void slots(web::Board& board) { board.slots = ota::slots(); }

}  // namespace

web::Radio radio_now() {
  web::Radio out;
  radio(out);
  return out;
}

web::Board read() {
  web::Board board;
  esp_chip_info_t chip;
  esp_chip_info(&chip);
  char text[32];
  std::snprintf(text, sizeof text, "ESP32-P4 v%u.%u", chip.revision / 100, chip.revision % 100);
  board.chip = text;
  board.cores = chip.cores;
  board.cpu_mhz = CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ;
  const esp_app_desc_t* app = esp_app_get_description();
  board.version = app->version;
  board.idf = app->idf_ver;
  board.reset = reset_text(esp_reset_reason());
  board.uptime_s = esp_timer_get_time() / 1000000;
  constexpr std::uint32_t internal = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT, external = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
  board.internal_free = static_cast<std::uint32_t>(heap_caps_get_free_size(internal));
  board.internal_min = static_cast<std::uint32_t>(heap_caps_get_minimum_free_size(internal));
  board.internal_largest = static_cast<std::uint32_t>(heap_caps_get_largest_free_block(internal));
  board.psram_total = esp_psram_is_initialized() ? static_cast<std::uint32_t>(esp_psram_get_size()) : 0u;
  board.psram_free = static_cast<std::uint32_t>(heap_caps_get_free_size(external));
  board.psram_min = static_cast<std::uint32_t>(heap_caps_get_minimum_free_size(external));
  board.psram_largest = static_cast<std::uint32_t>(heap_caps_get_largest_free_block(external));
  std::uint32_t flash = 0;
  if (esp_flash_get_size(nullptr, &flash) == ESP_OK) board.flash_bytes = flash;
  board.temperature_c = temperature();
  add_interface(board, "ETH_DEF", "Ethernet");
  add_interface(board, "WIFI_STA_DEF", "Wi-Fi");
  radio(board.radio);
  slots(board);
  return board;
}

std::size_t dump_size() {
  std::size_t address = 0, size = 0;
  return esp_core_dump_image_get(&address, &size) == ESP_OK ? size : 0;
}

bool dump_read(std::size_t offset, void* into, std::size_t size) {
  std::size_t address = 0, whole = 0;
  if (esp_core_dump_image_get(&address, &whole) != ESP_OK || offset > whole || size > whole - offset) return false;
  return esp_flash_read(nullptr, into, static_cast<std::uint32_t>(address + offset), static_cast<std::uint32_t>(size)) == ESP_OK;
}

bool dump_erase() { return dump_size() != 0 && esp_core_dump_image_erase() == ESP_OK; }

}  // namespace armor::solarhmi::board_info
