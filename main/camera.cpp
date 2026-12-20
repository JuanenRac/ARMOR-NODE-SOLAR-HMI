// ARMOR-NODE-SOLAR-HMI - the front camera: OV02C10 at 1288 x 728 RAW10 on MIPI-CSI, the ISP of the chip giving 8-bit raw points, a grey picture of 644 x 364 made of each frame, its
// exposure kept by this code (the ISP's own control loop and its colour pipeline are not used: a QR needs neither), quirc to read the codes. NOT VERIFIED ON A BOARD.
// The sensor's SCCB is the I2C bus the touch panel already uses (pins 7 and 8): the handle of that bus is shared, no second driver is made on the same pins. The board has no
// reset or power-down pin for the sensor. The register values are those of the maker's examples (main/ov02c10_tables.h, Apache-2.0).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include "camera.hpp"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <vector>

#include "driver/isp.h"
#include "esp_attr.h"
#include "esp_cam_ctlr.h"
#include "esp_cam_ctlr_csi.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "ov02c10_tables.h"
#include "quirc.h"
#include "scan_model.hpp"
#include "sdkconfig.h"

namespace armor::solarhmi::camera {
namespace {

constexpr const char* TAG = "camera";
constexpr std::uint16_t kAddress = 0x36;
constexpr std::uint16_t kChipId = 0x5602;
constexpr std::uint32_t kSccbHz = 100000;          // the speed of the maker's examples
constexpr int kStackBytes = 16384;                 // the decoder's pictures are on the heap, but quirc_decode holds its own 9 KB data stream on the stack (6 KB made the task overflow)
constexpr TickType_t kFrameWait = pdMS_TO_TICKS(1000);
constexpr int kMissedFrames = 3;                   // frames in a row that never came: the camera is said to have failed
constexpr int kExposureEvery = 3;                  // pictures between two changes of the exposure

enum class State { kOff, kStarting, kRunning, kFailed };

i2c_master_dev_handle_t g_sensor = nullptr;
bool g_present = false;
std::string g_found = "not looked for";
std::mutex g_lock;                                 // g_failure and g_found
std::string g_failure;
std::atomic<State> g_state{State::kOff};
std::atomic<bool> g_stop{false};
std::atomic<bool> g_task_alive{false};
scan::Mailbox g_mailbox;

esp_err_t write_reg(std::uint16_t reg, std::uint8_t value) {
  const std::uint8_t bytes[3] = {static_cast<std::uint8_t>(reg >> 8), static_cast<std::uint8_t>(reg & 0xFF), value};
  return i2c_master_transmit(g_sensor, bytes, sizeof bytes, 100);
}

esp_err_t read_reg(std::uint16_t reg, std::uint8_t& value) {
  const std::uint8_t address[2] = {static_cast<std::uint8_t>(reg >> 8), static_cast<std::uint8_t>(reg & 0xFF)};
  return i2c_master_transmit_receive(g_sensor, address, sizeof address, &value, 1, 100);
}

void fail(const char* why, esp_err_t error = ESP_OK) {
  std::string reason = why;
  if (error != ESP_OK) reason += std::string(" ") + esp_err_to_name(error);
  ESP_LOGW(TAG, "the camera stopped: %s", reason.c_str());
  {
    std::lock_guard<std::mutex> guard(g_lock);
    g_failure = reason;
  }
  g_state.store(State::kFailed);
}

esp_err_t write_exposure(const scan::Exposure& e) {
  esp_err_t error = write_reg(0x3501, static_cast<std::uint8_t>((e.lines >> 8) & 0xFF));
  if (error == ESP_OK) error = write_reg(0x3502, static_cast<std::uint8_t>(e.lines & 0xFF));
  const std::uint8_t* gain = kSolarOv02c10Gain[e.gain];
  if (error == ESP_OK) error = write_reg(0x3509, gain[0]);
  if (error == ESP_OK) error = write_reg(0x3508, gain[1]);
  if (error == ESP_OK) error = write_reg(0x350a, gain[2]);
  return error;
}

// The two raw frames the receiver fills in turn. The driver syncs the cache over the whole buffer it is given, so each buffer starts on a cache line and its length is rounded up to
// whole cache lines (the driver's own backup buffer is not, for this picture size, which made the start fail with ESP_ERR_INVALID_ARG: it is switched off). The receiver never writes
// into the frame being read: the one in use is left alone and the other is filled.
constexpr std::size_t kCacheLine = 128;
std::uint8_t* g_frames[2] = {nullptr, nullptr};
std::size_t g_frame_len = 0;
std::atomic<int> g_filling{0};   // the frame the receiver is writing now
std::atomic<int> g_ready{-1};    // the last frame that arrived whole
std::atomic<int> g_in_use{-1};   // the frame the task is reading

bool IRAM_ATTR next_frame(esp_cam_ctlr_handle_t, esp_cam_ctlr_trans_t* trans, void*) {
  const int busy = g_in_use.load();
  const int last = g_ready.load();
  int pick = busy == 0 ? 1 : (busy == 1 ? 0 : (last == 0 ? 1 : 0));
  g_filling.store(pick);
  trans->buffer = g_frames[pick];
  trans->buflen = g_frame_len;
  return false;
}

bool IRAM_ATTR frame_done(esp_cam_ctlr_handle_t, esp_cam_ctlr_trans_t*, void* user) {
  g_ready.store(g_filling.load());
  BaseType_t woken = pdFALSE;
  xSemaphoreGiveFromISR(static_cast<SemaphoreHandle_t>(user), &woken);
  return woken == pdTRUE;
}

// Everything the running camera holds, given back in the reverse order whatever step it reached.
struct Rig {
  esp_cam_ctlr_handle_t receiver = nullptr;
  bool receiver_on = false, receiver_started = false;
  isp_proc_handle_t isp = nullptr;
  bool isp_on = false;
  bool streaming = false;
  SemaphoreHandle_t done = nullptr;
  struct quirc* decoder = nullptr;
  struct quirc_code* code = nullptr;
  struct quirc_data* data = nullptr;
  std::vector<std::uint8_t> preview;

  ~Rig() {
    if (streaming) {
      write_reg(0x4800, 0x00);
      write_reg(0x0100, 0x00);   // standby
    }
    if (receiver_started) esp_cam_ctlr_stop(receiver);
    if (receiver_on) esp_cam_ctlr_disable(receiver);
    if (isp_on) esp_isp_disable(isp);
    if (isp != nullptr) esp_isp_del_processor(isp);
    if (receiver != nullptr) esp_cam_ctlr_del(receiver);
    for (std::uint8_t*& buffer : g_frames) {
      if (buffer != nullptr) heap_caps_free(buffer);
      buffer = nullptr;
    }
    g_in_use.store(-1);
    g_ready.store(-1);
    if (done != nullptr) vSemaphoreDelete(done);
    if (decoder != nullptr) quirc_destroy(decoder);
    std::free(code);
    std::free(data);
  }
};

void run() {
  Rig rig;
  // the sensor: its start-up table ends in standby
  for (const solar_ov02c10_reg_t& entry : kSolarOv02c10Start) {
    const esp_err_t error = write_reg(entry.reg, entry.value);
    if (error != ESP_OK) return fail("sensor_setup", error);
    if (entry.reg == 0x0103) vTaskDelay(pdMS_TO_TICKS(5));   // after its own reset
  }
  // the receiver: RAW10 in, the ISP between, 8-bit raw points out
  esp_cam_ctlr_csi_config_t csi{};
  csi.ctlr_id = 0;
  csi.clk_src = MIPI_CSI_PHY_CLK_SRC_DEFAULT;
  csi.h_res = scan::kSensorWidth;
  csi.v_res = scan::kSensorHeight;
  csi.data_lane_num = CONFIG_SOLAR_CAMERA_LANES;
  csi.lane_bit_rate_mbps = CONFIG_SOLAR_CAMERA_LANE_MBPS;
  csi.input_data_color_type = CAM_CTLR_COLOR_RAW10;
  csi.output_data_color_type = CAM_CTLR_COLOR_RAW8;
  csi.queue_items = 1;
  csi.bk_buffer_dis = 1;   // the frames go to the two buffers of this file, whose length is whole cache lines
  esp_err_t error = esp_cam_new_csi_ctlr(&csi, &rig.receiver);
  if (error != ESP_OK) return fail("receiver", error);
  rig.done = xSemaphoreCreateBinary();
  if (rig.done == nullptr) return fail("no_memory");
  esp_cam_ctlr_evt_cbs_t callbacks{};
  callbacks.on_get_new_trans = next_frame;
  callbacks.on_trans_finished = frame_done;
  error = esp_cam_ctlr_register_event_callbacks(rig.receiver, &callbacks, rig.done);
  if (error != ESP_OK) return fail("receiver", error);
  error = esp_cam_ctlr_enable(rig.receiver);
  if (error != ESP_OK) return fail("receiver", error);
  rig.receiver_on = true;
  esp_isp_processor_cfg_t isp{};
  isp.clk_hz = 80 * 1000 * 1000;
  isp.input_data_source = ISP_INPUT_DATA_SOURCE_CSI;
  isp.input_data_color_type = ISP_COLOR_RAW10;
  isp.output_data_color_type = ISP_COLOR_RAW8;
  isp.h_res = scan::kSensorWidth;
  isp.v_res = scan::kSensorHeight;
  isp.bayer_order = COLOR_RAW_ELEMENT_ORDER_GBRG;
  error = esp_isp_new_processor(&isp, &rig.isp);
  if (error != ESP_OK) return fail("isp", error);
  error = esp_isp_enable(rig.isp);
  if (error != ESP_OK) return fail("isp", error);
  rig.isp_on = true;
  // the buffers: one raw frame for the receiver, the decoder's picture, the preview
  const std::size_t frame_bytes = static_cast<std::size_t>(scan::kSensorWidth) * scan::kSensorHeight;
  g_frame_len = (frame_bytes + kCacheLine - 1) / kCacheLine * kCacheLine;
  g_in_use.store(-1);
  g_ready.store(-1);
  g_filling.store(0);
  for (std::uint8_t*& buffer : g_frames) buffer = static_cast<std::uint8_t*>(heap_caps_aligned_calloc(kCacheLine, 1, g_frame_len, MALLOC_CAP_SPIRAM));
  rig.decoder = quirc_new();
  rig.code = static_cast<struct quirc_code*>(std::malloc(sizeof(struct quirc_code)));
  rig.data = static_cast<struct quirc_data*>(std::malloc(sizeof(struct quirc_data)));
  rig.preview.resize(scan::kGreyBytes);
  if (g_frames[0] == nullptr || g_frames[1] == nullptr || rig.decoder == nullptr || rig.code == nullptr || rig.data == nullptr || quirc_resize(rig.decoder, scan::kGreyWidth, scan::kGreyHeight) < 0)
    return fail("no_memory");
  error = esp_cam_ctlr_start(rig.receiver);
  if (error != ESP_OK) return fail("receiver", error);
  rig.receiver_started = true;
  scan::Exposure exposure{0x46C, 0};   // what the table sets
  if (write_reg(0x4800, 0x64) != ESP_OK || write_reg(0x0100, 0x01) != ESP_OK) return fail("sensor_stream");
  rig.streaming = true;

  int missed = 0, pictures = 0;
  bool told_running = false;
  while (!g_stop.load()) {
    if (xSemaphoreTake(rig.done, kFrameWait) != pdTRUE) {
      if (++missed >= kMissedFrames) return fail("no_frames");
      continue;
    }
    missed = 0;
    const int frame_index = g_ready.load();
    if (frame_index < 0) continue;
    g_in_use.store(frame_index);   // from now on the receiver fills the other one
    const std::uint8_t* frame = g_frames[frame_index];
    if (!told_running) {
      g_state.store(State::kRunning);
      told_running = true;
      ESP_LOGI(TAG, "frames arrive");
    }
    int width = 0, height = 0;
    std::uint8_t* grey = quirc_begin(rig.decoder, &width, &height);
    scan::bayer_to_grey(frame, scan::kSensorWidth, scan::kSensorHeight, grey, false);
    // the preview before the decoder, which writes over its picture
    scan::mirrored(grey, width, height, rig.preview.data());
    g_mailbox.post_picture(rig.preview.data(), width, height);
    if (++pictures % kExposureEvery == 0) {
      const scan::Exposure next = scan::next_exposure(exposure, scan::middle_mean(grey, width, height));
      if ((next.lines != exposure.lines || next.gain != exposure.gain) && write_exposure(next) == ESP_OK) exposure = next;
    }
    quirc_end(rig.decoder);
    const int count = quirc_count(rig.decoder);
    for (int i = 0; i < count; ++i) {
      quirc_extract(rig.decoder, i, rig.code);
      quirc_decode_error_t result = quirc_decode(rig.code, rig.data);
      if (result == QUIRC_ERROR_DATA_ECC) {   // a code seen in a mirror
        quirc_flip(rig.code);
        result = quirc_decode(rig.code, rig.data);
      }
      if (result == QUIRC_SUCCESS && rig.data->payload_len > 0)
        g_mailbox.post_text(std::string(reinterpret_cast<const char*>(rig.data->payload), static_cast<std::size_t>(rig.data->payload_len)));
    }
    g_in_use.store(-1);
    vTaskDelay(1);   // the drawing task and the network before the next frame
  }
  g_state.store(State::kOff);
}

void task(void*) {
  run();   // the rig is given back when run() leaves, before the task ends
  g_mailbox.clear();
  ESP_LOGI(TAG, "off, %u bytes of internal memory free", static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)));
  g_task_alive.store(false);
  vTaskDelete(nullptr);
}

}  // namespace

bool probe(i2c_master_bus_handle_t bus) {
  std::string found;
  if (bus == nullptr) {
    found = "no I2C bus";
  } else if (g_sensor == nullptr) {
    i2c_device_config_t device{};
    device.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    device.device_address = kAddress;
    device.scl_speed_hz = kSccbHz;
    const esp_err_t error = i2c_master_bus_add_device(bus, &device, &g_sensor);
    if (error != ESP_OK) found = std::string("SCCB device not made: ") + esp_err_to_name(error);
  }
  if (found.empty()) {
    std::uint8_t high = 0, low = 0;
    esp_err_t error = read_reg(0x300A, high);
    if (error == ESP_OK) error = read_reg(0x300B, low);
    const unsigned id = (static_cast<unsigned>(high) << 8) | low;
    char line[120];
    if (error != ESP_OK) std::snprintf(line, sizeof line, "no answer at 0x%02X (%s)", kAddress, esp_err_to_name(error));
    else if (id != kChipId) std::snprintf(line, sizeof line, "0x%02X answers with id 0x%04X, not an OV02C10", kAddress, id);
    else std::snprintf(line, sizeof line, "OV02C10 at 0x%02X, %dx%d RAW10, %d lane(s) at %d Mbps", kAddress, scan::kSensorWidth, scan::kSensorHeight, CONFIG_SOLAR_CAMERA_LANES,
                       CONFIG_SOLAR_CAMERA_LANE_MBPS);
    found = line;
    g_present = error == ESP_OK && id == kChipId;
  }
  if (g_present) ESP_LOGI(TAG, "%s", found.c_str());
  else ESP_LOGW(TAG, "no camera: %s (the Scan button is not shown)", found.c_str());
  std::lock_guard<std::mutex> guard(g_lock);
  g_found = found;
  return g_present;
}

std::string description() {
  std::lock_guard<std::mutex> guard(g_lock);
  if (g_failure.empty()) return g_found;
  return g_found + " | last start failed: " + g_failure;
}

bool start() {
  if (!g_present) return false;
  // a camera still ending is given a moment
  for (int i = 0; i < 20 && g_task_alive.load(); ++i) vTaskDelay(pdMS_TO_TICKS(50));
  if (g_task_alive.load()) return false;
  {
    std::lock_guard<std::mutex> guard(g_lock);
    g_failure.clear();
  }
  g_mailbox.clear();
  g_stop.store(false);
  g_state.store(State::kStarting);
  g_task_alive.store(true);
  if (xTaskCreatePinnedToCore(task, "camera-scan", kStackBytes, nullptr, 2, nullptr, 1) != pdPASS) {
    g_task_alive.store(false);
    fail("no_task");
    return false;
  }
  return true;
}

void stop() { g_stop.store(true); }

std::string state() {
  switch (g_state.load()) {
    case State::kStarting: return "starting";
    case State::kRunning: return "running";
    case State::kFailed: {
      std::lock_guard<std::mutex> guard(g_lock);
      return "failed:" + g_failure;
    }
    case State::kOff: break;
  }
  return "off";
}

bool picture(std::uint32_t& known, std::uint8_t* grey, int width, int height) { return g_mailbox.take_picture(known, grey, width, height); }

bool text(std::string& out) { return g_mailbox.take_text(out); }

}  // namespace armor::solarhmi::camera
