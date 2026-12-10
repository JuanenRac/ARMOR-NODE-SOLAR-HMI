# ARMOR-NODE-SOLAR-HMI: the firmware of the ESP32-C6 of the board (the radio), an ESP-IDF project of its own for the esp32c6. The screen talks to it over SDIO with esp_hosted; this
# image carries the same version of esp_hosted as the screen, so that both ends speak the same protocol. NOT VERIFIED ON A BOARD.
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
cmake_minimum_required(VERSION 3.16)
# the version inside the image is the one of esp_hosted: the screen reads it before it sends the image (core/radio_update.hpp)
set(PROJECT_VER "3.1.0")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(armor_solar_radio_c6)
