# ARMOR-NODE-SOLAR-HMI: Wi-Fi through the ESP32-C6 of the board. Only the Wi-Fi build takes this folder (variants/wifi, tools/build_firmware.sh). NOT VERIFIED ON A BOARD.
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
# The image of the ESP32-C6 that the screen may send (main/radio_ota.cpp) travels inside this build: radio_c6/prebuilt holds the one named by core/radio_image.hpp, and its size and
# SHA-256 must be the ones written there (tools/pin_radio_image.py), or the configuration stops. It is embedded under a fixed name, so the symbols do not change with the version.
set(SOLAR_RADIO_IMAGE_SYMBOL "${CMAKE_CURRENT_BINARY_DIR}/radio_c6_image.bin")
if(NOT CMAKE_BUILD_EARLY_EXPANSION)
  file(READ "${CMAKE_CURRENT_LIST_DIR}/../core/radio_image.hpp" SOLAR_RADIO_PIN)
  if(NOT SOLAR_RADIO_PIN MATCHES "kImage\\{\"([0-9.]+)\", ([0-9]+)u, \"([0-9a-f]+)\", \"([^\"]+)\"\\}")
    message(FATAL_ERROR "core/radio_image.hpp does not name an image of the ESP32-C6 (tools/pin_radio_image.py)")
  endif()
  set(SOLAR_RADIO_SIZE "${CMAKE_MATCH_2}")
  set(SOLAR_RADIO_SHA "${CMAKE_MATCH_3}")
  set(SOLAR_RADIO_FILE "${CMAKE_CURRENT_LIST_DIR}/radio_c6/prebuilt/${CMAKE_MATCH_4}")
  if(NOT EXISTS "${SOLAR_RADIO_FILE}")
    message(FATAL_ERROR "the image of the ESP32-C6 ${SOLAR_RADIO_FILE} is missing (tools/pin_radio_image.py)")
  endif()
  file(SIZE "${SOLAR_RADIO_FILE}" SOLAR_RADIO_FOUND_SIZE)
  file(SHA256 "${SOLAR_RADIO_FILE}" SOLAR_RADIO_FOUND_SHA)
  if(NOT SOLAR_RADIO_FOUND_SIZE STREQUAL SOLAR_RADIO_SIZE OR NOT SOLAR_RADIO_FOUND_SHA STREQUAL SOLAR_RADIO_SHA)
    message(FATAL_ERROR "the image of the ESP32-C6 ${SOLAR_RADIO_FILE} is not the one core/radio_image.hpp names (tools/pin_radio_image.py)")
  endif()
  configure_file("${SOLAR_RADIO_FILE}" "${SOLAR_RADIO_IMAGE_SYMBOL}" COPYONLY)
endif()
idf_component_register(SRCS "solar_wifi.c" "sdmmc_share.c"
                       INCLUDE_DIRS "include"
                       REQUIRES esp_wifi esp_netif esp_event sdmmc
                       EMBED_FILES "${SOLAR_RADIO_IMAGE_SYMBOL}")
if(NOT CMAKE_BUILD_EARLY_EXPANSION)
  set_property(DIRECTORY "${COMPONENT_DIR}" APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/../core/radio_image.hpp" "${SOLAR_RADIO_FILE}")
endif()
# the restart esp_hosted makes when its link fails goes through solar_wifi.c, which notes it first
target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=eh_host_port_restart_host")
# the transfers of the link and the sectors of the microSD card take the one lock of the shared SDMMC controller (sdmmc_share.c)
target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=eh_host_port_sdio_card_init" "-Wl,--wrap=eh_host_port_sdio_read_reg" "-Wl,--wrap=eh_host_port_sdio_write_reg"
                      "-Wl,--wrap=eh_host_port_sdio_read_block" "-Wl,--wrap=eh_host_port_sdio_write_block" "-Wl,--wrap=sdmmc_read_sectors" "-Wl,--wrap=sdmmc_write_sectors")
