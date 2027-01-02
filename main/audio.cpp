// ARMOR-NODE-SOLAR-HMI - the sound of the board (see audio.hpp).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include "audio.hpp"

#include <sys/stat.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <mutex>
#include <vector>

#include "board.h"
#include "board_p4_jc1060.h"
#include "driver/gpio.h"
#include "driver/i2s_std.h"
#include "esp_codec_dev.h"
#include "esp_codec_dev_defaults.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sd_card.hpp"

namespace armor::solarhmi::audio {
namespace {

constexpr const char* TAG = "audio";
constexpr int kStackBytes = 10240;   // it reads the card by DMA: its stack stays in the internal memory; starting the codec and writing its log need about 6 KB
constexpr std::size_t kChunk = 512;
constexpr int kMeterMs = 3000;      // how long one ask keeps the microphone read

std::mutex g_lock;
std::vector<std::pair<sound::Event, PanelConfig>> g_waiting;   // under g_lock, at most kWaiting
constexpr std::size_t kWaiting = 4;
TaskHandle_t g_task = nullptr;   // under g_lock
std::atomic<int> g_level{-1};
std::atomic<std::int64_t> g_meter_until{0};
std::function<void(std::vector<std::int16_t>)> g_record_done;   // under g_lock: a recording asked for
int g_record_seconds = 0;                                       // under g_lock
std::atomic<bool> g_recording{false}, g_record_stop{false}, g_hush{false};
std::int16_t g_mic_frame[2 * 800];   // 50 ms, the two channels of the line; only the sound task reads (the level test or a recording, never both), and it is too big for its stack

esp_codec_dev_handle_t g_codec = nullptr;   // only the task, like what follows
bool g_tried = false;

bool open_codec() {
  if (g_tried) return g_codec != nullptr;
  g_tried = true;
  if (board_i2c_bus() == nullptr) return false;
  const gpio_config_t amplifier{.pin_bit_mask = 1ULL << SOLAR_PIN_AUDIO_AMPLIFIER, .mode = GPIO_MODE_OUTPUT, .pull_up_en = GPIO_PULLUP_DISABLE, .pull_down_en = GPIO_PULLDOWN_ENABLE, .intr_type = GPIO_INTR_DISABLE};
  gpio_config(&amplifier);
  gpio_set_level(static_cast<gpio_num_t>(SOLAR_PIN_AUDIO_AMPLIFIER), 0);
  i2s_chan_config_t channels = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  channels.auto_clear = true;
  i2s_chan_handle_t tx = nullptr, rx = nullptr;
  if (i2s_new_channel(&channels, &tx, &rx) != ESP_OK) return false;
  i2s_std_config_t std_config{};
  std_config.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(sound::kRate);
  std_config.slot_cfg = I2S_STD_PHILIP_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
  std_config.gpio_cfg.mclk = static_cast<gpio_num_t>(SOLAR_PIN_I2S_MCLK);
  std_config.gpio_cfg.bclk = static_cast<gpio_num_t>(SOLAR_PIN_I2S_BCLK);
  std_config.gpio_cfg.ws = static_cast<gpio_num_t>(SOLAR_PIN_I2S_LRCK);
  std_config.gpio_cfg.dout = static_cast<gpio_num_t>(SOLAR_PIN_I2S_DOUT);
  std_config.gpio_cfg.din = I2S_GPIO_UNUSED;
  if (i2s_channel_init_std_mode(tx, &std_config) != ESP_OK || i2s_channel_enable(tx) != ESP_OK) return false;
  std_config.gpio_cfg.dout = I2S_GPIO_UNUSED;
  std_config.gpio_cfg.din = static_cast<gpio_num_t>(SOLAR_PIN_I2S_DIN);
  if (i2s_channel_init_std_mode(rx, &std_config) != ESP_OK || i2s_channel_enable(rx) != ESP_OK) return false;
  audio_codec_i2s_cfg_t i2s_config{};
  i2s_config.port = I2S_NUM_0;
  i2s_config.rx_handle = rx;
  i2s_config.tx_handle = tx;
  const audio_codec_data_if_t* data = audio_codec_new_i2s_data(&i2s_config);
  audio_codec_i2c_cfg_t i2c_config{};
  i2c_config.port = I2C_NUM_0;
  i2c_config.addr = ES8311_CODEC_DEFAULT_ADDR;
  i2c_config.bus_handle = board_i2c_bus();
  const audio_codec_ctrl_if_t* control = audio_codec_new_i2c_ctrl(&i2c_config);
  if (data == nullptr || control == nullptr) return false;
  es8311_codec_cfg_t codec{};
  codec.ctrl_if = control;
  codec.gpio_if = audio_codec_new_gpio();
  codec.codec_mode = ESP_CODEC_DEV_WORK_MODE_BOTH;
  codec.pa_pin = GPIO_NUM_NC;   // the amplifier is switched here, only while something plays
  codec.use_mclk = true;
  codec.hw_gain.pa_voltage = 5;
  codec.hw_gain.codec_dac_voltage = 3.3;
  const audio_codec_if_t* codec_if = es8311_codec_new(&codec);
  if (codec_if == nullptr) return false;
  esp_codec_dev_cfg_t device{};
  device.dev_type = ESP_CODEC_DEV_TYPE_IN_OUT;
  device.codec_if = codec_if;
  device.data_if = data;
  g_codec = esp_codec_dev_new(&device);
  esp_codec_dev_sample_info_t format{};
  format.sample_rate = sound::kRate;
  format.channel = 2;
  format.bits_per_sample = 16;
  if (g_codec == nullptr || esp_codec_dev_open(g_codec, &format) != ESP_CODEC_DEV_OK) {
    ESP_LOGW(TAG, "the codec (ES8311) does not answer: the screen works without sound");
    g_codec = nullptr;
    return false;
  }
  esp_codec_dev_set_in_gain(g_codec, 30.0f);
  return true;
}

// The spoken message of the card, or empty when there is none or it is not one the screen can play.
std::vector<std::int16_t> clip(const std::string& path) {
  std::vector<std::int16_t> out;
  std::vector<std::uint8_t> file;
  {
    const std::unique_lock<std::mutex> files = sd::lock_soon();   // a download or a copy keeps the card: the alarm is not made to wait for it
    if (!files.owns_lock() || !sd::ready()) return out;
    const std::string full = std::string(sd::kRoot) + path;
    struct stat info {};
    if (stat(full.c_str(), &info) != 0 || info.st_size <= 0 || static_cast<std::size_t>(info.st_size) > sound::kMaxClipBytes) return out;
    std::FILE* handle = std::fopen(full.c_str(), "rb");
    if (handle == nullptr) return out;
    file.resize(static_cast<std::size_t>(info.st_size));
    const bool whole = std::fread(file.data(), 1, file.size(), handle) == file.size();
    std::fclose(handle);
    if (!whole) return out;
  }
  std::size_t offset = 0, length = 0;
  if (!sound::wav_data(file.data(), file.size(), offset, length)) {
    ESP_LOGW(TAG, "%s is not a 16 kHz, one channel, 16 bit WAV file", path.c_str());
    return out;
  }
  out.resize(length / 2);
  for (std::size_t i = 0; i < out.size(); ++i) out[i] = static_cast<std::int16_t>(file[offset + 2 * i] | (file[offset + 2 * i + 1] << 8));
  return out;
}

void sound_out(sound::Event event, const PanelConfig& config) {
  if (!open_codec()) return;
  // the beeps are played first and the spoken message is read from the card after them, so that a card in use never delays an alarm
  std::vector<std::int16_t> samples = sound::samples_of(sound::tones_of(event));
  esp_codec_dev_set_out_vol(g_codec, config.volume);
  gpio_set_level(static_cast<gpio_num_t>(SOLAR_PIN_AUDIO_AMPLIFIER), 1);
  vTaskDelay(pdMS_TO_TICKS(20));
  std::vector<std::int16_t> stereo(kChunk * 2);
  g_hush.store(false);
  bool failed = false;
  for (int part = 0; part < 2 && !failed && !g_hush.load(); ++part) {
    if (part == 1) samples = config.voice_on ? clip(sound::clip_path(config.language, event)) : std::vector<std::int16_t>{};
    for (std::size_t done = 0; done < samples.size() && !g_hush.load() && !failed; done += kChunk) {
      const std::size_t n = std::min(kChunk, samples.size() - done);
      for (std::size_t i = 0; i < n; ++i) stereo[2 * i] = stereo[2 * i + 1] = samples[done + i];
      failed = esp_codec_dev_write(g_codec, stereo.data(), static_cast<int>(n * 2 * sizeof(std::int16_t))) != ESP_CODEC_DEV_OK;
    }
  }
  vTaskDelay(pdMS_TO_TICKS(60));   // the last samples are still in the buffers
  gpio_set_level(static_cast<gpio_num_t>(SOLAR_PIN_AUDIO_AMPLIFIER), 0);
}

void meter() {
  if (!open_codec()) return;
  if (esp_codec_dev_read(g_codec, g_mic_frame, sizeof g_mic_frame) != ESP_CODEC_DEV_OK) return;
  static std::int16_t mono[800];
  for (int i = 0; i < 800; ++i) mono[i] = g_mic_frame[2 * i];
  g_level.store(sound::level_of(mono, 800));
}

// The recording of one spoken order, in steps of 50 ms.
void record() {
  std::function<void(std::vector<std::int16_t>)> done;
  int seconds = 0;
  {
    std::lock_guard<std::mutex> guard(g_lock);
    done.swap(g_record_done);
    seconds = g_record_seconds;
  }
  if (!done) return;
  std::vector<std::int16_t> out;
  if (open_codec()) {
    const std::size_t most = static_cast<std::size_t>(sound::kRate) * static_cast<std::size_t>(seconds);
    out.reserve(most);
    while (out.size() + 800 <= most && !g_record_stop.load()) {
      if (esp_codec_dev_read(g_codec, g_mic_frame, sizeof g_mic_frame) != ESP_CODEC_DEV_OK) break;
      for (int i = 0; i < 800; ++i) out.push_back(g_mic_frame[2 * i]);
    }
  }
  g_recording.store(false);
  done(std::move(out));
}

void task(void*) {
  for (;;) {
    const bool metering = esp_timer_get_time() / 1000 < g_meter_until.load();
    ulTaskNotifyTake(pdTRUE, metering ? pdMS_TO_TICKS(20) : portMAX_DELAY);
    record();
    for (;;) {
      std::pair<sound::Event, PanelConfig> next;
      {
        std::lock_guard<std::mutex> guard(g_lock);
        if (g_waiting.empty()) break;
        next = g_waiting.front();
        g_waiting.erase(g_waiting.begin());
      }
      sound_out(next.first, next.second);
    }
    if (esp_timer_get_time() / 1000 < g_meter_until.load()) meter();
    else g_level.store(-1);
  }
}

// With g_lock held. False when the task cannot be made.
bool wake() {
  if (g_task == nullptr && xTaskCreate(task, "sound", kStackBytes, nullptr, 3, &g_task) != pdPASS) {
    g_task = nullptr;
    return false;
  }
  xTaskNotifyGive(g_task);
  return true;
}

}  // namespace

void play(sound::Event event, const PanelConfig& config) {
  if (!config.sound_on || config.volume <= 0) return;
  std::lock_guard<std::mutex> guard(g_lock);
  if (g_waiting.size() >= kWaiting) return;
  g_waiting.emplace_back(event, config);
  wake();
}

bool record_start(int max_seconds, std::function<void(std::vector<std::int16_t>)> done) {
  std::lock_guard<std::mutex> guard(g_lock);
  if (g_recording.load() || !done) return false;
  g_record_done = std::move(done);
  g_record_seconds = max_seconds < 1 ? 1 : max_seconds > 10 ? 10 : max_seconds;
  g_record_stop.store(false);
  g_recording.store(true);
  g_waiting.clear();   // the speaker would be heard by the microphone
  g_hush.store(true);
  if (!wake()) {
    g_record_done = nullptr;
    g_recording.store(false);
    return false;
  }
  return true;
}

void record_stop() { g_record_stop.store(true); }

bool recording() { return g_recording.load(); }

void hush() {
  std::lock_guard<std::mutex> guard(g_lock);
  g_waiting.clear();
  g_hush.store(true);
}

int microphone_level() {
  g_meter_until.store(esp_timer_get_time() / 1000 + kMeterMs);
  std::lock_guard<std::mutex> guard(g_lock);
  wake();
  return g_level.load();
}

}  // namespace armor::solarhmi::audio
