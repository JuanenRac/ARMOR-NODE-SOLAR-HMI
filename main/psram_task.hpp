// ARMOR-NODE-SOLAR-HMI - a task whose stack lives in the external RAM, which spares the internal memory the whole stack. NOT VERIFIED ON A BOARD.
//
// ONLY for a task that (tests/check_task_stacks.py lists them and checks what it can)
//   - runs for ever (it never returns and never calls vTaskDelete: its stack and control block would not be freed),
//   - never writes, erases or maps the flash, directly or through a call: no NVS, no esp_partition_*, no esp_ota_*, no store::save_* (with the flash busy the external RAM
//     cannot be read, and a task that did it from such a stack would stop the chip), and
//   - hands no buffer of its stack to DMA or to an interrupt handler.
// Without external RAM, or with it full, the task is made the usual way on an internal stack and the log says so.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <atomic>
#include <cstdint>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

namespace armor::solarhmi::psram {

inline std::atomic<unsigned> g_stacks{0};
inline std::atomic<std::uint32_t> g_stack_bytes{0};

// False only when the task could not be made at all.
inline bool start_task(TaskFunction_t function, const char* name, std::uint32_t stack_bytes, void* argument, UBaseType_t priority) {
#if CONFIG_SPIRAM && CONFIG_FREERTOS_TASK_CREATE_ALLOW_EXT_MEM
  // the control block stays in the internal memory (the kernel requires it); the stack, 16-byte aligned, is the part that moves
  auto* stack = static_cast<StackType_t*>(heap_caps_aligned_alloc(16, stack_bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  auto* block = static_cast<StaticTask_t*>(heap_caps_malloc(sizeof(StaticTask_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
  if (stack != nullptr && block != nullptr && xTaskCreateStatic(function, name, stack_bytes, argument, priority, stack, block) != nullptr) {
    g_stacks.fetch_add(1);
    g_stack_bytes.fetch_add(stack_bytes);
    ESP_LOGI("solar-psram", "task \"%s\": its %u-byte stack is in the external RAM", name, static_cast<unsigned>(stack_bytes));
    return true;
  }
  heap_caps_free(stack);
  heap_caps_free(block);
#endif
  ESP_LOGW("solar-psram", "task \"%s\": its %u-byte stack is in the internal memory (no external RAM for it)", name, static_cast<unsigned>(stack_bytes));
  return xTaskCreate(function, name, stack_bytes, argument, priority, nullptr) == pdPASS;
}

inline unsigned stacks_in_psram() { return g_stacks.load(); }
inline std::uint32_t stack_bytes_in_psram() { return g_stack_bytes.load(); }

}  // namespace armor::solarhmi::psram
