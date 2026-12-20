#!/usr/bin/env python3
# ARMOR-NODE-SOLAR-HMI - where the stack of every task is, and the settings that keep the internal memory free. Reads the sources (nothing is built):
#   - every task the firmware creates is in TASKS below, in the memory said there (a new task is a decision, not an accident);
#   - a task with its stack in the external RAM is in a file that never touches the flash;
#   - the settings that send the big allocations to the external RAM are still set.
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PSRAM, INTERNAL = "external", "internal"
# name: (file, memory, why)
TASKS = {
    "solar-link": ("main/link.cpp", PSRAM, "reads the server for ever; no flash"),
    "update-look": ("main/update_check.cpp", PSRAM, "asks GitHub for ever; no flash"),
    "update-install": ("main/update_check.cpp", INTERNAL, "writes the flash"),
    "restart-guard": ("main/ota.cpp", INTERNAL, "runs while the chip restarts"),
    "server-fw": ("main/server_firmware.cpp", INTERNAL, "asks the server over TLS and writes the flash, then restarts or ends itself"),
    "wifi-watch": ("main/wifi_watch.cpp", INTERNAL, "drives the radio, which may reach the flash"),
    "wifi-stats": ("main/wifi_stats.cpp", INTERNAL, "asks the radio for the signal, the channel and the cuts every few seconds, so that the drawing task never waits for it"),
    "sound": ("main/audio.cpp", INTERNAL, "plays the beeps and reads a spoken message from the card by DMA; reads the microphone only while its test is shown"),
    "slot-copy": ("main/ota.cpp", INTERNAL, "writes the flash"),
    "solar-console": ("main/serial_console.cpp", INTERNAL, "a command saves settings to flash"),
    "gw-rescue": ("main/gateway_rescue.cpp", INTERNAL, "sets up the radio, which may reach the flash"),
    "wifi-scan": ("main/app_main.cpp", INTERNAL, "ends itself and sets up the radio"),
    "fw-read": ("main/fw_files.cpp", INTERNAL, "reads the card by DMA once and ends itself"),
    "sd-install": ("main/sd_tools.cpp", INTERNAL, "reads an image of the screen from the card by DMA and writes the flash once, then restarts or ends itself"),
    "sd-remove": ("main/sd_tools.cpp", INTERNAL, "deletes files of the card for the screen: it takes the lock of the card and ends itself"),
    "radio-update": ("main/radio_ota.cpp", INTERNAL, "reads the image of the radio chip from the card by DMA once, sends it over the link, then restarts or ends itself"),
    "radio-guard": ("main/radio_ota.cpp", INTERNAL, "runs while the chip restarts after the update of the radio chip"),
    "radio-look": ("main/radio_ota.cpp", INTERNAL, "reads the small card of the update of the radio chip from the microSD card once, takes the lock of the card and ends itself"),
    "radio-watch": ("main/radio_ota.cpp", INTERNAL, "asks the radio chip its version now and then; it waits on the link"),
    "sd-export": ("main/app_main.cpp", INTERNAL, "writes the export to the card by DMA once and ends itself; the rounds of the passphrase run at a low priority"),
    "sd-import": ("main/app_main.cpp", INTERNAL, "reads a settings file from the card by DMA once and ends itself; the rounds of a passphrase run at the lowest priority"),
    "sdcard": ("main/sd_card.cpp", INTERNAL, "the card is read and written by DMA, and the task runs even when the external RAM is busy"),
    "camera-scan": ("main/camera.cpp", INTERNAL, "only while the scan view is open: it drives the camera receiver (DMA, cache sync) and ends itself, giving every buffer back"),
}
FLASH = re.compile(r"\b(nvs_|esp_partition_|esp_ota_|store::)")
WANTED = {
    "sdkconfig.defaults": ["CONFIG_FREERTOS_TASK_CREATE_ALLOW_EXT_MEM=y", "CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL=128", "CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP=y",
                           "CONFIG_MBEDTLS_CUSTOM_MEM_ALLOC=y", "CONFIG_LV_USE_CUSTOM_MALLOC=y"],
    "main/board.c": [".flags = {.buff_spiram = true}"],
    "main/app_main.cpp": ["web::install_tls_memory()"],
}
CREATE = re.compile(r"\b(xTaskCreate\w*|psram::start_task)\s*\(")
NAME = re.compile(r'"([a-z][a-z0-9-]*)"')


def main() -> int:
    failures: list[str] = []
    found: dict[str, tuple[str, str]] = {}
    for path in sorted((ROOT / "main").glob("*.cpp")) + sorted((ROOT / "solar_wifi").glob("*.c")):
        text = re.sub(r"//[^\n]*", "", path.read_text(encoding="utf-8"))
        file = path.relative_to(ROOT).as_posix()
        for call in CREATE.finditer(text):
            name = NAME.search(text, call.end())   # the first quoted name after the call (a task written in place comes before its name)
            if name is None:
                failures.append(f"{file}: a task with no name")
                continue
            found[name.group(1)] = (file, PSRAM if call.group(1) == "psram::start_task" else INTERNAL)
        if any(memory == PSRAM and where == file for where, memory, _ in TASKS.values()) and FLASH.search(text):
            failures.append(f"{file}: has a task in the external RAM and touches the flash ({FLASH.search(text).group(1)})")
    for name, (file, memory) in found.items():
        if name not in TASKS:
            failures.append(f"{file}: task {name} is not in the table of this check")
        elif TASKS[name][:2] != (file, memory):
            failures.append(f"task {name}: found in {file} ({memory}), the table says {TASKS[name][0]} ({TASKS[name][1]})")
    failures += [f"task {name} of the table is not created any more" for name in TASKS if name not in found]
    for file, lines in WANTED.items():
        text = (ROOT / file).read_text(encoding="utf-8")
        failures += [f"{file}: missing {line}" for line in lines if line not in text]
    for failure in failures:
        print(f"FAIL {failure}")
    print(f"TASK_STACKS={'FAIL' if failures else 'PASS'} {len(found)} tasks, {sum(1 for _, m in found.values() if m == PSRAM)} in the external RAM")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
