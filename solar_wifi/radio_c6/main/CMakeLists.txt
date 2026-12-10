# ARMOR-NODE-SOLAR-HMI radio firmware: the start of the ESP32-C6; esp_hosted does the rest. NOT VERIFIED ON A BOARD.
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
idf_component_register(SRCS "radio_main.c"
                       INCLUDE_DIRS "."
                       REQUIRES esp_hosted
                       PRIV_REQUIRES nvs_flash esp_event)
