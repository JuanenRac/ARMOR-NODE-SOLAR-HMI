# Firmware of the radio chip (ESP32-C6)

The ESP32-P4 of the Guition JC1060P470C has no radio: its Wi-Fi is the ESP32-C6 of the board, reached over SDIO with Espressif's `esp_hosted`. Both ends must run the same major version of that library. This folder is the ESP-IDF project of the C6 side, with the same `esp_hosted` (3.1.0) as the Wi-Fi build of the screen (`../idf_component.yml`).

Not verified on a board.

## The link

The settings of `sdkconfig.defaults` follow the Wi-Fi build of the screen: SDIO with 4 data lines at high speed (the screen clocks it at 40 MHz on slot 1 of its SDMMC controller), the pins of the C6 side fixed by the chip (CLK 19, CMD 18, D0-D3 20-23), the C6 reset by the screen through its EN pin (GPIO 54 of the P4), Wi-Fi only (no Bluetooth). The image is built for size and reproducibly, so the same sources and the same ESP-IDF give the same bytes.

## Building it

With ESP-IDF 5.5 for the esp32c6:

```
idf.py set-target esp32c6
idf.py build
python ../../tools/pin_radio_image.py build/armor_solar_radio_c6.bin
```

The last line writes the size, SHA-256 and version of the image to `core/radio_image.hpp`; the screen built after it sends that image and no other (`core/radio_update.hpp`). `--check` only compares.

## Updating the C6 from the screen

1. Copy `build/armor_solar_radio_c6.bin` to the root of the microSD card under the name `radio-c6-3.1.0.bin`.
2. On the screen: Settings, System, Firmware slots, Maintenance (with the PIN), then "Update the ESP32-C6" and a second touch. In the web pages: Update, the card "Update the ESP32-C6", the word RADIO and the password of the account.
3. The screen reads the file, checks its size, its SHA-256 and that it is an image for the ESP32-C6 with that version, and only then sends it over the link. The C6 writes it to the slot it does not run and checks it; the screen then restarts, which resets the C6 into the new firmware.

A cut before the end leaves the C6 with the firmware it had. The update never starts by itself. `partitions.csv` is only for a C6 written by cable through the connector of its serial port; an update from the screen keeps the table the C6 already has.
