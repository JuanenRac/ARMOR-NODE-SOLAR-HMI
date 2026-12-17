# ARMOR-NODE-SOLAR-HMI: Wi-Fi through the ESP32-C6 of the board. Only the Wi-Fi build takes this folder (variants/wifi, tools/build_firmware.sh). NOT VERIFIED ON A BOARD.
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
# The screen carries no image of the ESP32-C6: a newer one is read from the microSD card (main/radio_ota.cpp) after the signature of its card is proved (core/radio_update.hpp).
idf_component_register(SRCS "solar_wifi.c" "sdmmc_share.c"
                       INCLUDE_DIRS "include"
                       REQUIRES esp_wifi esp_netif esp_event esp_timer sdmmc)
# the restart esp_hosted makes when its link fails goes through solar_wifi.c, which notes it first
target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=eh_host_port_restart_host")
# the transfers of the link and the sectors of the microSD card take the one lock of the shared SDMMC controller (sdmmc_share.c)
target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=eh_host_port_sdio_card_init" "-Wl,--wrap=eh_host_port_sdio_read_reg" "-Wl,--wrap=eh_host_port_sdio_write_reg"
                      "-Wl,--wrap=eh_host_port_sdio_read_block" "-Wl,--wrap=eh_host_port_sdio_write_block" "-Wl,--wrap=sdmmc_read_sectors" "-Wl,--wrap=sdmmc_write_sectors")
