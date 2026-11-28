# Notices

ARMOR-NODE-SOLAR-HMI is GPL-3.0-or-later (see `../LICENSE`).

## The image with Wi-Fi (`...-wifi`)

The ESP32-P4 has no radio. The image built with Wi-Fi reaches the ESP32-C6 of the board through two components of Espressif Systems, taken from the ESP Component Registry at build time:

- `espressif/esp_hosted` - Copyright (c) Espressif Systems (Shanghai) CO LTD - Apache License, Version 2.0
- `espressif/esp_wifi_remote` - Copyright (c) Espressif Systems (Shanghai) CO LTD - Apache License, Version 2.0

The Apache License, Version 2.0 is at <https://www.apache.org/licenses/LICENSE-2.0>. These components are distributed on an "AS IS" basis, without warranties or conditions of any kind.
They are not part of the other images.
