// ARMOR-NODE-SOLAR-HMI - the start of the firmware: it says what the board is, starts screen, touch and cable network, and shows the board check screen. Set up from the serial console
// (core/panel_console.hpp), the solar pages show what ARMOR-SERVER says; everything starts off, and an order to a battery is sent only while a person has turned that on at the screen. NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <ctime>
#include <mutex>
#include <string>
#include <utility>

#include "admin_sources.hpp"
#include "voice_orders.hpp"
#include "voice_link.hpp"
#include "board.h"
#include "board_info.hpp"
#include "camera.hpp"
#include "config_import.hpp"
#include "crash_report.hpp"
#include "demo_plant.hpp"
#include "diag_ui.hpp"
#include "esp_app_desc.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_psram.h"
#include "esp_system.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "fw_trust.hpp"
#include "link.hpp"
#include "log_buffer.hpp"
#include "service_session.hpp"
#include "service_store.hpp"
#include "screen_model.hpp"
#include "gateway_rescue.hpp"
#include "ota.hpp"
#include "update_check.hpp"
#include "panel_config.hpp"
#include "panel_console.hpp"
#include "pin_gate.hpp"
#include "sdkconfig.h"
#include "tester_port.hpp"
#include "tester_store.hpp"
#include "tester_ui.hpp"
#include "simulator/tester_sim.hpp"
#include "screen_watchdog.hpp"
#include "sd_card.hpp"
#include "fw_files.hpp"
#include "sd_tools.hpp"
#include "server_firmware.hpp"
#include "audio.hpp"
#include "battery.hpp"
#include "wifi_cover.hpp"
#include "wifi_stats.hpp"
#include "wifi_watch.hpp"
#include "serial_console.hpp"
#include "store.hpp"
#include "psram_task.hpp"
#include "radio_about.hpp"
#include "radio_ota.hpp"
#include "ui.hpp"
#include "update_policy.hpp"
#include "web_panel.hpp"
#if CONFIG_SOLAR_WIFI
#include "solar_wifi.h"
#endif

// main/voice_config.json, carried in the image (EMBED_FILES, without an ending zero): the closed list of spoken orders.
extern "C" const char voice_config_start[] asm("_binary_voice_config_json_start");
extern "C" const char voice_config_end[] asm("_binary_voice_config_json_end");

namespace {

constexpr const char* TAG = "solar-hmi";

std::string g_chip, g_i2c = "-", g_touch = "not started", g_screen = "not started", g_ethernet_error, g_wifi = "not in this build";
bool g_screen_up = false;
bool g_camera = false;   // the front camera answered at the start: the screen offers Scan
std::atomic<std::uint32_t> g_drawn_s{0};   // when the drawing task last ran, in seconds since the start

// watchdog.guard (on by default, core/screen_watchdog.hpp): the task watchdog of the chip restarts the board when the drawing task stops reporting.
std::atomic<bool> g_wdt_on{false};
bool g_wdt_joined = false;   // only the drawing task touches it

void start_watchdog(bool enabled, int seconds) {
  namespace sw = armor::solarhmi::screenwatch;
  const std::uint32_t limit = sw::timeout_ms(enabled, seconds);
  if (limit == 0) return;
  esp_task_wdt_config_t config{};
  config.timeout_ms = limit;
#ifdef CONFIG_FREERTOS_NUMBER_OF_CORES
  config.idle_core_mask = (1u << CONFIG_FREERTOS_NUMBER_OF_CORES) - 1u;
#else
  config.idle_core_mask = 3u;
#endif
  config.trigger_panic = true;
  esp_err_t result = esp_task_wdt_reconfigure(&config);
  if (result == ESP_ERR_INVALID_STATE) result = esp_task_wdt_init(&config);   // the build did not start it
  if (result != ESP_OK) {
    ESP_LOGE(TAG, "the task watchdog could not be set to panic: %s", esp_err_to_name(result));
    return;
  }
  g_wdt_on.store(true);
  ESP_LOGW(TAG, "the task watchdog restarts the board when the screen stops for %u s (watchdog.guard)", static_cast<unsigned>(limit / 1000u));
}

// Called by the drawing task itself every second.
void report_to_watchdog() {
  namespace sw = armor::solarhmi::screenwatch;
  switch (sw::step(g_wdt_on.load(), g_wdt_joined)) {
    case sw::Step::kNothing: return;
    case sw::Step::kJoin:
      if (esp_task_wdt_add(nullptr) == ESP_OK) g_wdt_joined = true;
      else ESP_LOGE(TAG, "the drawing task could not join the watched tasks");
      return;
    case sw::Step::kReport: esp_task_wdt_reset(); return;
  }
}
std::uint32_t seconds_up() { return static_cast<std::uint32_t>(esp_timer_get_time() / 1000000); }
armor::solarhmi::PanelConfig g_config;   // the settings of this start; the console changes the stored ones, used at the next start
armor::solarhmi::PanelConfig g_edited;   // the settings being edited, by the console's task and by the keyboard of the screen
std::mutex g_config_lock;
std::mutex g_pin_lock;
std::string g_web_name;                   // a web user name typed and still without its password; under g_config_lock
armor::solarhmi::PinGate g_pin;          // under g_pin_lock: the screen and the console both use it
void follow_pin_policy();   // the rules of the PIN follow the settings at once, however they were changed (screen, console, web or a file); with g_config_lock held

std::int64_t now_ms() { return esp_timer_get_time() / 1000; }
std::atomic<bool> g_not_saved{false};     // the last setting changed at the screen could not be written to the flash
std::atomic<bool> g_restart_asked{false};   // by the web access; the main task restarts a second later, when the answer has left

std::string wifi_address() {
#if CONFIG_SOLAR_WIFI
  char text[20];
  solar_wifi_address(text, sizeof text);
  return text;
#else
  return "";
#endif
}

const char* reset_name(esp_reset_reason_t reason) {
  switch (reason) {
    case ESP_RST_POWERON: return "power on";
    case ESP_RST_SW: return "restart";
    case ESP_RST_PANIC: return "crash";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT: return "watchdog";
    case ESP_RST_BROWNOUT: return "low supply";
    case ESP_RST_USB: return "USB";
    default: return "other";
  }
}

std::string uptime_text() {
  const long long seconds = esp_timer_get_time() / 1000000;
  char text[32];
  std::snprintf(text, sizeof text, "%lld h %02lld min %02lld s", seconds / 3600, (seconds / 60) % 60, seconds % 60);
  return text;
}

// The time running and, when the run before did not end as asked, how it ended.
std::string uptime_and_end_text() {
  const std::string end = armor::solarhmi::crash::last_end();
  const std::string trace = armor::solarhmi::ota::install_trace();
  std::string text = end.empty() ? uptime_text() : uptime_text() + ", last end: " + end;
  if (!trace.empty()) text += "; " + trace;
  return text;
}

std::string memory_text() {
  std::uint32_t flash = 0;
  if (esp_flash_get_size(nullptr, &flash) != ESP_OK) flash = 0;
  const std::size_t psram = esp_psram_is_initialized() ? esp_psram_get_size() : 0;
  char text[128];
  std::snprintf(text, sizeof text, "flash %u MB, PSRAM %u MB, free internal %u KB, free PSRAM %u KB", static_cast<unsigned>(flash >> 20), static_cast<unsigned>(psram >> 20),
                static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) >> 10), static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) >> 10));
  return text;
}

// The rule of the time zone, so that the clock shows the local time.
void apply_time_zone(const std::string& id) {
  const armor::solarhmi::tz::Zone& zone = armor::solarhmi::tz::find(id);
  setenv("TZ", std::string(zone.posix).c_str(), 1);
  tzset();
}

// The time of the header, "14:05"; before the clock is set it reads 1970, and then there is no time to show.
std::string clock_text() {
  const std::time_t now = std::time(nullptr);
  if (now < 1577836800) return "--:--";   // the first of January 2020
  std::tm local{};
  localtime_r(&now, &local);
  char text[8];
  std::snprintf(text, sizeof text, "%02d:%02d", local.tm_hour, local.tm_min);
  return text;
}

// The facts of the About page: what image this is and whether it can be trusted (the hash of the program, the key its updates must be signed with).
// "87 % (3.98 V), 6000 mAh", "--" while no battery is read.
std::string battery_text() {
  const armor::solarhmi::battery::State own = armor::solarhmi::batt::state();
  if (!own.present) return "--";
  int capacity = 0;
  {
    std::lock_guard<std::mutex> guard(g_config_lock);
    capacity = g_edited.battery_capacity_mah;
  }
  char text[48];
  std::snprintf(text, sizeof text, "%d %% (%d.%02d V), %d mAh", own.percent, own.mv / 1000, own.mv % 1000 / 10, capacity);
  return text;
}

std::vector<std::pair<std::string, std::string>> about_facts() {
  const esp_app_desc_t* app = esp_app_get_description();
  char hash[17] = {0};
  esp_app_get_elf_sha256(hash, sizeof hash);
  char key[17] = {0};
  for (int i = 0; i < 8; ++i) std::snprintf(key + 2 * i, 3, "%02x", armor::fw_trust::kPublicKey[i]);
  std::uint8_t mac[6] = {0};
  esp_read_mac(mac, ESP_MAC_ETH);
  char mac_text[20];
  std::snprintf(mac_text, sizeof mac_text, "%02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  esp_chip_info_t chip;
  esp_chip_info(&chip);
  std::uint32_t flash = 0;
  if (esp_flash_get_size(nullptr, &flash) != ESP_OK) flash = 0;
  const std::size_t psram = esp_psram_is_initialized() ? esp_psram_get_size() : 0;
  char chip_text[48], memory[48];
  std::snprintf(chip_text, sizeof chip_text, "ESP32-P4 v%u.%u, %u cores", chip.revision / 100, chip.revision % 100, chip.cores);
  std::snprintf(memory, sizeof memory, "%u MB flash, %u MB PSRAM", static_cast<unsigned>(flash >> 20), static_cast<unsigned>(psram >> 20));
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
  std::vector<std::pair<std::string, std::string>> facts{
      {"about_version", std::string(app->version) + " (" + app->date + ")"},
      {"about_idf", app->idf_ver},
      {"about_image", hash},
      {"about_key", key},
      {"about_board", armor::solarhmi::board_name(kRevision3, kOldPanel, kWifi)},
      {"about_chip", chip_text},
      {"about_memory", memory},
      {"about_mac", mac_text},
      {"about_uptime", uptime_and_end_text()},
      {"about_battery", battery_text()},
  };
  if (kWifi) {   // the Wi-Fi link as the sampling task last saw it, and when the server last answered (nothing is asked of the radio here)
    for (auto& row : armor::solarhmi::cover::about_rows(armor::solarhmi::wifistats::now(), armor::solarhmi::net::answer_age_s())) facts.push_back(std::move(row));
  }
  return facts;
}

// The radio chip on the About pages (core/radio_about.hpp): the last answer of the C6 and what the Wi-Fi interface already holds. Nothing is asked of the C6 here, so the drawing
// task can call it.
std::vector<armor::solarhmi::radio::Fact> radio_about_facts() {
  std::string mac;
  bool joined = false;
  esp_netif_t* netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
  if (netif != nullptr) {
    std::uint8_t bytes[6] = {0};
    if (esp_netif_get_mac(netif, bytes) == ESP_OK) {
      char text[20];
      std::snprintf(text, sizeof text, "%02X:%02X:%02X:%02X:%02X:%02X", bytes[0], bytes[1], bytes[2], bytes[3], bytes[4], bytes[5]);
      mac = text;
    }
    esp_netif_ip_info_t info{};
    joined = esp_netif_get_ip_info(netif, &info) == ESP_OK && info.ip.addr != 0;
  }
  return armor::solarhmi::radio::about_facts(armor::solarhmi::radio_ota::seen(), mac, joined);
}

std::string ethernet_text() {
  if (!g_ethernet_error.empty()) return g_ethernet_error;
  char text[32];
  board_ethernet_text(text, sizeof text);
  return text;
}

armor::solarhmi::diag::Info check_info() {
  armor::solarhmi::diag::Info info;
  info.chip = g_chip;
  info.memory = memory_text();
  info.screen = g_screen;
  info.touch = g_touch;
  info.i2c = g_i2c;
  info.ethernet = ethernet_text();
  const std::string wifi = wifi_address();
  info.wifi = "ESP32-C6: " + (wifi.empty() ? g_wifi : wifi);
  const std::string rescue_network = armor::solarhmi::rescue::status();   // open only while a fixed address leaves the screen with no gateway
  if (!rescue_network.empty()) info.wifi += " | rescue network " + rescue_network;
#if CONFIG_SOLAR_CAMERA
  info.camera = armor::solarhmi::camera::description();
#else
  info.camera = "not looked for (SOLAR_CAMERA off in this build)";
#endif
  info.uptime = uptime_text();
  return info;
}

// The board check speaks the language chosen in the setup page (it was always English).
void show_check() {
  std::string language;
  {
    std::lock_guard<std::mutex> guard(g_config_lock);
    language = g_edited.language;
  }
  armor::solarhmi::diag::show(check_info, {}, language);
}

// A copy of the settings of now, taken under the lock.
armor::solarhmi::PanelConfig edited_config() {
  std::lock_guard<std::mutex> guard(g_config_lock);
  return g_edited;
}

// The checker of batteries and inverters: off until its warning has been read, read only, the thresholds from the settings partition (checker.json). NOT VERIFIED ON A BOARD.
void show_tester(bool inverters) {
  std::string language;
  {
    std::lock_guard<std::mutex> guard(g_config_lock);
    language = g_edited.language;
  }
  bool demo = false;
  {
    std::lock_guard<std::mutex> guard(g_config_lock);
    demo = g_config.demo;
  }
  armor::solarhmi::tester_ui::Context context;
  if (demo) {
    // a made-up unit in memory: no port of the board is opened, nothing is remembered or saved, and the stamp of a report says DEMO
    namespace sim = armor::solarhmi::tester::sim;
    static sim::SimLine made_up;
    made_up.sent.clear();
    made_up.responder = inverters ? sim::voltronic_pi30(sim::VoltronicUnit()) : sim::daly(sim::unbalanced_pack());
    context.line = &made_up;
    context.simulated = true;
    context.demo = true;
    context.now_ms = [] { return static_cast<std::uint64_t>(esp_timer_get_time() / 1000); };
    context.clock = [] { return std::string("DEMO"); };
    context.thresholds = [] { return armor::solarhmi::tester::Thresholds(); };
    armor::solarhmi::tester_ui::show(std::move(context), language, inverters ? armor::solarhmi::tester::Kind::kInverter : armor::solarhmi::tester::Kind::kBattery);
    return;
  }
  context.line = &armor::solarhmi::tester::board_line();
  context.load_choice = [](const std::string& kind) { return armor::solarhmi::tester::store::load_choice(kind); };
  context.save_choice = [](const std::string& kind, const std::string& value) { armor::solarhmi::tester::store::save_choice(kind, value); };
  context.now_ms = [] { return static_cast<std::uint64_t>(esp_timer_get_time() / 1000); };
  context.clock = [] {   // the stamp of a report: the date and the time, or nothing while the clock has not been set
    const std::time_t now = std::time(nullptr);
    if (now < 1577836800) return std::string();
    std::tm local{};
    localtime_r(&now, &local);
    char text[48];
    std::snprintf(text, sizeof text, "%04d-%02d-%02d %02d:%02d", local.tm_year + 1900, local.tm_mon + 1, local.tm_mday, local.tm_hour, local.tm_min);
    return std::string(text);
  };
  context.thresholds = [] { return armor::solarhmi::tester::store::load_thresholds(nullptr); };
  context.save = [](const std::string& kind, const std::string& text, const std::string& json) { return armor::solarhmi::tester::store::save_report(kind, text, json); };
#if CONFIG_SOLAR_TESTER_ADAPTER
  context.adapter = true;
#endif
  context.can_ack = edited_config().can_ack;
  armor::solarhmi::tester_ui::show(std::move(context), language, inverters ? armor::solarhmi::tester::Kind::kInverter : armor::solarhmi::tester::Kind::kBattery);
}

// What the web access asks of the board for its pages.

// The settings (a copy taken under the lock; passwords only with a passphrase and encrypted) and the log, to a new folder of the card.
std::string export_settings_and_log(const std::string& passphrase, std::string& folder) {
  armor::solarhmi::PanelConfig copy;
  {
    std::lock_guard<std::mutex> guard(g_config_lock);
    copy = g_edited;
  }
  return armor::solarhmi::sdtools::export_to_card(copy, passphrase, folder);
}

// ---- an export with the passwords asked at the screen: the rounds of the passphrase run in a task of their own ----
struct ExportJob {
  std::mutex lock;
  bool running = false, ready = false;
  std::string passphrase, folder, error;   // the passphrase is wiped when read
};
ExportJob g_export;

void export_task(void*) {
  std::string passphrase, folder;
  {
    std::lock_guard<std::mutex> guard(g_export.lock);
    passphrase.swap(g_export.passphrase);
  }
  std::string error = export_settings_and_log(passphrase, folder);
  std::fill(passphrase.begin(), passphrase.end(), '\0');
  {
    std::lock_guard<std::mutex> guard(g_export.lock);
    g_export.folder = std::move(folder);
    g_export.error = std::move(error);
    g_export.running = false;
    g_export.ready = true;
  }
  vTaskDelete(nullptr);
}

bool export_begin(const std::string& passphrase) {
  {
    std::lock_guard<std::mutex> guard(g_export.lock);
    if (g_export.running) return false;
    g_export.running = true;
    g_export.ready = false;
    g_export.passphrase = passphrase;
  }
  if (xTaskCreate(export_task, "sd-export", 10240, nullptr, 2, nullptr) != pdPASS) {
    std::lock_guard<std::mutex> guard(g_export.lock);
    std::fill(g_export.passphrase.begin(), g_export.passphrase.end(), '\0');
    g_export.passphrase.clear();
    g_export.running = false;
    return false;
  }
  return true;
}

bool export_take(std::string& folder, std::string& error) {
  std::lock_guard<std::mutex> guard(g_export.lock);
  if (!g_export.ready) return false;
  g_export.ready = false;
  folder = g_export.folder;
  error = g_export.error;
  return true;
}

// ---- settings exported to the card taken back (core/config_import.hpp) ----
// What a file would change, made against a copy of the settings of now; the passphrase turns into the key with the SHA of the chip.
armor::solarhmi::restore::Preview import_preview(const std::string& text, const std::string& passphrase) {
  armor::solarhmi::PanelConfig copy;
  {
    std::lock_guard<std::mutex> guard(g_config_lock);
    copy = g_edited;
  }
  return armor::solarhmi::restore::preview(copy, text, passphrase, &armor::solarhmi::sdtools::derive_key);
}

// Saves what a preview would leave, as a whole, only when the settings are still the ones it was made against. `source`: the browser that asked (0: the screen), so that a list
// of allowed networks that would shut it out is refused as a change from the web is. "" saved; otherwise "changed", "would_lock_out" or "not_saved".
std::string import_apply(const armor::solarhmi::restore::Preview& preview, std::uint32_t source) {
  std::lock_guard<std::mutex> guard(g_config_lock);
  if (!armor::solarhmi::restore::same_settings(g_edited, preview.base)) return "changed";
  if (source != 0 && preview.next.web_sources != g_edited.web_sources && !armor::adminsrc::allowed(source, preview.next.web_sources)) return "would_lock_out";
  if (!armor::solarhmi::store::save_config(preview.next)) return "not_saved";
  g_edited = preview.next;
  follow_pin_policy();
  armor::solarhmi::net::allow_orders(g_edited.battery_orders);
  apply_time_zone(g_edited.time_zone);
  armor::solarhmi::wifiwatch::set_prefer(g_edited.wifi_prefer);   // the choice of the network follows at once
  ESP_LOGW(TAG, "settings taken from a file: %u changed, %u passwords replaced%s", static_cast<unsigned>(preview.lines.size()), static_cast<unsigned>(preview.secrets.size()),
           preview.restart ? ", restarting" : "");
  return "";
}

// The reading for the screen runs in a task of its own, so that the drawing task never waits for the card or the rounds of a passphrase.
struct ImportJob {
  std::mutex lock;
  bool running = false, ready = false;
  std::string folder, passphrase;              // what to read; the passphrase is wiped when read
  armor::solarhmi::restore::Preview result;    // the last reading; applied only by import_take's caller through import_apply
  bool held = false;                           // `result` was handed to the screen and may be applied
};
ImportJob g_import;

void import_task(void*) {
  std::string folder, passphrase;
  {
    std::lock_guard<std::mutex> guard(g_import.lock);
    folder = g_import.folder;
    passphrase.swap(g_import.passphrase);
  }
  std::string text;
  armor::solarhmi::restore::Preview preview;
  const std::string error = armor::solarhmi::sdtools::read_export(folder, text);
  if (error.empty()) preview = import_preview(text, passphrase);
  else preview.error = error;
  std::fill(passphrase.begin(), passphrase.end(), '\0');
  ESP_LOGI(TAG, "settings file %s read: %s (stack left %u)", folder.c_str(), preview.error.empty() ? "ready" : preview.error.c_str(), static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
  {
    std::lock_guard<std::mutex> guard(g_import.lock);
    g_import.result = std::move(preview);
    g_import.running = false;
    g_import.ready = true;
  }
  vTaskDelete(nullptr);
}

bool import_begin(const std::string& folder, const std::string& passphrase) {
  {
    std::lock_guard<std::mutex> guard(g_import.lock);
    if (g_import.running) return false;
    g_import.running = true;
    g_import.ready = false;
    g_import.held = false;
    g_import.result = armor::solarhmi::restore::Preview{};
    g_import.folder = folder;
    g_import.passphrase = passphrase;
  }
  if (xTaskCreate(import_task, "sd-import", 10240, nullptr, 2, nullptr) != pdPASS) {
    std::lock_guard<std::mutex> guard(g_import.lock);
    std::fill(g_import.passphrase.begin(), g_import.passphrase.end(), '\0');
    g_import.passphrase.clear();
    g_import.running = false;
    return false;
  }
  return true;
}

bool import_take(armor::solarhmi::ui::ImportView& out) {
  std::lock_guard<std::mutex> guard(g_import.lock);
  if (!g_import.ready) return false;
  g_import.ready = false;
  const armor::solarhmi::restore::Preview& found = g_import.result;
  out = armor::solarhmi::ui::ImportView{};
  out.folder = g_import.folder;
  out.error = found.error;
  out.key = found.key;
  out.has_secrets = found.has_secrets;
  out.restart = found.restart;
  out.orders_off = found.orders_off;
  out.lines = found.lines;
  out.secrets = found.secrets;
  out.unknown = found.unknown;
  out.refused = found.refused;
  out.missing = found.missing;
  g_import.held = found.error.empty();
  return true;
}

void import_forget() {
  std::lock_guard<std::mutex> guard(g_import.lock);
  g_import.held = false;
  if (!g_import.running) g_import.result = armor::solarhmi::restore::Preview{};   // the passwords it would set go with it
}

// May the person at the screen change things now: a PIN session, or a screen that has neither a PIN nor a server yet.
bool screen_may_set_up() {
  std::lock_guard<std::mutex> guard(g_pin_lock);
  return armor::solarhmi::setup_allowed(g_pin.record().set, g_pin.unlocked(now_ms()), g_config.demo || g_config.server_ready());
}

// The second touch of the screen: the PIN session is asked again here, whatever the screen offered.
std::string import_apply_from_screen() {
  if (!screen_may_set_up()) return "locked";
  armor::solarhmi::restore::Preview preview;
  {
    std::lock_guard<std::mutex> guard(g_import.lock);
    if (!g_import.held || g_import.running) return "nothing_read";
    preview = g_import.result;
    g_import.held = false;
    g_import.result = armor::solarhmi::restore::Preview{};
  }
  const std::string error = import_apply(preview, 0);
  if (!error.empty()) return error;
  if (!preview.restart) return "";
  g_restart_asked.store(true);   // the main task restarts a second later, when the screen has said so
  return "restart";
}

armor::solarhmi::web::Sources web_sources() {
  armor::solarhmi::web::Sources sources;
  sources.settings = [] {
    std::lock_guard<std::mutex> guard(g_config_lock);
    return g_edited;
  };
  sources.facts = [] {
    armor::solarhmi::web::BoardFacts facts;
    char address[20];
    board_ethernet_address(address, sizeof address);
    facts.ethernet_address = address;
    facts.wifi_address = wifi_address();
    facts.link_result = armor::solarhmi::net::last_result();
    facts.update_available = armor::solarhmi::update_check::available();
    facts.update_state = armor::solarhmi::update_check::state();
    {
      const armor::solarhmi::update_check::Look look = armor::solarhmi::update_check::last_look();
      facts.update_look_age_s = look.age_s;
      facts.update_look_reason = look.reason;
    }
    facts.progress = armor::solarhmi::ota::progress();
    facts.update_checking = armor::solarhmi::update_check::checking();
    facts.version = esp_app_get_description()->version;
    facts.board = armor::solarhmi::ota::board();
    facts.about = about_facts();
    facts.radio = radio_about_facts();
    {
      const armor::solarhmi::serverfw::Status server = armor::solarhmi::serverfw::status();
      facts.server_fw_state = server.state;
      facts.server_fw_version = server.version;
    }
    facts.wifi_using = armor::solarhmi::wifiwatch::using_network();
    return facts;
  };
  sources.change = [](const std::string& body, std::uint32_t source) {
    std::lock_guard<std::mutex> guard(g_config_lock);
    armor::solarhmi::PanelConfig next = g_edited;
    armor::solarhmi::web::Change change = armor::solarhmi::web::apply_change(next, body, source);
    if (!change.error.empty()) return change;
    if (!armor::solarhmi::store::save_config(next)) return armor::solarhmi::web::Change{500, "not_saved", "", false};
    g_edited = next;
    follow_pin_policy();
    armor::solarhmi::net::allow_orders(g_edited.battery_orders);
    apply_time_zone(g_edited.time_zone);
    armor::solarhmi::wifiwatch::set_prefer(g_edited.wifi_prefer);   // the choice of the network follows at once
    return change;
  };
  sources.install = [] { return armor::solarhmi::update_check::install(); };
  sources.board = [] {
    armor::solarhmi::web::Board board = armor::solarhmi::board_info::read();
    board.variant = armor::solarhmi::ota::board();
    board.battery = battery_text();
    board.link = armor::solarhmi::net::last_result();
    board.local_time = clock_text();
    std::lock_guard<std::mutex> guard(g_config_lock);
    board.time_zone = g_edited.time_zone;
    if (!g_edited.host.empty()) board.server = g_edited.host + ":" + std::to_string(g_edited.port);
    board.server_tls = g_edited.tls;
    if (g_config.demo) board.demo_radio = armor::solarhmi::demo::radio_at(seconds_up());   // beside the real one, marked as made up
    return board;
  };
  sources.forget = [] { return armor::solarhmi::store::forget(); };
  sources.check = [] { return armor::solarhmi::update_check::check_now(); };
  sources.upload = [](std::size_t length, const std::string& signature, const armor::solarhmi::ota::Receive& receive) {
    if (!armor::solarhmi::update_check::begin_upload()) return std::string("busy");
    const std::string error = armor::solarhmi::ota::install_upload(length, signature, receive);
    armor::solarhmi::update_check::end_upload(error);
    return error;
  };
  sources.restart = [] { g_restart_asked.store(true); };
  sources.slot_switch = [] { return armor::solarhmi::ota::switch_slot(); };
  sources.slot_copy = [] { return armor::solarhmi::ota::start_copy(); };
  sources.card_export = [](const std::string& passphrase, std::string& folder) { return export_settings_and_log(passphrase, folder); };
  sources.card_install = [](const std::string& path) { return armor::solarhmi::sdtools::install_from_card(path); };
  sources.import_list = [](std::vector<std::string>& folders) { return armor::solarhmi::sdtools::list_exports(folders); };
  sources.import_read = [](const std::string& folder, std::string& text) { return armor::solarhmi::sdtools::read_export(folder, text); };
  sources.import_preview = import_preview;
  sources.import_apply = import_apply;
#if CONFIG_SOLAR_WIFI
  sources.radio_update = [] { return armor::solarhmi::radio_ota::start(); };
#endif
  sources.server_look = [] { return armor::solarhmi::serverfw::look(edited_config()); };
  sources.server_install = [] { return armor::solarhmi::serverfw::install(edited_config()); };
  sources.card_images = [](std::vector<std::string>& paths) { return armor::solarhmi::sdtools::list_images(paths); };
  // preparing an equipment firmware from the card: the card is read and a line is noted, never sent (core/web_firmware.hpp); the screen and the browser share the one reading
  sources.firmware = [](const std::string& uri, std::string_view language) {
    const armor::solarhmi::net::View view = armor::solarhmi::net::view();
    const bool live = view.link == armor::solarhmi::Link::kOnline && !armor::solarhmi::net::demo();
    return armor::solarhmi::web::firmware_json(armor::solarhmi::fwfiles::list(armor::solarhmi::web::firmware_folder(uri)), armor::solarhmi::fwfiles::reading(), view.snapshot, live, language);
  };
  sources.firmware_order = [](const std::string& body) {
    const armor::solarhmi::net::View view = armor::solarhmi::net::view();
    const bool demo = armor::solarhmi::net::demo();
    armor::solarhmi::web::FirmwareBoard board;
    board.list = [](const std::string& folder) { return armor::solarhmi::fwfiles::list(folder); };
    board.reading = [] { return armor::solarhmi::fwfiles::reading(); };
    board.choose = [](const std::string& name) { armor::solarhmi::fwfiles::choose(name); };
    board.record = [](const std::string& line) { return armor::solarhmi::fwfiles::record(line); };
    return armor::solarhmi::web::firmware_order(body, demo, view.snapshot, view.link == armor::solarhmi::Link::kOnline && !demo, board);
  };
  return sources;
}

armor::solarhmi::ui::State screen_state() {
  static std::string last_address;
  static std::uint32_t generation = 0;
  static std::uint32_t last_answer = 0;
  static std::string last_update;
  armor::solarhmi::ui::State state;
  state.version = esp_app_get_description()->version;
  {
    std::lock_guard<std::mutex> guard(g_config_lock);
    state.language = g_edited.language;
    state.orders_on = g_edited.battery_orders;
    state.voice_orders = g_edited.voice_orders;
    state.spoken_repeat = g_edited.sound_repeat && g_edited.voice_on && g_edited.sound_on;
    state.view_bank = g_edited.view_bank;
    state.view_topology = g_edited.view_topology;
    state.alert_silence = g_edited.alert_silence;
    state.voice = armor::solarhmi::net::voice_turn();
    state.silence = armor::solarhmi::net::silence_view();
    armor::solarhmi::net::allow_silence(g_edited.alert_silence);
    state.wifi_prefer = g_edited.wifi_prefer;
    state.alarm_forget_s = g_edited.alarm_forget_s;
    state.limits = armor::solarhmi::thresholds_of(g_edited);   // the levels of the alarms come from the settings
    armor::solarhmi::net::allow_orders(g_edited.battery_orders);
  }
  state.demo = g_config.demo;
  state.configured = state.demo || g_config.server_ready();
  state.refresh_ok = !state.demo && g_config.link_on && g_config.server_ready();   // the link runs, so a try can be asked for
  state.update_available = armor::solarhmi::update_check::available();
  state.update_state = armor::solarhmi::update_check::state();
  {
    const armor::solarhmi::update_check::Look look = armor::solarhmi::update_check::last_look();
    state.update_look_age_s = look.age_s;
    state.update_look_reason = look.reason;
    state.update_latest = look.latest;
    state.update_checking = armor::solarhmi::update_check::checking();
  }
  state.update_progress_now = armor::solarhmi::ota::progress();
  {
    const armor::solarhmi::serverfw::Status server = armor::solarhmi::serverfw::status();
    state.server_fw_state = server.state;
    state.server_fw_version = server.version;
  }
  state.wifi_using = armor::solarhmi::wifiwatch::using_network();
  state.board_battery = armor::solarhmi::batt::state();
  if (g_config.demo) state.board_battery = {true, 3900, 68, false};   // made up, like the rest of the demonstration
  char address[20];
  board_ethernet_address(address, sizeof address);
  state.address = address;
  if (state.address.empty()) state.address = wifi_address();
  {
    std::lock_guard<std::mutex> guard(g_pin_lock);
    state.pin_set = g_pin.record().set;
    state.pin_session = g_pin.unlocked(now_ms());
    state.pin_locked_s = static_cast<int>((g_pin.locked_for_ms(now_ms()) + 999) / 1000);
  }
  armor::solarhmi::net::View view = armor::solarhmi::net::view(last_answer);   // only this task asks, so `last_answer` is what the screen holds
  state.link = view.link;
  {   // the coverage icon: the figures the sampling task of the radio took (the drawing task never asks the radio), the thresholds of the settings and the state of the reading link
    armor::solarhmi::cover::Bars bars;
    int margin_db = armor::solarhmi::cover::kHysteresisDb;
    {
      std::lock_guard<std::mutex> guard(g_config_lock);
      armor::solarhmi::cover::read_bars(g_edited.wifi_bars, bars);   // a text that cannot be read leaves the usual levels
      margin_db = g_edited.wifi_hysteresis_db;
    }
    const armor::solarhmi::cover::Wifi sampled = armor::solarhmi::wifistats::now();
    static int shown_bars = 0;   // what the icon showed last (the drawing task is the only one here): a bar is lost only when the signal is a few dB under its level
    state.cover = armor::solarhmi::cover::cover_of(g_config.wifi_on, sampled.joined, sampled.rssi, address[0] != '\0', state.configured && !state.demo && !g_config.demo, view.link == armor::solarhmi::Link::kOnline, bars, shown_bars, margin_db);
    shown_bars = state.cover.kind == armor::solarhmi::cover::Kind::kOk || state.cover.kind == armor::solarhmi::cover::Kind::kNoServer ? state.cover.bars : 0;
  }
  state.server_allows = view.orders_enabled;
  state.account_may = view.orders_may;
  state.account_no_pin = view.orders_no_pin;
  state.battery_order = armor::solarhmi::net::order_view();
  if (state.demo) state.orders_on = false;
  state.snapshot_kept = view.snapshot_kept;
  state.snapshot = std::move(view.snapshot);
  state.notices = std::move(view.notices);
  const std::string update_now = state.update_available + "|" + state.update_state + "|" + state.update_look_reason + (state.update_look_age_s < 0 ? "|never" : "|looked") + state.update_latest + (state.update_checking ? "|asking" : "") + "|" + state.server_fw_state + state.server_fw_version + "|" + state.wifi_using + "|" + state.wifi_prefer;
  if (state.address != last_address || view.generation != last_answer || update_now != last_update) {
    last_address = state.address;
    last_answer = view.generation;
    last_update = update_now;
    ++generation;
  }
  {
    const armor::solarhmi::sd::Status card = armor::solarhmi::sd::status();
    state.sd_state = static_cast<int>(card.state);
    state.sd_total = card.total;
    state.sd_free = card.free;
  }
  state.web_running = armor::solarhmi::web::running();
  state.web_state = armor::solarhmi::web::state();
  {
    std::lock_guard<std::mutex> guard(g_config_lock);
    state.web_on = g_edited.web_on;
    state.web_http = g_edited.web_http;
  }
  state.web_fingerprint = armor::solarhmi::web::fingerprint();
  state.radio = armor::solarhmi::radio_ota::seen();
  if (state.demo) state.demo_radio = armor::solarhmi::demo::radio_at(seconds_up());
  state.generation = generation;
  return state;
}

// The screen's PIN pad. The record, with its count of wrong tries, is written before the answer is shown.
armor::solarhmi::PinResult unlock(const std::string& digits) {
  std::lock_guard<std::mutex> guard(g_pin_lock);
  const armor::solarhmi::PinResult result = g_pin.enter(digits, now_ms());
  armor::solarhmi::store::save_pin(g_pin.record());
  return result;
}

// A PIN typed on the glass (setup page): the first one, or a new one inside an open session. The person who set it stays in the session, so that the setup in progress goes on.
bool set_pin_from_screen(const std::string& digits) {
  std::lock_guard<std::mutex> guard(g_pin_lock);
  armor::solarhmi::Salt salt{};
  armor::solarhmi::store::random_bytes(salt.data(), salt.size());
  if (!g_pin.set_pin(digits, salt, now_ms())) return false;   // not 4 to 10 digits
  if (!armor::solarhmi::store::save_pin(g_pin.record())) ESP_LOGW(TAG, "the PIN is set until the next restart: it could not be saved");
  g_pin.enter(digits, now_ms());
  return true;
}

void follow_pin_policy() {
  std::lock_guard<std::mutex> pin(g_pin_lock);
  g_pin.set_policy(armor::solarhmi::pin_policy(g_edited));
}

// One line of the serial console. It runs in the console's task.
void on_console(const std::string& line) {
  using armor::solarhmi::ConsoleAction;
  namespace store = armor::solarhmi::store;
  std::unique_lock<std::mutex> config_guard(g_config_lock);   // the screen writes the same settings
  const armor::solarhmi::ConsoleResult result = armor::solarhmi::console_line(g_edited, line);
  if (!result.answer.empty()) std::printf("%s\n", result.answer.c_str());
  armor::solarhmi::net::allow_orders(g_edited.battery_orders);   // "forget" empties the settings
  // a PIN set or forgotten from the console is not the person who turned the orders on: the switch goes off
  if ((result.action == ConsoleAction::kSetPin || result.action == ConsoleAction::kForgetPin) && g_edited.battery_orders) {
    g_edited.battery_orders = false;
    armor::solarhmi::net::allow_orders(false);
    if (!store::save_config(g_edited)) std::printf("could not be saved\n");
  }
  switch (result.action) {
    case ConsoleAction::kSave:
      if (!store::save_config(g_edited)) std::printf("could not be saved\n");
      follow_pin_policy();
      apply_time_zone(g_edited.time_zone);   // the clock follows a change of the zone at once
      armor::solarhmi::wifiwatch::set_prefer(g_edited.wifi_prefer);   // and the choice of the network
      break;
    case ConsoleAction::kShow: {
      std::lock_guard<std::mutex> guard(g_pin_lock);
      std::printf("%s\nlink now: %s\n", armor::solarhmi::config_summary(g_edited, g_pin.record().set).c_str(), armor::solarhmi::net::last_result());
      break;
    }
    case ConsoleAction::kSetPin: {
      std::lock_guard<std::mutex> guard(g_pin_lock);
      armor::solarhmi::Salt salt{};
      store::random_bytes(salt.data(), salt.size());
      const armor::solarhmi::PinRecord before = g_pin.record();
      g_pin.restore(armor::solarhmi::PinRecord{}, now_ms());   // whoever types here holds the board: a new PIN replaces the old one
      if (!g_pin.set_pin(result.argument, salt, now_ms())) {
        g_pin.restore(before, now_ms());
        std::printf("the PIN was not set: 4 to 10 digits\n");
      } else if (!store::save_pin(g_pin.record())) {
        std::printf("the PIN is set until the next restart: it could not be saved\n");
      } else {
        std::printf("the PIN is set\n");
      }
      break;
    }
    case ConsoleAction::kForgetPin: {
      std::lock_guard<std::mutex> guard(g_pin_lock);
      g_pin.restore(armor::solarhmi::PinRecord{}, now_ms());
      std::printf("%s\n", store::save_pin(g_pin.record()) ? "the PIN is forgotten" : "could not be saved");
      break;
    }
    case ConsoleAction::kForgetAll: {
      std::lock_guard<std::mutex> guard(g_pin_lock);
      g_pin.restore(armor::solarhmi::PinRecord{}, now_ms());
      armor::solarhmi::web::forget_account();
      if (!store::forget()) std::printf("could not be erased\n");
      break;
    }
    case ConsoleAction::kWebAccount: {
      const std::size_t space = result.argument.find(' ');
      const bool made = armor::solarhmi::web::set_account(result.argument.substr(0, space), result.argument.substr(space + 1));
      std::printf("%s\n", made ? "the web account is set" : "not set: a name of 3 to 32 of a-z 0-9 _ . - and a password of 8 to 64 characters");
      break;
    }
    case ConsoleAction::kWebForget:
      std::printf("%s\n", armor::solarhmi::web::forget_account() ? "the web account is forgotten" : "could not be saved");
      break;
    case ConsoleAction::kUpdate: {
      config_guard.unlock();   // a download takes long
      const std::string error = armor::solarhmi::ota::install(result.argument);
      if (error.empty()) std::printf("installed: type restart to run it\n");
      else std::printf("not installed: %s\n", error.c_str());
      break;
    }
    case ConsoleAction::kSlots:
      for (const armor::solarhmi::web::Slot& slot : armor::solarhmi::ota::slots())
        std::printf("%s: %s %s%s%s\n", slot.name.c_str(), slot.version.empty() ? "empty" : slot.version.c_str(), slot.state.c_str(), slot.running ? " (running)" : "", slot.next_boot ? " (starts next)" : "");
      if (!armor::solarhmi::ota::copy_result().empty()) std::printf("last copy: %s\n", armor::solarhmi::ota::copy_result().c_str());
      break;
    case ConsoleAction::kSlotCopy: {
      const std::string error = armor::solarhmi::ota::start_copy();
      std::printf("%s%s\n", error.empty() ? "copying: type slots to see how it ended" : "not copied: ", error.c_str());
      break;
    }
    case ConsoleAction::kSlotSwitch: {
      config_guard.unlock();   // the whole slot is read
      const std::string error = armor::solarhmi::ota::switch_slot();
      std::printf("%s%s\n", error.empty() ? "done: type restart to start the other slot" : "not switched: ", error.c_str());
      break;
    }
    case ConsoleAction::kRestart:
      vTaskDelay(pdMS_TO_TICKS(200));
      esp_restart();
      break;
    default:
      break;
  }
}

#if CONFIG_SOLAR_WIFI
// The search of Wi-Fi networks: it waits for the radio (the ESP32-C6), so with watchdog.guard on it runs in a task of its own (core/screen_watchdog.hpp: ScanHandoff).
armor::solarhmi::screenwatch::ScanHandoff<std::vector<armor::solarhmi::ui::WifiNetwork>> g_scan;

std::vector<armor::solarhmi::ui::WifiNetwork> search_networks() {
  std::vector<armor::solarhmi::ui::WifiNetwork> found;
  solar_wifi_network_t list[20];
  const int count = solar_wifi_scan(list, 20);
  if (count < 0) {
    ESP_LOGW(TAG, "the search of Wi-Fi networks failed: %s", esp_err_to_name(static_cast<esp_err_t>(-count)));
    return found;
  }
  for (int i = 0; i < count; ++i) found.push_back({list[i].ssid, list[i].rssi, list[i].secure != 0});
  ESP_LOGI(TAG, "%d Wi-Fi network(s) found", count);
  return found;
}
#endif

void start_screen() {
  esp_err_t error = board_display_start();
  if (error != ESP_OK) {
    ESP_LOGE(TAG, "the panel did not start: %s", esp_err_to_name(error));
    return;
  }
  lv_display_t* display = nullptr;
  error = board_lvgl_start(&display);
  if (error != ESP_OK) {
    ESP_LOGE(TAG, "LVGL did not start: %s", esp_err_to_name(error));
    return;
  }
  char panel[96];
#if CONFIG_SOLAR_LCD_PANEL_OLD
  const char* const kind = "old panel";
#else
  const char* const kind = "new panel (V2)";
#endif
  std::snprintf(panel, sizeof panel, "JD9165 1024x600, %s, %d MHz, h back porch %d", kind, CONFIG_SOLAR_LCD_DPI_CLOCK_MHZ, CONFIG_SOLAR_LCD_HBP);
  g_screen = panel;

  int address = 0;
  error = board_touch_start(display, &address);
  if (error == ESP_OK) {
    char touch[64];
    std::snprintf(touch, sizeof touch, "GT911 at 0x%02X, %d x %d", address, CONFIG_SOLAR_TOUCH_WIDTH, CONFIG_SOLAR_TOUCH_HEIGHT);
    g_touch = touch;
  } else {
    g_touch = std::string("no touch: ") + esp_err_to_name(error);
  }

  if (!lvgl_port_lock(0)) return;
  armor::solarhmi::ui::Actions actions;
  actions.diagnostics = show_check;
  actions.tester = show_tester;   // in the demonstration mode it answers with made-up units and touches no port
  actions.unlock = unlock;
  actions.lock = [] {
    std::lock_guard<std::mutex> guard(g_pin_lock);
    g_pin.close();
  };
  actions.touched = [] {
    std::lock_guard<std::mutex> guard(g_pin_lock);
    g_pin.touch(now_ms());
  };
  actions.value = [](const std::string& key) {
    if (key == "pin") {   // the PIN is never given back: only whether there is one
      std::lock_guard<std::mutex> guard(g_pin_lock);
      return std::string(g_pin.record().set ? "*" : "");
    }
    std::lock_guard<std::mutex> guard(g_config_lock);
    if (key == "web.user") return g_web_name.empty() ? armor::solarhmi::web::account_name() : g_web_name;
    if (key == "web.password") return std::string(armor::solarhmi::web::account_name().empty() ? "" : "*");   // never given back
    return armor::solarhmi::screen_value(g_edited, key);
  };
  actions.save_failed = [] { return g_not_saved.load(); };
  actions.apply = [](const std::string& key, const std::string& value) {
    g_not_saved = false;
    if (key == "pin") return value.empty() || set_pin_from_screen(value);   // empty: left as it was
    std::lock_guard<std::mutex> guard(g_config_lock);
    if (key == "web.user") {   // kept until its password is typed
      if (!armor::auth::valid_user_name(value)) return false;
      g_web_name = value;
      return true;
    }
    if (key == "web.password") {
      std::string name = g_web_name.empty() ? armor::solarhmi::web::account_name() : g_web_name;
      if (name.empty()) name = "admin";
      if (!armor::solarhmi::web::set_account(name, value)) return false;
      g_web_name.clear();
      return true;
    }
    const auto applied = armor::solarhmi::apply_setting(g_edited, key, value, [](const armor::solarhmi::PanelConfig& next) { return armor::solarhmi::store::save_config(next); });
    g_not_saved = applied == armor::solarhmi::Applied::kNotSaved;
    const bool saved = applied == armor::solarhmi::Applied::kApplied;
    if (saved && key == "time.zone") apply_time_zone(g_edited.time_zone);   // the clock follows at once
    if (saved && key == "wifi.prefer") armor::solarhmi::wifiwatch::set_prefer(g_edited.wifi_prefer);   // so does the network the screen stays on
    if (saved && key == "pin.unlock") {   // the time the settings stay open follows at once, for the open session too
      std::lock_guard<std::mutex> pin(g_pin_lock);
      g_pin.set_policy(armor::solarhmi::pin_policy(g_edited));
    }
    return saved;
  };
  actions.restart = [] { esp_restart(); };
  // the orders to a battery: the switch and each step are asked of the PIN session again here, whatever the screen offered
  actions.orders_switch = [](bool on) {
    g_not_saved = false;
    std::lock_guard<std::mutex> config_guard(g_config_lock);
    bool pin_set = false, session = false;
    {
      std::lock_guard<std::mutex> guard(g_pin_lock);
      pin_set = g_pin.record().set;
      session = g_pin.unlocked(now_ms());
    }
    const auto kept = armor::solarhmi::keep_battery_orders(
        g_edited, on, pin_set, session, [](const armor::solarhmi::PanelConfig& next) { return armor::solarhmi::store::save_config(next); }, [] { armor::solarhmi::net::allow_orders(false); });
    g_not_saved = kept == armor::solarhmi::Applied::kNotSaved;
    if (kept != armor::solarhmi::Applied::kApplied) return false;
    armor::solarhmi::net::allow_orders(g_edited.battery_orders);
    return true;
  };
  actions.order_start = [](const std::string& node, int port, const std::string& serial, const std::string& pin, const std::string& op) {
    {
      std::lock_guard<std::mutex> guard(g_pin_lock);
      if (!g_pin.unlocked(now_ms())) return false;
    }
    return armor::solarhmi::net::order_start(node, port, serial, pin, op);
  };
  actions.order_execute = [](const std::string& serial, const std::string& pin) {
    {
      std::lock_guard<std::mutex> guard(g_pin_lock);
      if (!g_pin.unlocked(now_ms())) return false;
    }
    return armor::solarhmi::net::order_execute(serial, pin);
  };
  actions.order_dismiss = [] { armor::solarhmi::net::order_dismiss(); };
  actions.order_history = [] { return armor::solarhmi::net::order_history(); };
  actions.update_install = [] { return armor::solarhmi::update_check::install(); };
  actions.update_check_now = [] { return armor::solarhmi::update_check::check_now(); };
  actions.slots = [] { return armor::solarhmi::ota::slots(); };
  actions.slot_switch = [] { return armor::solarhmi::ota::switch_slot(); };
  actions.slot_copy = [] { return armor::solarhmi::ota::start_copy(); };
  actions.slot_copy_result = [] { return armor::solarhmi::ota::copy_result(); };
  actions.board_figures = [] {
    const armor::solarhmi::web::Board board = armor::solarhmi::board_info::read();
    const auto kib = [](std::uint32_t bytes) { return std::to_string(bytes / 1024u) + " KB"; };
    std::vector<std::pair<std::string, std::string>> figures;
    figures.emplace_back("figure_uptime", uptime_text());
    const std::string end = armor::solarhmi::crash::last_end();
    const std::string trace = armor::solarhmi::ota::install_trace();
    figures.emplace_back("figure_reset", (end.empty() ? board.reset : end) + (trace.empty() ? std::string() : "; " + trace));
    figures.emplace_back("figure_internal", kib(board.internal_free) + " (min " + kib(board.internal_min) + ")");
    figures.emplace_back("figure_psram", kib(board.psram_free) + " / " + kib(board.psram_total));
    figures.emplace_back("figure_chip", board.chip);
    figures.emplace_back("figure_temperature", board.temperature_c ? armor::solarhmi::format_number(*board.temperature_c, 1) + " °C" : std::string("--"));
    return figures;
  };
  actions.log_tail = [] {
    std::uint32_t next = 0;
    std::string tail;
    for (int piece = 0; piece < 64; ++piece) {
      std::uint32_t after = next;
      const std::string text = armor::solarhmi::logbuf::read(next, after);
      if (text.empty()) break;
      tail += text;
      if (tail.size() > 3000) tail.erase(0, tail.size() - 3000);
      next = after;
    }
    return tail;
  };
  actions.dump_size = [] { return armor::solarhmi::board_info::dump_size(); };
  actions.dump_erase = [] { return armor::solarhmi::board_info::dump_erase(); };
  actions.factory_reset = [] { return armor::solarhmi::store::forget(); };
  actions.backlight = [](int percent) { board_backlight(percent); };
  actions.about = about_facts;
  actions.radio_about = radio_about_facts;
  actions.sound = [](armor::solarhmi::sound::Event event) { armor::solarhmi::audio::play(event, edited_config()); };
  actions.microphone = [] { return armor::solarhmi::audio::microphone_level(); };
  actions.voice_config = [] { return std::string(voice_config_start, voice_config_end); };
  actions.voice_dismiss = [] { armor::solarhmi::net::voice_dismiss(); };
  actions.sound_stop = [] { armor::solarhmi::audio::hush(); };
  actions.voice_touch = [] {   // the only thing that ever starts a recording
    if (armor::solarhmi::audio::recording()) {
      armor::solarhmi::audio::record_stop();
      return;
    }
    const auto config = edited_config();
    if (!config.voice_orders) return;
    armor::solarhmi::voice::Config orders;
    if (armor::solarhmi::voice::read_config(std::string(voice_config_start, voice_config_end), orders) != armor::solarhmi::voice::ConfigError::kNone) return;
    const std::string language(armor::solarhmi::text::effective_language(config.language));
    const std::string grammar = armor::solarhmi::voice::grammar_header(orders, language);
    if (!armor::solarhmi::net::voice_recording()) return;
    const bool started = armor::solarhmi::audio::record_start(orders.settings.max_seconds, [language, grammar](std::vector<std::int16_t> samples) {
      armor::solarhmi::net::voice_send(std::move(samples), language, grammar);
    });
    if (!started) armor::solarhmi::net::voice_send({}, language, grammar);   // told as failed
  };
  actions.notice_silence = [](const std::string& id, bool silenced, const std::string& pin) { return armor::solarhmi::net::silence_start(id, silenced, pin); };
  actions.silence_dismiss = [] { armor::solarhmi::net::silence_dismiss(); };
  actions.topology_ask = [] { armor::solarhmi::net::ask_topology(); };
  actions.topology_take = [](std::uint32_t known) { return armor::solarhmi::net::topology_reply(known); };
  // preparing a firmware update from the card: it is read and noted, never sent
  actions.fw_list = [](const std::string& folder) { return armor::solarhmi::fwfiles::list(folder); };
  actions.fw_choose = [](const std::string& name) { armor::solarhmi::fwfiles::choose(name); };
  actions.card_export = [](std::string& folder) { return export_settings_and_log("", folder); };
  actions.export_begin = export_begin;
  actions.export_take = export_take;
  actions.card_entries = [](const std::string& folder, std::vector<std::pair<std::string, bool>>& entries, bool& more) {
    std::vector<armor::solarhmi::sdtools::Entry> found;
    const std::string error = armor::solarhmi::sdtools::list_entries(folder, found, more);
    entries.clear();
    for (const auto& entry : found) entries.emplace_back(entry.name, entry.folder);
    return error;
  };
  actions.card_remove = [](const std::string& path) { return armor::solarhmi::sdtools::remove_begin(path); };
  actions.card_remove_result = [] { return armor::solarhmi::sdtools::remove_result(); };
  actions.card_installable = [](const std::string& path) { return armor::solarhmi::sdtools::installable(path); };
  actions.card_install = [](const std::string& path) {   // the PIN session is asked again here, whatever the screen offered
    return screen_may_set_up() ? armor::solarhmi::sdtools::install_from_card(path) : std::string("locked");
  };
  actions.card_install_result = [] { return armor::solarhmi::sdtools::install_result(); };
  actions.import_list = [](std::vector<std::string>& folders) { return armor::solarhmi::sdtools::list_exports(folders); };
  actions.import_begin = import_begin;
  actions.import_take = import_take;
  actions.import_apply = import_apply_from_screen;
  actions.import_forget = import_forget;
  actions.card_images = [](std::vector<std::string>& paths) { return armor::solarhmi::sdtools::list_images(paths); };
  actions.server_fw_look = [] { return armor::solarhmi::serverfw::look(edited_config()); };
  actions.server_fw_install = [] { return armor::solarhmi::serverfw::install(edited_config()); };
#if CONFIG_SOLAR_WIFI
  actions.radio_update = [] { return armor::solarhmi::radio_ota::start(); };
  actions.radio_look = [] { armor::solarhmi::radio_ota::look_later(); };
#endif
  actions.fw_reading = [] { return armor::solarhmi::fwfiles::reading(); };
  actions.fw_record = [](const std::string& line) { return screen_may_set_up() && armor::solarhmi::fwfiles::record(line); };
  actions.clock = clock_text;
  // the charts page reads the history of a stack from the server through the same link (and the same session) as the lists
  actions.history_ask = [](const std::string& node, const std::string& device, int minutes) { armor::solarhmi::net::ask_history(node, device, minutes); };
  actions.history_take = [](std::uint32_t known) { return armor::solarhmi::net::history_reply(known); };
  // the cell charts read the history of the cells of one battery the same way
  actions.cell_history_ask = [](const std::string& node, const std::string& device, int module, int minutes) { armor::solarhmi::net::ask_cell_history(node, device, module, minutes); };
  actions.cell_history_take = [](std::uint32_t known) { return armor::solarhmi::net::cell_history_reply(known); };
  // the energy page reads what the server counted, the same way
  actions.energy_ask = [](int range) { armor::solarhmi::net::ask_energy(range); };
  actions.energy_take = [](std::uint32_t known) { return armor::solarhmi::net::energy_reply(known); };
  // the refresh icon: the link tries the server now (no pause) and a radio with no network asks for it again; the state of the try is read from the link
  actions.refresh = [] {
    if (armor::solarhmi::net::retry_now()) armor::solarhmi::wifiwatch::rejoin();
  };
  actions.refresh_state = [] { return armor::solarhmi::net::retry_phase(); };
#if CONFIG_SOLAR_WIFI
  actions.wifi_scan = [] { return search_networks(); };
  if (g_config.watchdog_guard) {   // the radio never holds the drawing task: the search runs in a task of its own
    actions.wifi_scan_begin = [] {
      if (!g_scan.begin()) return false;
      if (xTaskCreate([](void*) { g_scan.finish(search_networks()); vTaskDelete(nullptr); }, "wifi-scan", 6144, nullptr, 3, nullptr) != pdPASS) {
        g_scan.finish({});
        return false;
      }
      return true;
    };
    actions.wifi_scan_take = [](std::vector<armor::solarhmi::ui::WifiNetwork>& out) { return g_scan.take(out); };
    actions.wifi_scan_cancel = [] {
      ESP_LOGW(TAG, "the search of Wi-Fi networks gave no answer in 15 s: it is let go (%s)", armor::solarhmi::crash::memory_line().c_str());
      g_scan.give_up();
    };
  }
#endif
  if (g_camera) {   // reading the QR of a battery label: the camera runs in a task of its own only while its view is open
    actions.camera_start = [] { return armor::solarhmi::camera::start(); };
    actions.camera_stop = [] { armor::solarhmi::camera::stop(); };
    actions.camera_state = [] { return armor::solarhmi::camera::state(); };
    actions.camera_picture = [](std::uint32_t& known, std::uint8_t* grey, int width, int height) { return armor::solarhmi::camera::picture(known, grey, width, height); };
    actions.camera_text = [](std::string& text) { return armor::solarhmi::camera::text(text); };
  }
  // the battery service mode: the switch and the figures come from the settings (off by default), the book of the sessions is kept in flash, and the clocks are the board's
  actions.service_settings = [] {
    std::lock_guard<std::mutex> guard(g_config_lock);
    armor::solarhmi::service::Settings settings;
    settings.local = g_edited.service_local;
    settings.admin_confirm = g_edited.service_admin;
    settings.max_voltage_delta_mv = g_edited.service_voltage_mv;
    settings.reminder_minutes = g_edited.service_reminder_min;
    settings.default_minutes = g_edited.service_default_min;
    return settings;
  };
  actions.service_load = [] { return armor::solarhmi::service_store::load(); };
  actions.service_save = [](const std::string& book) { return armor::solarhmi::service_store::save(book); };
  actions.service_deliver = [](const std::string& order, bool needs_admin) { return armor::solarhmi::net::service_deliver(order, needs_admin); };
  actions.service_approve = [](const std::string& user, const std::string& pin) { armor::solarhmi::net::service_approve(user, pin); };
  actions.service_approval = [] { return armor::solarhmi::net::service_approval(); };
  actions.service_now = [] { return now_ms(); };
  actions.service_wall = [] {
    const std::time_t now = std::time(nullptr);
    return now > 1700000000 ? static_cast<std::int64_t>(now) * 1000 : std::int64_t{0};   // 0 while the clock has not been set
  };
  actions.service_entropy = [] {
    std::uint8_t bytes[8];
    armor::solarhmi::store::random_bytes(bytes, sizeof bytes);
    std::uint64_t value = 0;
    for (const std::uint8_t b : bytes) value = (value << 8) | b;
    return value;
  };
  if (!armor::solarhmi::ui::start(screen_state, actions)) ESP_LOGE(TAG, "the screen could not be built");
  armor::solarhmi::ui::splash();   // after it the screen is the summary; the board check stays in the settings page
  g_drawn_s.store(seconds_up());
  lv_timer_create([](lv_timer_t*) { g_drawn_s.store(seconds_up()); report_to_watchdog(); }, armor::solarhmi::screenwatch::kReportEveryMs, nullptr);   // runs in the drawing task, so it stops when that task does
  lvgl_port_unlock();
  board_backlight(g_config.screen_brightness);
  g_screen_up = true;
}

}  // namespace

// How much internal memory is left after each part of the start, so that a log of a start says which part takes it.
static void memory_stage(const char* stage) {
  ESP_LOGI(TAG, "memory after %s: internal free %u (largest %u), DMA free %u, PSRAM free %u, task stacks in PSRAM %u (%u bytes)", stage,
           static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)), static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
           static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_DMA)), static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)), armor::solarhmi::psram::stacks_in_psram(),
           static_cast<unsigned>(armor::solarhmi::psram::stack_bytes_in_psram()));
}

extern "C" void app_main(void) {
  armor::solarhmi::logbuf::start();   // first, so that the web page has the log of the start too
  const esp_app_desc_t* app = esp_app_get_description();
  esp_chip_info_t chip;
  esp_chip_info(&chip);
  char text[96];
  std::snprintf(text, sizeof text, "ESP32-P4 revision v%u.%u, %u cores, last reset: %s", chip.revision / 100, chip.revision % 100, chip.cores, reset_name(esp_reset_reason()));
  g_chip = text;
  ESP_LOGI(TAG, "ARMOR-NODE-SOLAR-HMI %s (built %s %s)", app->version, app->date, app->time);
  ESP_LOGI(TAG, "%s", g_chip.c_str());
  ESP_LOGI(TAG, "%s", memory_text().c_str());
  armor::solarhmi::crash::report_at_start();
  armor::solarhmi::ota::report_install_trace();
  armor::solarhmi::ota::report_probation();
  if (!esp_psram_is_initialized()) ESP_LOGE(TAG, "no external RAM: the screen will not start");

  char found[96];
  const esp_err_t bus = board_i2c_start(found, sizeof found);
  g_i2c = bus == ESP_OK ? std::string(found) : std::string("error: ") + esp_err_to_name(bus);
#if CONFIG_SOLAR_CAMERA
  // the camera sensor shares that bus with the touch panel: it is only asked who it is (its reason goes to the log and to the board check when it does not answer)
  g_camera = bus == ESP_OK && armor::solarhmi::camera::probe(board_i2c_bus());
#endif

  if (armor::solarhmi::store::start()) {
    g_config = armor::solarhmi::store::load_config();
    g_pin.set_policy(armor::solarhmi::pin_policy(g_config));   // the figures of the settings file, before the record is restored
    g_pin.restore(armor::solarhmi::store::load_pin(), now_ms());   // before any other task exists
    armor::solarhmi::web::load_account();
    armor::solarhmi::net::order_history_load();
  }
  g_edited = g_config;
  armor::solarhmi::web::install_tls_memory();   // before anything uses TLS
  apply_time_zone(g_config.time_zone);

  start_watchdog(g_config.watchdog_guard, g_config.watchdog_s);   // before the screen, so that its first report joins
  memory_stage("start");
  start_screen();
  memory_stage("the screen");

  // a fixed address is used only when it is good as a whole (core/panel_config.hpp: fixed_usable); otherwise the interface asks DHCP
  board_static_ip_t eth_fixed{g_config.ethernet.ip.c_str(), g_config.ethernet.mask.c_str(), g_config.ethernet.gateway.c_str(), g_config.ethernet.dns.c_str()};
  const esp_err_t network = board_ethernet_start(armor::solarhmi::fixed_usable(g_config.ethernet) ? &eth_fixed : nullptr);
  if (network != ESP_OK) {
    g_ethernet_error = std::string("not started: ") + esp_err_to_name(network);
    ESP_LOGW(TAG, "ethernet %s", g_ethernet_error.c_str());
  }
  bool network_layer = network == ESP_OK;   // the web access needs it, from the cable or from the radio

#if CONFIG_SOLAR_WIFI
  if (g_config.wifi_on) {
    solar_wifi_fixed_t wifi_fixed{g_config.wifi_net.ip.c_str(), g_config.wifi_net.mask.c_str(), g_config.wifi_net.gateway.c_str(), g_config.wifi_net.dns.c_str()};
    solar_wifi_options(g_config.wifi_ps ? 1 : 0, g_config.wifi_ht20 ? 1 : 0);   // the radio never sleeps unless the settings say so
    const esp_err_t wifi = solar_wifi_start(g_config.ssid.c_str(), g_config.wifi_password.c_str(), armor::solarhmi::fixed_usable(g_config.wifi_net) ? &wifi_fixed : nullptr);
    g_wifi = wifi == ESP_OK ? std::string("joining") : std::string("error: ") + esp_err_to_name(wifi);
    network_layer = network_layer || wifi == ESP_OK;
    if (wifi == ESP_OK) armor::solarhmi::wifistats::start(true, g_config.diag_heap);   // the signal, the channel and the cuts, read by a task of its own for the coverage icon and the About page
  } else {
    g_wifi = "off";
  }
  armor::solarhmi::wifiwatch::start(g_config);
#endif
  // a fixed address that gets no answer from the gateway: a temporary rescue Wi-Fi network (rescue.on, off by default)
  {
    armor::solarhmi::rescue::Config rescue;
    rescue.enabled = g_config.rescue_on;
    rescue.after_s = g_config.rescue_s;
    rescue.fixed_cable = network == ESP_OK && armor::solarhmi::fixed_usable(g_config.ethernet);
#if CONFIG_SOLAR_WIFI
    rescue.radio_in_image = true;
    rescue.fixed_wifi = g_config.wifi_on && armor::solarhmi::fixed_usable(g_config.wifi_net);
#endif
    rescue.update_running = [] {
      const std::string state = armor::solarhmi::update_check::state();
      return state == "installing" || state == "restarting";
    };
    armor::solarhmi::rescue::start(rescue);
  }
  // the clock is set from the network, whichever interface has an address
  esp_sntp_config_t sntp = ESP_NETIF_SNTP_DEFAULT_CONFIG(g_config.ntp.c_str());
  if (esp_netif_sntp_init(&sntp) != ESP_OK) ESP_LOGW(TAG, "the clock could not be started");
  // the link needs the network layer, which the cable or the radio started
  const auto online = [] {   // whether an interface already has an address: the server is not asked before
    char address[20];
    board_ethernet_address(address, sizeof address);
    return address[0] != '\0' || !wifi_address().empty();
  };
  memory_stage("the network");
  if (!armor::solarhmi::net::start(g_config, online)) ESP_LOGI(TAG, "the link to the server is off or not set up (type help)");
  if (!armor::solarhmi::serial::start(on_console)) ESP_LOGW(TAG, "the serial console did not start");
  armor::solarhmi::sd::start([] {   // after the radio; it follows the switch without a restart
    std::lock_guard<std::mutex> guard(g_config_lock);
    return g_edited.sd_on;
  });
  armor::solarhmi::update_check::start(g_config.update_check);   // says that a newer release is out; installing is a touch of a person
  armor::solarhmi::radio_ota::watch();   // the screen warns when the radio chip runs another major version; an update is only ever asked by a person
  const armor::solarhmi::web::Sources pages = web_sources();
  armor::solarhmi::web::service(g_config, pages, network_layer);
  memory_stage("the link, the update look and the web access");

  // one line every ten seconds, so that a log taken at any moment says where the board is
  // whether a network is set up that should give an address: a new image is not confirmed without one
  bool needs_address = false;
#if CONFIG_SOLAR_ETHERNET
  needs_address = true;
#endif
#if CONFIG_SOLAR_WIFI
  needs_address = needs_address || g_config.wifi_on;
#endif
  bool settled = false;   // nothing left to decide about the image that runs
  unsigned tick = 0;
  while (true) {
    vTaskDelay(pdMS_TO_TICKS(1000));
    if (g_restart_asked.load()) {
      vTaskDelay(pdMS_TO_TICKS(1000));
      esp_restart();
    }
    armor::solarhmi::PanelConfig now;
    {
      std::lock_guard<std::mutex> guard(g_config_lock);
      now = g_edited;
    }
    armor::solarhmi::web::service(now, pages, network_layer);   // the switch of the screen works without a restart
    if (tick % 5 == 0) armor::solarhmi::batt::sample(now);
    if (++tick % 10 != 0) continue;
    if (!settled) settled = armor::solarhmi::ota::settle_probation(g_screen_up, needs_address, online());
    if (g_screen_up && seconds_up() - g_drawn_s.load() > 120) armor::solarhmi::crash::screen_stuck();
    ESP_LOGI(TAG, "up %s | %s | touch: %s | ethernet: %s", uptime_text().c_str(), memory_text().c_str(), g_touch.c_str(), ethernet_text().c_str());
    armor::solarhmi::crash::watch(static_cast<unsigned>(esp_timer_get_time() / 1000000));
    ESP_LOGI(TAG, "%s, TLS blocks from the internal memory %u", armor::solarhmi::crash::memory_line().c_str(), armor::solarhmi::web::tls_internal_blocks());
  }
}
