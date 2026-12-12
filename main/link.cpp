// ARMOR-NODE-SOLAR-HMI - the HTTP side of the reading link (see link.hpp). The one thing it writes is the order to a battery a person typed at the screen. Over https:// the server's certificate must be the one whose fingerprint was set, or be vouched for by the usual
// certificate authorities (core/server_pin.hpp): it is never accepted unchecked. NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#include "link.hpp"

#include <algorithm>
#include <atomic>
#include <ctime>
#include <mutex>
#include <optional>
#include <string>

#include "demo_plant.hpp"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "order_log.hpp"
#include "order_store.hpp"
#include "ota.hpp"
#include "psram_task.hpp"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mbedtls/sha256.h"
#include "mbedtls/ssl.h"
#include "mbedtls/x509_crt.h"
#include "panel_session.hpp"
#include "server_link.hpp"
#include "server_pin.hpp"

namespace armor::solarhmi::net {
namespace {

constexpr const char* TAG = "solar-link";
constexpr std::size_t kMaxAnswer = 64 * 1024;   // the most the JSON reader takes
constexpr int kTimeoutMs = 6000;
constexpr int kTurnMs = 2000;   // the wait between two turns; a turn itself takes a few seconds

std::mutex g_lock;
View g_view;                              // under g_lock
std::int64_t g_last_answer_ms = -1;       // under g_lock
std::atomic<const char*> g_result{"off"};
// the history the page of charts asked for; all of it under g_lock
struct HistoryAsk {
  std::string node, device;
  int minutes = 0;
  bool pending = false;
};
HistoryAsk g_ask;
History g_history;
std::uint32_t g_history_generation = 0;
LinkResult g_history_result = LinkResult::kOk;
bool g_history_loading = false;
order::BatteryOrder g_order;              // under g_lock
order::OrderLog g_log;                    // under g_lock: the history of the orders that ended
std::atomic<bool> g_orders_allowed{false};
std::atomic<bool> g_running{false};
std::atomic<bool> g_demo{false};          // set once by start(); with it the task below never runs
PanelConfig g_config;                     // written once, before the task starts
server_pin::PinContext g_pin;
bool (*g_online)() = nullptr;             // written once, before the task starts

std::int64_t now_ms() { return esp_timer_get_time() / 1000; }

// The orders that ended go into the history (with g_lock held) ...
void note_ended() {
  const std::time_t wall = std::time(nullptr);
  for (const order::Ended& ended : g_order.take_ended()) {
    order::LogEntry entry;
    entry.wall_s = wall > 1600000000 ? static_cast<std::int64_t>(wall) : 0;
    entry.uptime_s = static_cast<std::uint32_t>(now_ms() / 1000);
    entry.op = ended.op;
    entry.node = ended.node;
    entry.port = ended.port;
    entry.serial_tail = ended.serial_tail;
    entry.result = ended.result;
    entry.code = ended.code;
    g_log.add(std::move(entry));
  }
}

// ... and are written to flash when the lock is not held.
void save_log() {
  std::string json;
  {
    std::lock_guard<std::mutex> guard(g_lock);
    if (!g_log.dirty()) return;
    json = g_log.to_json();
    g_log.saved();
  }
  if (!order_store::save(json)) ESP_LOGW(TAG, "the history of the orders could not be saved");
}

esp_err_t on_event(esp_http_client_event_t* event) {
  auto* answer = static_cast<RawAnswer*>(event->user_data);
  if (answer == nullptr) return ESP_OK;
  if (event->event_id == HTTP_EVENT_ON_HEADER && event->header_key != nullptr && event->header_value != nullptr) {
    std::string key = event->header_key;
    for (char& c : key) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    if (key == "set-cookie" && answer->cookie.empty()) {
      const std::string value = event->header_value;
      answer->cookie = value.substr(0, value.find(';'));
    }
  } else if (event->event_id == HTTP_EVENT_ON_DATA && event->data != nullptr) {
    // one byte more than the reader takes is kept, so that a longer answer is refused instead of being read cut
    const std::size_t room = kMaxAnswer + 1 > answer->body.size() ? kMaxAnswer + 1 - answer->body.size() : 0;
    answer->body.append(static_cast<const char*>(event->data), std::min(room, static_cast<std::size_t>(event->data_len)));
  }
  return ESP_OK;
}

int pin_verify(void*, mbedtls_x509_crt* certificate, int depth, uint32_t* flags) {
  if (depth != 0) {
    *flags = 0;   // the certificate of the server is the one compared, whoever signed it
    return 0;
  }
  std::uint8_t digest[server_pin::kDigestBytes];
  if (mbedtls_sha256(certificate->raw.p, certificate->raw.len, digest, 0) != 0) return MBEDTLS_ERR_X509_CERT_VERIFY_FAILED;
  if (server_pin::matches(digest, g_pin.want)) {
    *flags = 0;
    return 0;
  }
  return MBEDTLS_ERR_X509_CERT_VERIFY_FAILED;
}

esp_err_t pin_attach(void* configuration) {
  const esp_err_t attached = esp_crt_bundle_attach(configuration);
  if (attached != ESP_OK) return attached;
  mbedtls_ssl_conf_verify(static_cast<mbedtls_ssl_config*>(configuration), pin_verify, nullptr);
  return ESP_OK;
}

// The connection of the turn: the requests of one turn (the list and each battery) go over it, so that the handshake of the TLS is made once and not seven times. It is closed at the end of
// every turn and whenever a request fails, so that the next one starts clean.
esp_http_client_handle_t g_client = nullptr;

void close_connection() {
  if (g_client != nullptr) {
    esp_http_client_cleanup(g_client);
    g_client = nullptr;
  }
}

RawAnswer http(bool post, const std::string& path, const std::string& body, const std::string& cookie) {
  RawAnswer answer;
  const std::string url = std::string(g_config.tls ? "https://" : "http://") + g_config.host + ":" + std::to_string(g_config.port) + path;
  if (g_client == nullptr) {
    esp_http_client_config_t config{};
    config.url = url.c_str();
    config.timeout_ms = kTimeoutMs;
    config.event_handler = on_event;
    config.user_data = &answer;
    config.disable_auto_redirect = true;
    config.keep_alive_enable = true;
    const server_pin::Trust trust = server_pin::trust_for(g_config.tls, g_config.fingerprint, "");
    if (trust == server_pin::Trust::kFingerprint) {
      config.crt_bundle_attach = pin_attach;
    } else if (trust == server_pin::Trust::kAuthorities) {
      config.crt_bundle_attach = esp_crt_bundle_attach;
    }
    g_client = esp_http_client_init(&config);
    if (g_client == nullptr) return answer;
  }
  // the certificate of the server is compared with the fingerprint during the handshake, which happens in the first request of the connection
  std::optional<server_pin::PinContext::Scope> scope;
  if (g_config.tls && server_pin::trust_for(g_config.tls, g_config.fingerprint, "") == server_pin::Trust::kFingerprint) scope.emplace(g_pin, g_config.fingerprint, false);
  esp_http_client_set_user_data(g_client, &answer);
  esp_http_client_set_url(g_client, url.c_str());
  esp_http_client_set_method(g_client, post ? HTTP_METHOD_POST : HTTP_METHOD_GET);
  if (!body.empty()) {
    esp_http_client_set_header(g_client, "Content-Type", "application/json");
    esp_http_client_set_header(g_client, "X-Requested-With", "armor");
    esp_http_client_set_post_field(g_client, body.c_str(), static_cast<int>(body.size()));
  } else {
    esp_http_client_set_post_field(g_client, nullptr, 0);
    esp_http_client_delete_header(g_client, "Content-Type");
  }
  if (!cookie.empty()) esp_http_client_set_header(g_client, "Cookie", cookie.c_str());
  else esp_http_client_delete_header(g_client, "Cookie");
  if (esp_http_client_perform(g_client) == ESP_OK) answer.status = esp_http_client_get_status_code(g_client);
  else close_connection();   // a request that failed leaves the connection in an unknown state
  return answer;
}

const char* name_of(LinkResult result) {
  switch (result) {
    case LinkResult::kOk: return "reading";
    case LinkResult::kNoServer: return "no answer from the server";
    case LinkResult::kSignIn: return "the sign-in is refused";
    case LinkResult::kNotAllowed: return "not allowed: is panel.solar on in the server?";
    case LinkResult::kBadAnswer: return "the answer cannot be read";
    default: return "the server refuses";
  }
}

// One request of the order, when it asks for one: on a connection of its own, and without the lock while the server is waited for.
void run_order(PanelSession& session) {
  order::Job job;
  {
    std::lock_guard<std::mutex> guard(g_lock);
    job = g_order.next(now_ms(), g_orders_allowed.load());
    note_ended();
  }
  save_log();
  if (job.kind == order::Job::Kind::kNone) return;
  close_connection();
  const HttpAnswer answer = job.kind == order::Job::Kind::kLook ? session.get(job.path, now_ms()) : session.post(job.path, job.body, now_ms());
  close_connection();
  order::wipe(job.body);
  {
    std::lock_guard<std::mutex> guard(g_lock);
    g_order.answered(job, answer, now_ms());
    note_ended();
    ESP_LOGI(TAG, "battery order: %s %s", order::status_key(g_order.view()), g_order.view().code.c_str());   // never the serial number nor a PIN
  }
  save_log();
}

void task(void*) {
  PanelSession session(http, g_config.user, g_config.password);
  ServerLink link([&session](const std::string& path) { return session.get(path, now_ms()); });
  while (true) {
    run_order(session);
    // while an update is installed the server is not read: its connection would take memory the download needs
    if (ota::progress().phase != update_progress::Phase::kIdle) {
      vTaskDelay(pdMS_TO_TICKS(kTurnMs));
      continue;
    }
    if (g_online != nullptr && !g_online()) {   // without an address every request fails and fills the log
      g_result.store("waiting for the network");
      vTaskDelay(pdMS_TO_TICKS(500));
      continue;
    }
    // the page of charts asked for a history: it is read first, over the same session, so the chart does not wait for a whole turn of every battery
    HistoryAsk ask;
    {
      std::lock_guard<std::mutex> guard(g_lock);
      if (g_ask.pending) {
        ask = g_ask;
        g_ask.pending = false;
        g_history_loading = true;
      }
    }
    if (ask.pending) {
      History fetched;
      const LinkResult read = fetch_history([&session](const std::string& path) { return session.get(path, now_ms()); }, ask.node, ask.device, ask.minutes, fetched);
      std::lock_guard<std::mutex> guard(g_lock);
      g_history_loading = g_ask.pending;   // a newer ask arrived meanwhile: it is still waiting
      g_history_result = read;
      if (read == LinkResult::kOk) {
        g_history = std::move(fetched);
        ++g_history_generation;
      }
      if (read != LinkResult::kOk) ESP_LOGW(TAG, "history of %s/%s: %s", ask.node.c_str(), ask.device.c_str(), name_of(read));
    }
    const std::int64_t started = now_ms();
    const LinkResult result = link.poll(started);
    if (name_of(result) != g_result.load()) ESP_LOGI(TAG, "%s", name_of(result));
    g_result.store(name_of(result));
    if (result == LinkResult::kOk) {
      std::lock_guard<std::mutex> guard(g_lock);
      g_view.snapshot = link.snapshot();
      g_view.orders_enabled = g_view.snapshot.orders_enabled;
      g_view.orders_may = g_view.snapshot.orders_may;
      g_view.orders_no_pin = g_view.snapshot.orders_no_pin;
      ++g_view.generation;
      g_last_answer_ms = now_ms();
    }
    close_connection();   // one connection per turn, closed here
    vTaskDelay(pdMS_TO_TICKS(kTurnMs));
  }
}

}  // namespace

bool demo() { return g_demo.load(); }

bool start(const PanelConfig& config, bool (*online)()) {
  if (config.demo) {
    g_demo.store(true);
    g_result.store("demonstration: made-up readings, the server is not read");
    return true;
  }
  if (!config.link_on || !config.server_ready()) return false;
  g_config = config;
  g_online = online;
  g_result.store("starting");
  const bool made = psram::start_task(task, "solar-link", 12288, nullptr, 4);   // no flash in this task: its stack is in the external RAM
  g_running.store(made);
  return made;
}

View view(std::uint32_t known_generation) {
  if (g_demo.load()) {
    const std::uint32_t seconds = static_cast<std::uint32_t>(now_ms() / 1000);
    View made;
    made.generation = seconds / armor::solarhmi::demo::kStepS + 1;
    made.link = armor::solarhmi::demo::link_at(seconds);
    if (known_generation == made.generation) made.snapshot_kept = true;
    else armor::solarhmi::demo::snapshot(seconds, made.snapshot);
    return made;
  }
  std::lock_guard<std::mutex> guard(g_lock);
  View out;
  // The screen asks twice a second: the whole answer (every battery with its vectors) is copied only when it changed, so the internal memory is not shaken for nothing.
  if (known_generation == g_view.generation) {
    out.generation = g_view.generation;
    out.snapshot_kept = true;
    out.orders_enabled = g_view.orders_enabled;
    out.orders_may = g_view.orders_may;
    out.orders_no_pin = g_view.orders_no_pin;
  }
  else out = g_view;
  out.link = link_of(g_last_answer_ms < 0 ? std::optional<std::int64_t>() : std::optional<std::int64_t>(g_last_answer_ms), now_ms());
  return out;
}

void ask_history(const std::string& node, const std::string& device, int minutes) {
  std::lock_guard<std::mutex> guard(g_lock);
  g_ask = HistoryAsk{node, device, minutes, true};
  g_history_loading = true;
}

HistoryReply history_reply(std::uint32_t known_generation) {
  std::lock_guard<std::mutex> guard(g_lock);
  HistoryReply out;
  if (g_demo.load()) {
    if (g_ask.pending) {
      g_ask.pending = false;
      read_history(armor::solarhmi::demo::history_answer(g_ask.device, g_ask.minutes, static_cast<std::int64_t>(std::time(nullptr)) * 1000), g_history);
      g_history.node = g_ask.node;
      g_history.device = g_ask.device;
      g_history.minutes = g_ask.minutes;
      ++g_history_generation;
      g_history_loading = false;
    }
  }
  out.generation = g_history_generation;
  out.loading = g_history_loading;
  out.result = g_history_result;
  out.failed = g_history_result != LinkResult::kOk;
  // the screen asks twice a second: the points are copied only when a new reading came
  if (known_generation == g_history_generation) out.kept = true;
  else out.history = g_history;
  return out;
}

void allow_orders(bool allowed) { g_orders_allowed.store(allowed); }

bool order_start(const std::string& node, int port, const std::string& serial, const std::string& pin, const std::string& op) {
  if (!g_running.load() || !g_orders_allowed.load()) return false;
  std::lock_guard<std::mutex> guard(g_lock);
  return g_order.start(node, port, serial, pin, now_ms(), op);
}

bool order_execute(const std::string& serial, const std::string& pin) {
  if (!g_running.load() || !g_orders_allowed.load()) return false;
  std::lock_guard<std::mutex> guard(g_lock);
  return g_order.execute(serial, pin, now_ms());
}

void order_dismiss() {
  {
    std::lock_guard<std::mutex> guard(g_lock);
    g_order.dismiss();
    note_ended();
  }
  save_log();
}

void order_history_load() {
  const std::string saved = order_store::load();
  std::lock_guard<std::mutex> guard(g_lock);
  if (!saved.empty()) g_log.from_json(saved);
}

std::vector<order::LogEntry> order_history() {
  std::lock_guard<std::mutex> guard(g_lock);
  std::vector<order::LogEntry> out;
  for (std::size_t i = 0; const order::LogEntry* entry = g_log.newest(i); ++i) out.push_back(*entry);
  return out;
}

order::View order_view() {
  std::lock_guard<std::mutex> guard(g_lock);
  return g_order.view();
}

const char* last_result() { return g_result.load(); }

}  // namespace armor::solarhmi::net
