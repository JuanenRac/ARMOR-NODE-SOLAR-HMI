# Changelog

All notable changes to this project are documented here.

## [Unreleased]

- **A list stays where the person scrolled it:** with many ports and batteries the page used to jump back to the top at every new reading; it is now drawn again in the same place, and not at all while a finger is on the glass or the list is still sliding.
- **The cells page paints the whole bar of the highest cell (orange) and of the lowest (blue)** and names them, and says how many cells the BMS of the battery is balancing now (the contract gives the count, not which ones); a battery that does not report it (every Pylontech) says so instead of leaving the line out.
- **The batteries page is one card per battery, like the phone app:** the state of charge as a big figure and a bar, then the voltage, current, power, hottest temperature, range of the cells and their spread, the capacity (and the full one), the stored energy, the health the stack says of itself and the number of modules, with the protection or alarm said under them; below, one card per module (a touch opens its cells).
- **The solar pages look like the phone app:** cards with an outline, round icon badges (the battery symbol follows the charge, a sun for the panels, a house for the consumption), a bar for the state of charge, one card per device on the summary (a touch opens its page) and a bottom bar with an icon on each tab.

- **Search for Wi-Fi networks on the screen:** the setup page has a button that looks for the networks around (2.4 GHz, the only band of the ESP32-C6), lists them with their strength and whether they ask for a password, and a touch chooses one and opens the keyboard for its password. The radio is started only for the search and does not fight with a connection in progress.
- **A start-up picture:** three turning rings round the initial of the family, the name A.R.M.O.R. and the type of node, with the version; it fades by itself after three seconds or at a touch. In the eight languages.
- **The picture goes dark after a time without a touch:** five minutes by default, set in seconds in the setup page (`screen.off`, 0 never, a day at most). The first touch only wakes the screen; nothing underneath is pressed by mistake.
- **The screen starts on the summary,** not on the board check (which stays one touch away in the settings page), and the board check speaks the language chosen in the setup page; it was always English.
- **A PIN can be set on the glass** (a PIN row in the setup page, digits only): a screen with a server set up and no PIN used to lock its setup with no way to open it but the serial console. The person who sets the PIN stays in the session, so that the setup in progress goes on.
- **The address of the cable and of the radio can be fixed:** a page of the setup (Network addresses) holds, for Ethernet and for Wi-Fi apart, DHCP or the address, subnet mask, gateway and DNS server typed by hand (`eth.dhcp`, `eth.ip`, `eth.mask`, `eth.gw`, `eth.dns` and the same with `wifi.`; also in the serial console). A fixed address is used only when it is good as a whole (well-formed, a mask of ones then zeros, the gateway inside the subnet, not the network or the broadcast address); otherwise the interface asks DHCP. Applied at start, so a restart follows a change.
- **The colour bars of the display interface at start are off by default:** on one start they stayed on the whole glass instead of the screen. The bars (`CONFIG_SOLAR_LCD_TEST_BARS_MS`) are for the first day of a new board and the board check page of the settings has its own; a build that asks for them now logs an error when they cannot be switched off. The pattern of the interface survives a restart of the chip, so every start now switches it off first; without that a start without the bars kept showing, faint and flickering behind the screen, the bars of an earlier start.
- **The display bus and the backlight are set like the maker's program for the chip revision 3:** the reference clock of the bus is named (it was a bare 0 that left the choice to the driver) and the backlight PWM runs at 20 kHz instead of 5 kHz. The screen showed, faint and flickering behind the picture, the colour bars of an earlier start; the maker's own firmware on the same board does not.
- **The time is shown in the header, and the time zone is chosen in the setup:** a "System and time" page of the setup holds the time zone (a grid of 27 common zones, the one in use marked; it takes effect at once, summer time included), the time server (NTP, `pool.ntp.org` by default) and, moved from the setup page, the screen-off time and the look for updates. The clock is set over the network by whichever interface has an address; until then the header reads `--:--`. Console: `set time.zone Europe/Madrid`, `set time.ntp HOST`.
- **An eye on the keyboard of the secret fields** shows what is being typed and hides it again.
- **An About page** (Settings): the family, who made it, the licences of the third-party software and the facts that tell what image this is: version, build date, ESP-IDF, hash of the program, the fingerprint of the key its updates must be signed with, board, chip, memory, MAC address and time running. In the eight languages.

- **An image with Wi-Fi for the chip revision 3.x (`rev3-newpanel-wifi`):** the Wi-Fi image existed only for the revision 1.x, so a screen with a revision 3.x chip could not join Wi-Fi. The build matrix, the release tool and the board name of the updates now cover it. Off by default; the radio is still to be tried on a board.

- **The new panel (V2) gets its own start-up table:** the screen stayed dark with the new panel because the controller was started with the default table of the component, which is the one of the old panel. The table of the new panel (register values of the maker's example, Apache License 2.0, derived from the driver of Espressif; see `main/panel_init_new.h`) is now sent when the old-panel option is off. Waiting for the first check on a board.

## [0.0.4] - Keyboard setup and Wi-Fi update images, not tested on a board

- **Setup with a keyboard on the screen:** server, account, certificate fingerprint, Wi-Fi, language and the reading switches, from the settings page. Open while the screen is new (no PIN, no server set up when it started) and, after that, only with the PIN; secrets are never shown. Everything stays off until switched on. Drawn by the simulator; not tried on a board.
- **An image with Wi-Fi is a board of its own for updates** (`...-wifi`), so a screen on Wi-Fi never takes an image without it.
- **The files of a release are prepared by `tools/release_screen.py`** (application image, `.sha256`, `.sig2`, complete image, notices), signed only on the release computer. Nothing signed has been published yet.
- **Notices for the Wi-Fi image** (`solar_wifi/NOTICE.md`): esp_hosted and esp_wifi_remote, Apache License 2.0.
- The default port of the server in the screen settings is 18080, the port the server listens on (it was 8080).

## [0.0.3] - Setup, reading link, Wi-Fi, signed updates and equipment figures, never run on a board

- **What the equipment counts is drawn:** the inverter page says the energy of the panels and of the load that the inverter counts (today and in all), and the cells page the health the stack says of itself, only when said.
- **Setting the screen up from the serial console:** server, account, language, Wi-Fi and switches (`help` lists them); secrets are never written back and everything starts off. The settings and the PIN are kept in flash, with passwords and the PIN record sealed with a key of the same chip (it does not protect against somebody who holds the board). Never run on a board.
- **The PIN pad works on the firmware:** a PIN set from the console (`pin set`), its count of wrong tries written before the answer is shown. No operation on a battery is sent.
- **Sign-in and reading link in the firmware:** with `set link on`, the screen signs in with the panel account and reads the solar equipment every five seconds; a refused sign-in is tried again after a wait that doubles up to fifteen minutes. Compiles; never run against a server from a board.
- **Wi-Fi through the ESP32-C6, in an image of its own (`rev1-newpanel-wifi`):** the cable keeps the default route while it has an address. Off by default; compiles; never tried with the radio.
- **Signed updates over the network:** with `set update on`, `update URL` on the console installs an image only when its published hash and the signature of its manifest (project, board, version, hash) are right and it is newer; an image that does not confirm itself within a minute is rolled back. No signed image of this screen is published yet.
- **The maker and the states of the batteries are drawn:** the module cards, the cells page and the inverters say who made the equipment (saying when it was deduced), and what a battery says of itself comes in three levels: a notice, a protection or alarm, and a fault of its electronics (SysError or cells it does not read), red and still. Cells that are not read are drawn as `--` and no longer count as the lowest of the pack; figures the node left out are listed. Drawn by the simulator only.
- **A reading link to the server, tried on a computer (`core/server_link.hpp`):** the list of `GET /api/v1/panel/solar` and then each battery, one at a time; a cut keeps the last reading until it grows old, a refusal says whether to sign in or to turn `panel.solar` on, and a battery whose own answer fails is shown as old and without modules. The firmware does not use it yet.
- **A simulated fault of a battery's electronics:** a sixth scenario with cells that are not read, the battery's own words and a figure left out.

## [0.0.2] - First release, never run on a board

- **The shared tools read the output of processes as UTF-8:** `tools/status_lights.py`, `tools/sync_manifests.py` and `tools/universal_readme_check.py` are the current copies; on Windows a character outside the code page no longer breaks a check.
- **The screens, 1024 x 600 (`main/ui.cpp`):** summary, the batteries of a stack, the cells of a battery, inverters, alarms, settings, the PIN pad, the question before an operation and the mark for old data, in eight languages. A workflow draws them on a computer (`simulator/screens/`). No server feeds them yet.
- **A board check screen (`main/diag_ui.cpp`):** the chip and its revision, the memory, the panel timing, the touch controller, what answers on the I2C bus, the cable network, colour bars in a known order and a mark in each corner.
- **A firmware that compiles for the ESP32-P4 (`main/`):** screen (MIPI-DSI, JD9165), backlight, GT911 touch, I2C scan and cable network (IP101), with the log on the serial port and the USB, and the doubtful pins and timings as build settings. A workflow builds three variants (chip revision 1.x and 3.x, older panel) as one file written at address 0. It has never run on a board; there is no Wi-Fi, no server link and no update yet.
- **What the screen reads of the solar equipment (`core/solar_data.hpp`):** the devices and totals as ARMOR-SERVER answers them; a value that is missing or out of the range of the contract is left out instead of being shown as a zero, and an entry that does not say it is fresh counts as old.
- **What the screen decides (`core/solar_view.hpp`):** without a fresh answer it only reads; the levels of a cell, a module and a battery; every level has an icon and a word, and only an alarm blinks, never more than twice a second.
- **The PIN of the screen (`core/pin_gate.hpp`):** stored only as a salted PBKDF2-HMAC-SHA256 hash, locked for a growing time after wrong tries (also across a restart), with a short session that ends when nobody touches the screen.
- **The check before an operation on a battery is offered (`core/write_gate.hpp`):** only a check or a reset of the counters, and closed unless the server allows it, the data is fresh, the PIN session is open and the person has confirmed. Nothing is sent: there is no order yet.
- **A simulator of an installation (`simulator/`):** one stack of four modules of fifteen cells and one inverter, in five scenarios, with readings that are checked against the message schemas of ARMOR-COMMON.

## [0.0.1] - Starting point

- The version of the manifest when the repository was created. No release has been published.
