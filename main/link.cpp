// ARMOR-NODE-SOLAR-HMI - the HTTP side of the reading link (see link.hpp). The one thing it writes is the order to a battery a person typed at the screen. Over https:// the server's certificate must be the one whose fingerprint was set, or be vouched for by the usual
// certificate authorities (core/server_pin.hpp): it is never accepted unchecked.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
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
#include "link_backoff.hpp"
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
#include "server_route.hpp"
#include "service_delivery.hpp"

namespace armor::solarhmi::net {
namespace {

constexpr const char* TAG = "solar-link";
constexpr std::size_t kMaxAnswer = 64 * 1024;   // the most the JSON reader takes
constexpr int kTimeoutMs = 6000;
constexpr int kTurnMs = 2000;   // the wait between two turns; a turn itself takes a few seconds
// a connection kept open for ever: the system sends a probe after this many seconds of silence, every so many, and gives up after so many without an answer
constexpr int kKeepAliveIdleS = 10, kKeepAliveIntervalS = 5, kKeepAliveCount = 3;

std::mutex g_lock;
View g_view;                              // under g_lock
std::int64_t g_last_answer_ms = -1;       // under g_lock
std::atomic<const char*> g_result{"off"};
std::atomic<unsigned> g_failed_turns{0};   // turns in a row that got no answer from the server
// the refresh icon: the touch is in the drawing task, the turns are in the link task, so the state of the try is under its own lock and the wake-up is a task notification
std::mutex g_retry_lock;
retry::Retry g_retry;                      // under g_retry_lock
std::atomic<TaskHandle_t> g_task{nullptr}; // the link task, set by itself when it starts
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
// the history of the cells of one battery that the page of the cell charts asked for (the same route with `module`); all of it under g_lock too. Its points live in the external RAM
// (the lists are far bigger than the limit under which an allocation stays in the internal one).
struct CellAsk {
  std::string node, device;
  int module = 0;
  int minutes = 0;
  bool pending = false;
};
CellAsk g_cell_ask;
CellHistory g_cell_history;
std::uint32_t g_cell_generation = 0;
LinkResult g_cell_result = LinkResult::kOk;
bool g_cell_loading = false;
// the energy the server counted for the page of the energy: which view was asked for (-1: none waiting) and what was read, under g_lock like the rest
int g_energy_ask = -1;
EnergyHistory g_energy;
std::uint32_t g_energy_generation = 0;
LinkResult g_energy_result = LinkResult::kOk;
bool g_energy_loading = false;
bool g_topology_ask = false;              // under g_lock, like the other asks
Topology g_topology;
std::uint32_t g_topology_generation = 0;
LinkResult g_topology_result = LinkResult::kOk;
bool g_topology_loading = false;
// the spoken order on its way and the notice to silence, under g_lock
voice::Turn g_voice;
std::vector<std::int16_t> g_voice_audio;
std::string g_voice_language, g_voice_grammar;
silence::Queue g_silence;
std::atomic<bool> g_silence_allowed{false};
order::BatteryOrder g_order;              // under g_lock
order::OrderLog g_log;                    // under g_lock: the history of the orders that ended
std::atomic<bool> g_orders_allowed{false};
service_delivery::Sender g_service;    // under g_lock: the kept order of the service mode that is being handed over
bool g_service_admin = false;          // under g_lock: that order needs an administrator
std::atomic<bool> g_running{false};
std::atomic<bool> g_remote{false};      // the screen is reading from the public address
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

// One connection to one address. The requests of one turn (the list and each battery) go over it, and so do the ones of the next turns: the handshake of the TLS is made once, not at every
// turn. It is closed whenever a request fails (so that the next one starts clean), before and after an order, and when the server closed it while it waited (one new try, in http()).
struct Connection {
  route::Endpoint end;
  esp_http_client_handle_t client = nullptr;
  bool used = false;   // a request already went over it (and was answered): the server may have closed it since

  void close() {
    if (client != nullptr) {
      esp_http_client_cleanup(client);
      client = nullptr;
    }
    used = false;
  }
  ~Connection() { close(); }
};

std::string url_of(const route::Endpoint& end, const std::string& path) { return std::string(end.tls ? "https://" : "http://") + end.host + ":" + std::to_string(end.port) + path; }

// A client for an address: how its certificate is checked (core/server_pin.hpp) goes with it.
esp_http_client_config_t client_config(const route::Endpoint& end, const std::string& url) {
  esp_http_client_config_t config{};
  config.url = url.c_str();
  config.timeout_ms = kTimeoutMs;
  config.disable_auto_redirect = true;
  const server_pin::Trust trust = server_pin::trust_for(end.tls, end.fingerprint, "");
  if (trust == server_pin::Trust::kFingerprint) config.crt_bundle_attach = pin_attach;
  else if (trust == server_pin::Trust::kAuthorities) config.crt_bundle_attach = esp_crt_bundle_attach;
  return config;
}

bool pinned(const route::Endpoint& end) { return server_pin::trust_for(end.tls, end.fingerprint, "") == server_pin::Trust::kFingerprint; }

RawAnswer http_once(Connection& connection, bool post, const std::string& path, const std::string& body, const std::string& cookie, bool& was_kept) {
  RawAnswer answer;
  const std::string url = url_of(connection.end, path);
  was_kept = connection.client != nullptr && connection.used;
  if (connection.client == nullptr) {
    esp_http_client_config_t config = client_config(connection.end, url);
    config.event_handler = on_event;
    config.user_data = &answer;
    config.keep_alive_enable = true;   // one connection that stays open from turn to turn; the system asks the other end now and then whether it is still there
    config.keep_alive_idle = kKeepAliveIdleS;
    config.keep_alive_interval = kKeepAliveIntervalS;
    config.keep_alive_count = kKeepAliveCount;
    connection.client = esp_http_client_init(&config);
    if (connection.client == nullptr) return answer;
  }
  esp_http_client_handle_t client = connection.client;
  // the certificate of the server is compared with the fingerprint during the handshake, which happens in the first request of the connection
  std::optional<server_pin::PinContext::Scope> scope;
  if (pinned(connection.end)) scope.emplace(g_pin, connection.end.fingerprint, false);
  esp_http_client_set_user_data(client, &answer);
  esp_http_client_set_url(client, url.c_str());
  esp_http_client_set_method(client, post ? HTTP_METHOD_POST : HTTP_METHOD_GET);
  if (!body.empty()) {
    esp_http_client_set_header(client, "Content-Type", "application/json");
    esp_http_client_set_header(client, "X-Requested-With", "armor");
    esp_http_client_set_post_field(client, body.c_str(), static_cast<int>(body.size()));
  } else {
    esp_http_client_set_post_field(client, nullptr, 0);
    esp_http_client_delete_header(client, "Content-Type");
  }
  if (!cookie.empty()) esp_http_client_set_header(client, "Cookie", cookie.c_str());
  else esp_http_client_delete_header(client, "Cookie");
  if (esp_http_client_perform(client) == ESP_OK) {
    answer.status = esp_http_client_get_status_code(client);
    connection.used = true;
  } else {
    connection.close();   // a request that failed leaves the connection in an unknown state
  }
  return answer;
}

// One request. A connection that stayed open can have been closed by the server while it waited: a request that fails at once on it is made again, once, on a new connection. One that
// fails after waiting (the network is the matter) is not made again here: the turn ends and the wait before the next one grows.
RawAnswer http(Connection& connection, bool post, const std::string& path, const std::string& body, const std::string& cookie) {
  bool was_kept = false;
  const std::int64_t started = now_ms();
  RawAnswer answer = http_once(connection, post, path, body, cookie, was_kept);
  if (answer.status == 0 && was_kept && now_ms() - started < kTimeoutMs / 2) {
    ESP_LOGD(TAG, "the kept connection was closed: a new one is opened");
    answer = http_once(connection, post, path, body, cookie, was_kept);
  }
  return answer;
}

RawHttp over(Connection& connection) {
  return [&connection](bool post, const std::string& path, const std::string& body, const std::string& cookie) { return http(connection, post, path, body, cookie); };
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
void run_order(PanelSession& session, Connection& connection) {
  order::Job job;
  {
    std::lock_guard<std::mutex> guard(g_lock);
    // no order leaves over the public address: the server takes them from the house or the VPN only
    job = g_order.next(now_ms(), g_orders_allowed.load() && !g_remote.load());
    note_ended();
  }
  save_log();
  if (job.kind == order::Job::Kind::kNone) return;
  connection.close();
  const HttpAnswer answer = job.kind == order::Job::Kind::kLook ? session.get(job.path, now_ms()) : session.post(job.path, job.body, now_ms());
  connection.close();
  order::wipe(job.body);
  {
    std::lock_guard<std::mutex> guard(g_lock);
    g_order.answered(job, answer, now_ms());
    note_ended();
    ESP_LOGI(TAG, "battery order: %s %s", order::status_key(g_order.view()), g_order.view().code.c_str());   // never the serial number nor a PIN
  }
  save_log();
}

// With g_lock held: the stage of the spoken order, and a new generation so that the screen acts once.
void voice_stage(voice::Stage stage, std::string heard = std::string()) {
  g_voice.stage = stage;
  g_voice.heard = std::move(heard);
  ++g_voice.generation;
}

// The recording of a spoken order: its own connection, its own headers, sent once (never again, whatever happens to it) and forgotten.
void run_voice(PanelSession& session, const route::Endpoint& end) {
  std::vector<std::int16_t> audio;
  std::string language, grammar;
  {
    std::lock_guard<std::mutex> guard(g_lock);
    if (g_voice_audio.empty()) return;
    audio.swap(g_voice_audio);
    language = g_voice_language;
    grammar = g_voice_grammar;
  }
  RawAnswer answer;
  if (session.ensure(now_ms())) {
    const std::string url = url_of(end, voice::kPath);
    esp_http_client_config_t config = client_config(end, url);
    config.timeout_ms = 30000;   // the server writes it down before it answers
    config.buffer_size_tx = 10240;   // the list of phrases travels in a header
    config.event_handler = on_event;
    config.user_data = &answer;
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client != nullptr) {
      std::optional<server_pin::PinContext::Scope> scope;
      if (pinned(end)) scope.emplace(g_pin, end.fingerprint, false);
      esp_http_client_set_method(client, HTTP_METHOD_POST);
      esp_http_client_set_header(client, "Content-Type", "audio/L16;rate=16000");
      esp_http_client_set_header(client, "X-Requested-With", "armor");
      esp_http_client_set_header(client, "X-Armor-Language", language.c_str());
      esp_http_client_set_header(client, "X-Armor-Grammar", grammar.c_str());
      esp_http_client_set_header(client, "Cookie", session.cookie().c_str());
      esp_http_client_set_post_field(client, reinterpret_cast<const char*>(audio.data()), static_cast<int>(audio.size() * sizeof(std::int16_t)));
      if (esp_http_client_perform(client) == ESP_OK) answer.status = esp_http_client_get_status_code(client);
      esp_http_client_cleanup(client);
    }
  }
  if (answer.status == 401) session.forget();
  std::string heard;
  const voice::Stage stage = voice::answer_of(answer.status, answer.body, heard);
  ESP_LOGI(TAG, "spoken order: %d", answer.status);   // neither the audio nor the words
  std::lock_guard<std::mutex> guard(g_lock);
  voice_stage(stage, std::move(heard));
}

void run_silence(PanelSession& session, Connection& connection) {
  silence::Job job;
  {
    std::lock_guard<std::mutex> guard(g_lock);
    job = g_silence.take(g_silence_allowed.load() && !g_remote.load());
  }
  if (job.body.empty()) return;
  connection.close();
  const HttpAnswer answer = session.post(silence::kPath, job.body, now_ms());
  connection.close();
  order::wipe(job.body);
  std::lock_guard<std::mutex> guard(g_lock);
  g_silence.answered(answer);
  ESP_LOGI(TAG, "notice silencing: %d", answer.status);
}

// The oldest kept order of the service mode, when it is its turn: on a connection of its own, and without the lock while the server is waited for.
void run_service(PanelSession& session, Connection& connection) {
  std::string order;
  {
    std::lock_guard<std::mutex> guard(g_lock);
    order = g_service.due(now_ms(), g_service_admin);
  }
  if (order.empty()) return;
  std::string body;
  {
    std::lock_guard<std::mutex> guard(g_lock);
    body = g_service.body(order, g_service_admin, now_ms());
  }
  connection.close();
  const HttpAnswer answer = session.post(service_delivery::kPath, body, now_ms());
  std::fill(body.begin(), body.end(), '\0');
  connection.close();
  std::lock_guard<std::mutex> guard(g_lock);
  g_service.answered(order, answer.status, answer.body, now_ms());
  if (g_service.done(order) && g_service.refused()) ESP_LOGW(TAG, "service mode: an order was let go, the server refuses it (%d)", answer.status);
}

void task(void*) {
  g_task.store(xTaskGetCurrentTaskHandle());
  // a session and a connection of its own for each address: a cookie or a password of one never goes to the other
  const bool outside_usable = route::public_usable(g_config);
  if (g_config.public_on && !outside_usable) ESP_LOGW(TAG, "the public address is not used: %s", route::public_refusal(g_config));
  Connection house{route::house(g_config)}, outside{outside_usable ? route::outside(g_config) : route::house(g_config)};
  PanelSession house_session(over(house), g_config.user, house.end.password);
  PanelSession outside_session(over(outside), g_config.user, outside.end.password);
  route::Chooser chooser(outside_usable);
  PanelSession* session = &house_session;
  Connection* connection = &house;
  ServerLink link([&session](const std::string& path) { return session->get(path, now_ms()); });
  while (true) {
    run_order(house_session, house);
    run_silence(house_session, house);
    run_voice(house_session, house.end);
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
    if (!g_remote.load()) run_service(house_session, house);   // no order leaves over the public address
    const bool to_outside = chooser.next_is_public(now_ms());
    session = to_outside ? &outside_session : &house_session;
    connection = to_outside ? &outside : &house;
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
      const Transport get = [&session](const std::string& path) { return session->get(path, now_ms()); };
      LinkResult read;
      if (ask.node.empty() && ask.device == kBankDevice) {
        std::vector<std::pair<std::string, std::string>> stacks;
        {
          std::lock_guard<std::mutex> guard(g_lock);
          for (const Battery& battery : g_view.snapshot.batteries) stacks.emplace_back(battery.node, battery.device);
        }
        read = fetch_bank(get, stacks, ask.minutes, fetched);
      } else {
        read = fetch_history(get, ask.node, ask.device, ask.minutes, fetched);
      }
      std::lock_guard<std::mutex> guard(g_lock);
      g_history_loading = g_ask.pending;   // a newer ask arrived meanwhile: it is still waiting
      g_history_result = read;
      if (read == LinkResult::kOk) {
        g_history = std::move(fetched);
        ++g_history_generation;
      }
      if (read != LinkResult::kOk) ESP_LOGW(TAG, "history of %s/%s: %s", ask.node.c_str(), ask.device.c_str(), name_of(read));
    }
    // the page of the cell charts asked for the cells of a battery: read the same way, right after the history of the stack
    CellAsk cells;
    {
      std::lock_guard<std::mutex> guard(g_lock);
      if (g_cell_ask.pending) {
        cells = g_cell_ask;
        g_cell_ask.pending = false;
        g_cell_loading = true;
      }
    }
    if (cells.pending) {
      CellHistory fetched;
      const LinkResult read = fetch_cell_history([&session](const std::string& path) { return session->get(path, now_ms()); }, cells.node, cells.device, cells.module, cells.minutes, fetched);
      std::lock_guard<std::mutex> guard(g_lock);
      g_cell_loading = g_cell_ask.pending;   // a newer ask arrived meanwhile: it is still waiting
      g_cell_result = read;
      if (read == LinkResult::kOk) {
        g_cell_history = std::move(fetched);
        ++g_cell_generation;
      }
      if (read != LinkResult::kOk) ESP_LOGW(TAG, "cells of %s/%s/%d: %s", cells.node.c_str(), cells.device.c_str(), cells.module, name_of(read));
    }
    // the page of the energy asked for a view: read the same way
    int energy_range = -1;
    {
      std::lock_guard<std::mutex> guard(g_lock);
      if (g_energy_ask >= 0) {
        energy_range = g_energy_ask;
        g_energy_ask = -1;
        g_energy_loading = true;
      }
    }
    if (energy_range >= 0) {
      EnergyHistory fetched;
      const LinkResult read = fetch_energy([&session](const std::string& path) { return session->get(path, now_ms()); }, static_cast<std::size_t>(energy_range), fetched);
      std::lock_guard<std::mutex> guard(g_lock);
      g_energy_loading = g_energy_ask >= 0;   // a newer ask arrived meanwhile: it is still waiting
      g_energy_result = read;
      if (read == LinkResult::kOk) {
        g_energy = std::move(fetched);
        ++g_energy_generation;
      }
      if (read != LinkResult::kOk) ESP_LOGW(TAG, "energy view %d: %s", energy_range, name_of(read));
    }
    bool topology = false;
    {
      std::lock_guard<std::mutex> guard(g_lock);
      if (g_topology_ask) {
        topology = true;
        g_topology_ask = false;
      }
    }
    if (topology) {
      Topology fetched;
      const LinkResult read = fetch_topology([&session](const std::string& path) { return session->get(path, now_ms()); }, fetched);
      std::lock_guard<std::mutex> guard(g_lock);
      g_topology_loading = g_topology_ask;
      g_topology_result = read;
      if (read == LinkResult::kOk) {
        g_topology = std::move(fetched);
        ++g_topology_generation;
      }
      if (read != LinkResult::kOk) ESP_LOGW(TAG, "installation: %s", name_of(read));
    }
    const std::int64_t started = now_ms();
    const LinkResult result = link.poll(started);
    chooser.ended(now_ms(), result != LinkResult::kNoServer);
    {
      std::lock_guard<std::mutex> guard(g_retry_lock);
      g_retry.ended(started, now_ms(), result == LinkResult::kOk);   // the try a person asked for comes out with the first turn that began after the touch
    }
    g_remote.store(chooser.on_public());
    const char* said = to_outside && result == LinkResult::kOk ? "reading (public address)" : name_of(result);
    if (said != g_result.load()) ESP_LOGI(TAG, "%s", said);
    g_result.store(said);
    if (result == LinkResult::kOk) {
      std::lock_guard<std::mutex> guard(g_lock);
      g_view.snapshot = link.snapshot();
      g_view.notices = link.notices();
      g_view.orders_enabled = g_view.snapshot.orders_enabled;
      g_view.orders_may = g_view.snapshot.orders_may;
      g_view.orders_no_pin = g_view.snapshot.orders_no_pin;
      if (to_outside) g_view.orders_may = false;
      ++g_view.generation;
      g_last_answer_ms = started;   // dated with the list, not with the end of a slow turn
    }
    // The connection stays open for the next turn (no new handshake every few seconds); one that got no answer is already closed by the request, and so is one that gave something that
    // cannot be read, so that the next turn starts clean.
    if (result == LinkResult::kBadAnswer) connection->close();
    // a turn that lost half of the details does not count as a good one: the count of failed turns is kept
    const unsigned failed = result == LinkResult::kNoServer ? g_failed_turns.load() + 1 : result == LinkResult::kOk && link.partial() ? g_failed_turns.load() : 0;
    g_failed_turns.store(failed);
    // after turns with no answer the wait grows up to the limit of the settings, so that a weak network is not asked again and again
    const std::int64_t wait = backoff::wait_ms(failed, kTurnMs, static_cast<std::int64_t>(g_config.link_backoff_s) * 1000);
    if (failed > 0) ESP_LOGW(TAG, "no answer, turn %u in a row: the next try in %lld ms", failed, static_cast<long long>(wait));
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(wait));   // the pause, cut short by the refresh icon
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

bool retry_now() {
  const TaskHandle_t task_handle = g_task.load();
  if (g_demo.load() || !g_running.load() || task_handle == nullptr) return false;
  {
    std::lock_guard<std::mutex> guard(g_retry_lock);
    if (!g_retry.begin(now_ms())) return false;   // one is already under way
  }
  g_failed_turns.store(0);   // the pause grows again from its start
  xTaskNotifyGive(task_handle);
  return true;
}

void wake() {
  const TaskHandle_t task_handle = g_task.load();
  if (g_demo.load() || !g_running.load() || task_handle == nullptr) return;
  g_failed_turns.store(0);
  xTaskNotifyGive(task_handle);
}

retry::Phase retry_phase() {
  std::lock_guard<std::mutex> guard(g_retry_lock);
  return g_retry.phase(now_ms());
}

View view(std::uint32_t known_generation) {
  if (g_demo.load()) {
    const std::uint32_t seconds = static_cast<std::uint32_t>(now_ms() / 1000);
    View made;
    made.generation = seconds / armor::solarhmi::demo::kStepS + 1;
    made.link = armor::solarhmi::demo::link_at(seconds);
    if (known_generation == made.generation) made.snapshot_kept = true;
    else {
      armor::solarhmi::demo::snapshot(seconds, made.snapshot);
      armor::solarhmi::read_notices(armor::solarhmi::demo::notices_answer(seconds), made.notices);
    }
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
      const std::int64_t end_ms = static_cast<std::int64_t>(std::time(nullptr)) * 1000;
      if (g_ask.node.empty() && g_ask.device == kBankDevice) {
        Snapshot made;
        armor::solarhmi::demo::snapshot(static_cast<std::uint32_t>(now_ms() / 1000), made);
        std::vector<History> stacks;
        for (const Battery& battery : made.batteries) {
          History one;
          read_history(armor::solarhmi::demo::history_answer(battery.device, g_ask.minutes, end_ms), one);
          stacks.push_back(std::move(one));
        }
        g_history = merge_bank(stacks, g_ask.minutes);
      } else {
        read_history(armor::solarhmi::demo::history_answer(g_ask.device, g_ask.minutes, end_ms), g_history);
      }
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

void ask_cell_history(const std::string& node, const std::string& device, int module, int minutes) {
  std::lock_guard<std::mutex> guard(g_lock);
  g_cell_ask = CellAsk{node, device, module, minutes, true};
  g_cell_loading = true;
}

CellHistoryReply cell_history_reply(std::uint32_t known_generation) {
  std::lock_guard<std::mutex> guard(g_lock);
  CellHistoryReply out;
  if (g_demo.load()) {
    if (g_cell_ask.pending) {
      g_cell_ask.pending = false;
      read_cell_history(armor::solarhmi::demo::cell_history_answer(g_cell_ask.device, g_cell_ask.module, g_cell_ask.minutes, static_cast<std::int64_t>(std::time(nullptr)) * 1000), g_cell_history);
      g_cell_history.node = g_cell_ask.node;
      g_cell_history.device = g_cell_ask.device;
      g_cell_history.module = g_cell_ask.module;
      g_cell_history.minutes = g_cell_ask.minutes;
      ++g_cell_generation;
      g_cell_loading = false;
    }
  }
  out.generation = g_cell_generation;
  out.loading = g_cell_loading;
  out.result = g_cell_result;
  out.failed = g_cell_result != LinkResult::kOk;
  // the screen asks twice a second: the points are copied only when a new reading came
  if (known_generation == g_cell_generation) out.kept = true;
  else out.history = g_cell_history;
  return out;
}

void ask_energy(int range) {
  std::lock_guard<std::mutex> guard(g_lock);
  g_energy_ask = range < 0 ? 0 : range;
  g_energy_loading = true;
}

EnergyReply energy_reply(std::uint32_t known_generation) {
  std::lock_guard<std::mutex> guard(g_lock);
  EnergyReply out;
  if (g_demo.load()) {
    if (g_energy_ask >= 0) {
      const auto range = static_cast<std::size_t>(g_energy_ask);
      g_energy_ask = -1;
      read_energy(armor::solarhmi::demo::energy_answer(range), g_energy);
      g_energy.range = static_cast<int>(range);
      ++g_energy_generation;
      g_energy_loading = false;
    }
  }
  out.generation = g_energy_generation;
  out.loading = g_energy_loading;
  out.result = g_energy_result;
  out.failed = g_energy_result != LinkResult::kOk;
  // the screen asks twice a second: the periods are copied only when a new reading came
  if (known_generation == g_energy_generation) out.kept = true;
  else out.history = g_energy;
  return out;
}

void ask_topology() {
  std::lock_guard<std::mutex> guard(g_lock);
  g_topology_ask = true;
  g_topology_loading = true;
}

TopologyReply topology_reply(std::uint32_t known_generation) {
  std::lock_guard<std::mutex> guard(g_lock);
  if (g_demo.load() && g_topology_ask) {
    g_topology_ask = false;
    read_topology(armor::solarhmi::demo::topology_answer(), g_topology);
    ++g_topology_generation;
    g_topology_loading = false;
  }
  TopologyReply out;
  out.generation = g_topology_generation;
  out.loading = g_topology_loading;
  out.result = g_topology_result;
  out.failed = g_topology_result != LinkResult::kOk;
  if (known_generation == g_topology_generation) out.kept = true;
  else out.topology = g_topology;
  return out;
}

bool voice_recording() {
  std::lock_guard<std::mutex> guard(g_lock);
  if (g_voice.stage == voice::Stage::kRecording || g_voice.stage == voice::Stage::kSending) return false;
  if (g_demo.load() || !g_running.load() || g_remote.load()) {
    voice_stage(voice::Stage::kFailed);
    return false;
  }
  voice_stage(voice::Stage::kRecording);
  return true;
}

void voice_send(std::vector<std::int16_t> samples, const std::string& language, const std::string& grammar_header) {
  {
    std::lock_guard<std::mutex> guard(g_lock);
    if (g_voice.stage != voice::Stage::kRecording) return;
    if (samples.empty() || samples.size() * sizeof(std::int16_t) > voice::kMaxAudioBytes || grammar_header.empty()) {
      voice_stage(voice::Stage::kFailed);
      return;
    }
    g_voice_audio = std::move(samples);
    g_voice_language = language;
    g_voice_grammar = grammar_header;
    voice_stage(voice::Stage::kSending);
  }
  wake();
}

voice::Turn voice_turn() {
  std::lock_guard<std::mutex> guard(g_lock);
  return g_voice;
}

void voice_dismiss() {
  std::lock_guard<std::mutex> guard(g_lock);
  if (g_voice.stage != voice::Stage::kRecording && g_voice.stage != voice::Stage::kSending && g_voice.stage != voice::Stage::kIdle) voice_stage(voice::Stage::kIdle);
}

void allow_silence(bool allowed) { g_silence_allowed.store(allowed); }

bool silence_start(const std::string& id, bool silenced, const std::string& pin) {
  if (!g_running.load() || g_remote.load()) return false;
  {
    std::lock_guard<std::mutex> guard(g_lock);
    if (!g_silence.start(id, silenced, pin, g_silence_allowed.load())) return false;
  }
  wake();
  return true;
}

silence::View silence_view() {
  std::lock_guard<std::mutex> guard(g_lock);
  return g_silence.view();
}

void silence_dismiss() {
  std::lock_guard<std::mutex> guard(g_lock);
  g_silence.dismiss();
}

void allow_orders(bool allowed) { g_orders_allowed.store(allowed); }

bool order_start(const std::string& node, int port, const std::string& serial, const std::string& pin, const std::string& op) {
  if (!g_running.load() || !g_orders_allowed.load() || g_remote.load()) return false;
  std::lock_guard<std::mutex> guard(g_lock);
  return g_order.start(node, port, serial, pin, now_ms(), op);
}

bool order_execute(const std::string& serial, const std::string& pin) {
  if (!g_running.load() || !g_orders_allowed.load() || g_remote.load()) return false;
  std::lock_guard<std::mutex> guard(g_lock);
  return g_order.execute(serial, pin, now_ms());
}

service_delivery::Handover service_deliver(const std::string& order, bool needs_admin) {
  std::lock_guard<std::mutex> guard(g_lock);
  if (!g_running.load()) return service_delivery::Handover::kKeep;
  g_service.offer(order);
  g_service_admin = needs_admin;
  return g_service.handover(order);
}

void service_approve(const std::string& user, const std::string& pin) {
  std::lock_guard<std::mutex> guard(g_lock);
  g_service.approve(user, pin, now_ms());
}

service_delivery::ApprovalState service_approval() {
  std::lock_guard<std::mutex> guard(g_lock);
  service_delivery::ApprovalState out;
  out.approved = g_service.approved(now_ms());
  out.problem = g_service.problem();
  return out;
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

std::int64_t answer_age_s() {
  std::lock_guard<std::mutex> guard(g_lock);
  return g_last_answer_ms < 0 ? -1 : (now_ms() - g_last_answer_ms) / 1000;
}

unsigned failed_turns() { return g_failed_turns.load(); }

std::string server_firmware(const PanelConfig& config, const std::string& board, const std::string& running, serverupdate::Offer& offer, const Take& take) {
  offer = serverupdate::Offer{};
  if (!config.server_ready()) return "no_server";
  const std::string path = serverupdate::check_path(board, running);
  if (path.empty()) return "bad_answer";
  // the house address first; the public one only when nothing comes back from it
  std::vector<route::Endpoint> ends{route::house(config)};
  if (route::public_usable(config)) ends.push_back(route::outside(config));
  std::string reason = "server_no_answer";
  for (const route::Endpoint& end : ends) {
    Connection connection{end};
    PanelSession session(over(connection), config.user, end.password);
    const HttpAnswer answer = session.get(path, now_ms());
    connection.close();
    if (answer.status == 0) continue;
    if (answer.status != 200) return serverupdate::status_reason(answer.status);
    reason = serverupdate::read_offer(answer.body, running, offer);
    if (!reason.empty() || offer.version.empty() || !take) return reason;
    const std::string url = url_of(end, serverupdate::image_path(board, offer.version));
    esp_http_client_config_t wanted = client_config(end, url);
    wanted.timeout_ms = 15000;
    esp_http_client_handle_t client = esp_http_client_init(&wanted);
    if (client == nullptr) return "low_memory";
    esp_http_client_set_header(client, "Cookie", session.cookie().c_str());
    esp_err_t opened = ESP_FAIL;
    {
      std::optional<server_pin::PinContext::Scope> scope;   // only while the handshake is made
      if (pinned(end)) scope.emplace(g_pin, end.fingerprint, false);
      opened = esp_http_client_open(client, 0);
    }
    if (opened != ESP_OK) reason = "server_no_answer";
    else {
      const std::int64_t length = esp_http_client_fetch_headers(client);
      const int status = esp_http_client_get_status_code(client);
      if (status != 200) reason = serverupdate::status_reason(status);
      else if (length != static_cast<std::int64_t>(offer.size)) reason = "bad_answer";
      else
        reason = take(offer.size, offer.signature, [client](char* buffer, std::size_t size) {
          const int got = esp_http_client_read(client, buffer, static_cast<int>(size));
          return got > 0 ? got : -1;   // the end of the answer or a cut: the install stops
        });
    }
    esp_http_client_cleanup(client);
    return reason;
  }
  return reason;
}

}  // namespace armor::solarhmi::net
