# Notices

ARMOR-NODE-SOLAR-HMI is GPL-3.0-or-later (see `../LICENSE`).

## The image with Wi-Fi (`...-wifi`)

The ESP32-P4 has no radio. The image built with Wi-Fi reaches the ESP32-C6 of the board through two components of Espressif Systems, taken from the ESP Component Registry at build time:

- `espressif/esp_hosted` - Copyright (c) Espressif Systems (Shanghai) CO LTD - Apache License, Version 2.0
- `espressif/esp_wifi_remote` - Copyright (c) Espressif Systems (Shanghai) CO LTD - Apache License, Version 2.0

The Apache License, Version 2.0 is at <https://www.apache.org/licenses/LICENSE-2.0>. These components are distributed on an "AS IS" basis, without warranties or conditions of any kind.
They are not part of the other images.

## The firmware of the ESP32-C6 (`radio_c6`)

The image of the radio chip built from `radio_c6` is made of the coprocessor side of `espressif/esp_hosted` (Apache License, Version 2.0, as above) and of ESP-IDF (Copyright (c) Espressif Systems (Shanghai) CO LTD, Apache License, Version 2.0), with a start of its own under GPL-3.0-or-later. An image built from the sources of this repository, which a maintainer puts on a microSD card with a signed card for the screen to send, is under the same licences; the screen itself no longer carries it.
