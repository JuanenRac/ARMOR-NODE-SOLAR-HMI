// ARMOR-NODE-SOLAR-HMI - the core dump partition at start (see crash_report.hpp). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#include "crash_report.hpp"

#include <cstdint>

#include "crash_store.hpp"
#include "esp_core_dump.h"
#include "esp_log.h"
#include "esp_partition.h"
#include "sdkconfig.h"

namespace armor::solarhmi::crash {

void report_at_start() {
  constexpr const char* TAG = "solar-crash";
  const esp_partition_t* part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_COREDUMP, nullptr);
  if (part == nullptr) return;
  std::uint32_t first = 0;
  if (esp_partition_read(part, 0, &first, sizeof first) != ESP_OK) return;
  const bool checks_out = first != 0xFFFFFFFFu && first != 0 && first <= part->size && esp_core_dump_image_check() == ESP_OK;
  switch (found(first, part->size, checks_out)) {
    case Found::kNothing:
      ESP_LOGI(TAG, "no core dump is kept");
      break;
    case Found::kDump: {
      char reason[200] = {0};
#if CONFIG_ESP_COREDUMP_ENABLE_TO_FLASH && CONFIG_ESP_COREDUMP_DATA_FORMAT_ELF
      if (esp_core_dump_get_panic_reason(reason, sizeof reason) != ESP_OK) reason[0] = '\0';
#endif
      ESP_LOGW(TAG, "a core dump of a crash is kept (%u bytes at 0x%x)%s%s", static_cast<unsigned>(first), static_cast<unsigned>(part->address), reason[0] != '\0' ? ": " : "", reason);
      break;
    }
    case Found::kRubbish: {
      const esp_err_t erased = esp_partition_erase_range(part, 0, part->size);
      ESP_LOGW(TAG, "the core dump partition held other data (it starts with 0x%08x): erased (%s), so that the next crash can be read", static_cast<unsigned>(first), esp_err_to_name(erased));
      break;
    }
  }
}

}  // namespace armor::solarhmi::crash
