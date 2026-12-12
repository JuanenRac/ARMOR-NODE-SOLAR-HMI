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
```

The image is `build/armor_solar_radio_c6.bin`. The screen does not carry it: it is put on a microSD card with a card that the maintainer signs.

1. `python ../../tools/make_radio_card.py manifest build/armor_solar_radio_c6.bin` prints the manifest of the image (project, board, version and SHA-256).
2. The maintainer signs that text with the private key of the A.R.M.O.R. firmware releases, outside this repository (the key never goes through this tool), and keeps the 128 hexadecimal digits in a file.
3. `python ../../tools/make_radio_card.py card build/armor_solar_radio_c6.bin <signature-file> <folder>` writes `radio-c6-<version>.bin` and `radio-c6.json` into `<folder>`; that folder is copied to `/armor-radio` on the card.

## Updating the C6 from the screen

1. Put `/armor-radio` on the microSD card, switch the card on in Settings, microSD, and put it in the board (the Wi-Fi build only).
2. On the screen: Settings, Updates, the radio chip: "Look on the card" says what it found (a signed update, or why nothing is offered), and "Update the ESP32-C6" appears only for a signed update whose version is newer than the one the C6 runs, with a second touch (with the PIN). In the web pages: Update, the card "Update the ESP32-C6", the word RADIO and the password of the account.
3. The screen verifies the signature of the card with the key of the releases, checks the size of the image, its SHA-256 and that it is an image for the ESP32-C6 with the version the card names, and only then sends it over the link. The C6 writes it to the slot it does not run and checks it; the screen then restarts, which resets the C6 into the new firmware.

A cut before the end leaves the C6 with the firmware it had. The update never starts by itself and is never offered for an equal or an older version. `partitions.csv` is only for a C6 written by cable through the connector of its serial port; an update from the screen keeps the table the C6 already has.
