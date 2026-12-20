// ARMOR-NODE-SOLAR-HMI - the reading of the battery of the screen (see battery.hpp). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include "battery.hpp"

#include <mutex>

#include "board_p4_jc1060.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"

namespace armor::solarhmi::batt {
namespace {

constexpr const char* TAG = "battery";
constexpr int kSamples = 16;

std::mutex g_lock;
battery::State g_state;            // under g_lock
battery::Gauge g_gauge;            // only the main task, like what follows
adc_oneshot_unit_handle_t g_unit = nullptr;
adc_cali_handle_t g_calibration = nullptr;
adc_channel_t g_channel = ADC_CHANNEL_0;
bool g_tried = false, g_ready = false;

bool open() {
  if (g_tried) return g_ready;
  g_tried = true;
  adc_unit_t unit = ADC_UNIT_1;
  if (adc_oneshot_io_to_channel(SOLAR_PIN_BATTERY_ADC, &unit, &g_channel) != ESP_OK) return false;
  const adc_oneshot_unit_init_cfg_t init{.unit_id = unit, .clk_src = static_cast<adc_oneshot_clk_src_t>(0), .ulp_mode = ADC_ULP_MODE_DISABLE};
  if (adc_oneshot_new_unit(&init, &g_unit) != ESP_OK) return false;
  const adc_oneshot_chan_cfg_t channel{.atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT};
  if (adc_oneshot_config_channel(g_unit, g_channel, &channel) != ESP_OK) return false;
#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
  const adc_cali_curve_fitting_config_t cali{.unit_id = unit, .chan = g_channel, .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT};
  if (adc_cali_create_scheme_curve_fitting(&cali, &g_calibration) != ESP_OK) g_calibration = nullptr;
#endif
  if (g_calibration == nullptr) ESP_LOGW(TAG, "no calibration of the converter in this chip: the voltage is rough");
  g_ready = true;
  return true;
}

// The millivolts at the pin, the mean of a few readings; -1 when it cannot be read.
int pin_mv() {
  long sum = 0;
  for (int i = 0; i < kSamples; ++i) {
    int raw = 0;
    if (adc_oneshot_read(g_unit, g_channel, &raw) != ESP_OK) return -1;
    sum += raw;
  }
  const int raw = static_cast<int>(sum / kSamples);
  int millivolts = 0;
  if (g_calibration != nullptr && adc_cali_raw_to_voltage(g_calibration, raw, &millivolts) == ESP_OK) return millivolts;
  return raw * 3100 / 4095;
}

}  // namespace

void sample(const PanelConfig& config) {
  battery::State next;
  if (config.battery_on && open()) {
    battery::Curve curve;
    if (!battery::read_curve(config.battery_curve, curve)) battery::read_curve(battery::kDefaultCurve, curve);
    const int at_pin = pin_mv();
    if (at_pin >= 0) next = g_gauge.read(battery::battery_mv(at_pin, config.battery_calibration), curve, config.battery_low);
  } else {
    g_gauge = battery::Gauge{};
  }
  std::lock_guard<std::mutex> guard(g_lock);
  g_state = next;
}

battery::State state() {
  std::lock_guard<std::mutex> guard(g_lock);
  return g_state;
}

}  // namespace armor::solarhmi::batt
