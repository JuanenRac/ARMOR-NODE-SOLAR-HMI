// ARMOR-NODE-SOLAR-HMI - the ports of the board for the battery and inverter checker (ESP-IDF, ESP32-P4).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include "tester_port.hpp"

#include "driver/uart.h"
#include "freertos/FreeRTOS.h"
#include "esp_log.h"
#include "sdkconfig.h"

#if CONFIG_SOLAR_TESTER_CAN
#include "driver/twai.h"
#endif

namespace armor::solarhmi::tester {
namespace {

constexpr const char* TAG = "checker";
constexpr int kRxBuffer = 2048;

struct UartPins {
  uart_port_t uart;
  int tx, rx;
};

// RS485 of the board: UART1 on GPIO26 and GPIO27 (the maker's examples), the direction is automatic. RS232 and TTL exist only with the adapter board.
bool pins_of(Port port, UartPins& out) {
  switch (port) {
    case Port::kRs485:
      out = {UART_NUM_1, CONFIG_SOLAR_TESTER_RS485_TX_GPIO, CONFIG_SOLAR_TESTER_RS485_RX_GPIO};
      return true;
#if CONFIG_SOLAR_TESTER_ADAPTER
    case Port::kRs232:
      out = {UART_NUM_2, CONFIG_SOLAR_TESTER_RS232_TX_GPIO, CONFIG_SOLAR_TESTER_RS232_RX_GPIO};
      return true;
    case Port::kTtl:
      out = {UART_NUM_3, CONFIG_SOLAR_TESTER_TTL_TX_GPIO, CONFIG_SOLAR_TESTER_TTL_RX_GPIO};
      return true;
#endif
    default:
      return false;
  }
}

class BoardLine final : public Line {
 public:
  bool open(Port port, int baud) override {
    close();
#if CONFIG_SOLAR_TESTER_CAN
    if (port == Port::kCan) return open_can(baud);
#endif
    UartPins pins;
    if (!pins_of(port, pins)) return false;
    uart_config_t config = {};
    config.baud_rate = baud;
    config.data_bits = UART_DATA_8_BITS;
    config.parity = UART_PARITY_DISABLE;
    config.stop_bits = UART_STOP_BITS_1;
    config.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
    config.source_clk = UART_SCLK_DEFAULT;
    if (uart_driver_install(pins.uart, kRxBuffer, 0, 0, nullptr, 0) != ESP_OK) return false;
    if (uart_param_config(pins.uart, &config) != ESP_OK || uart_set_pin(pins.uart, pins.tx, pins.rx, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) != ESP_OK) {
      uart_driver_delete(pins.uart);
      return false;
    }
    // the RS485 of the board is half duplex: with this mode the driver does not hear what it sends
    if (port == Port::kRs485) uart_set_mode(pins.uart, UART_MODE_RS485_HALF_DUPLEX);
    uart_ = pins.uart;
    opened_ = true;
    can_ = false;
    ESP_LOGI(TAG, "port opened at %d baud on GPIO%d / GPIO%d", baud, pins.tx, pins.rx);
    return true;
  }

  void close() override {
    if (!opened_) return;
#if CONFIG_SOLAR_TESTER_CAN
    if (can_) { twai_stop(); twai_driver_uninstall(); }
#endif
    if (!can_) uart_driver_delete(uart_);
    opened_ = false;
    can_ = false;
  }

  bool write(const std::uint8_t* data, std::size_t length) override {
    if (!opened_ || can_) return false;   // CAN is never written to
    if (uart_write_bytes(uart_, data, length) < 0) return false;
    return uart_wait_tx_done(uart_, pdMS_TO_TICKS(200)) == ESP_OK;
  }

  std::size_t read(std::uint8_t* out, std::size_t max) override {
    if (!opened_ || can_) return 0;
    const int got = uart_read_bytes(uart_, out, max, 0);
    return got > 0 ? static_cast<std::size_t>(got) : 0;
  }

  void confirm_can(bool on) override { confirm_ = on; }

  bool read_can(CanFrame& frame) override {
#if CONFIG_SOLAR_TESTER_CAN
    if (!opened_ || !can_) return false;
    twai_message_t message;
    if (twai_receive(&message, 0) != ESP_OK) return false;
    frame.id = message.identifier;
    frame.extended = message.extd != 0;
    frame.remote = message.rtr != 0;
    frame.length = message.data_length_code > 8 ? 8 : message.data_length_code;
    for (int i = 0; i < 8; ++i) frame.data[i] = message.data[i];
    return true;
#else
    (void)frame;
    return false;
#endif
  }

  void flush() override {
    if (opened_ && !can_) uart_flush_input(uart_);
  }

 private:
#if CONFIG_SOLAR_TESTER_CAN
  // Listen-only mode: the controller never drives the bus, not even to acknowledge a frame. With can.ack on (off by default) it is the normal mode, only so that it acknowledges
  // the frames of a battery that is alone with the screen. In both modes the transmit queue has ZERO frames and nothing calls a transmit, so no frame is ever sent. 500 kbit/s is the only rate asked for.
  bool open_can(int kbit) {
    if (kbit != 500) return false;
    twai_general_config_t general = TWAI_GENERAL_CONFIG_DEFAULT(static_cast<gpio_num_t>(CONFIG_SOLAR_TESTER_CAN_TX_GPIO), static_cast<gpio_num_t>(CONFIG_SOLAR_TESTER_CAN_RX_GPIO), confirm_ ? TWAI_MODE_NORMAL : TWAI_MODE_LISTEN_ONLY);
    general.tx_queue_len = 0;
    general.rx_queue_len = 32;
    const twai_timing_config_t timing = TWAI_TIMING_CONFIG_500KBITS();
    const twai_filter_config_t filter = TWAI_FILTER_CONFIG_ACCEPT_ALL();
    if (twai_driver_install(&general, &timing, &filter) != ESP_OK) return false;
    if (twai_start() != ESP_OK) { twai_driver_uninstall(); return false; }
    opened_ = true;
    can_ = true;
    return true;
  }
#endif

  uart_port_t uart_ = UART_NUM_1;
  bool opened_ = false, can_ = false, confirm_ = false;
};

}  // namespace

Line& board_line() {
  static BoardLine line;
  return line;
}

}  // namespace armor::solarhmi::tester
