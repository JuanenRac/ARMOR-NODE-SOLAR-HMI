<!-- =============================================================================
ARMOR-NODE-SOLAR-HMI
Copyright (C) JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
GPL-3.0-or-later - see LICENSE
============================================================================= -->

<p align="center">
  <img src="images/ARMOR_BANNER.svg" alt="ARMOR-NODE-SOLAR-HMI banner" width="100%">
</p>

# 🔋 ARMOR-NODE-SOLAR-HMI

<p align="center">
  🇺🇸 <b>English</b> |
  <a href="README_spa.md">🇪🇸 Español</a> |
  <a href="README_fra.md">🇫🇷 Français</a> |
  <a href="README_ita.md">🇮🇹 Italiano</a> |
  <a href="README_deu.md">🇩🇪 Deutsch</a> |
  <a href="README_zho.md">🇨🇳 简体中文</a> |
  <a href="README_jpn.md">🇯🇵 日本語</a> |
  <a href="README_por.md">🇵🇹 Português</a>
</p>

### The energy screen of the house: a 7-inch touch screen that shows the battery stacks, their cells and the inverters as ARMOR-SERVER knows them

<p align="center">
  <img src="https://img.shields.io/badge/License-GPL%203.0--or--later-blue.svg" alt="GPL 3.0 or later">
  <img src="https://img.shields.io/badge/Language-C%2B%2B17-00599c.svg" alt="Language">
  <img src="https://img.shields.io/badge/Board-ESP32--P4%207%20inch-e7352c.svg" alt="Board">
  <img src="https://img.shields.io/badge/Tests-54%20host%20programs-2ea44f.svg" alt="Tests">
  <img src="https://img.shields.io/badge/Version-0.3.5-0f6cbd.svg" alt="Version">
  <img src="https://img.shields.io/badge/Maturity-functional-00E5FF.svg" alt="Maturity">
</p>

---

**Honesty check - what runs today:** The screen runs on the real board (Guition JC1060P470C, ESP32-P4 with ESP32-C6): it signs in to ARMOR-SERVER over the cable or Wi-Fi and shows the totals, the batteries and their cells and the inverters, with the settings, the clock, a PIN and an update check set up on the glass. The logic and the screens are also tested on a computer (54 host programs). **Known limits: the Wi-Fi radio is irregular, an update has not been installed on the board yet, and the one order to a battery (reset its counters, off by default) has only run against test doubles, never against a board, a server or a battery.**

---

## 📋 At a glance

| | |
|---|---|
| Version | `0.3.5` |
| Maturity | Functional |
| Role | Solar touch screen of A.R.M.O.R. (family: Clients, parent: ARMOR-SERVER) |
| Stack | C++17 core and simulator, CMake; Python checks |
| Tests | 54 host programs |
| Board | Guition JC1060P470C (ESP32-P4 with ESP32-C6, 7-inch 1024 x 600); runs on it, Wi-Fi with known limits |
| Runs on | A computer with CMake, a C++17 compiler and Python 3.11+ |
| On real hardware | It runs: the screens, the server link, the setup and the update check |
| License | GPL-3.0-or-later |

**Jump to:** [Overview](#-overview) · [Architecture](#-architecture) · [Features](#-features) · [Security](#-security--safety) · [Quick start](#-quick-start) · [Testing](#-testing) · [Structure](#-repository-structure) · [Related](#-related-projects)

## 🚦 Project status

Each line is one part of this repository and the light says how far it is today. It is written from what the repository can show (tests, builds, runs), not from what is planned.

🟢 Done and verified · 🟡 Works, with known limits · 🟠 Partly done or not verified yet · 🔴 Not done or not working

| Area | State | What it means here |
|---|---|---|
| Software | 🟡 | The screens, the server link, the setup, the clock, the PIN and the update check run on the board; Wi-Fi has known limits. |
| Tests | 🟡 | Host programs and two checks against ARMOR-COMMON; the board is tried by hand. |
| Interface | 🟡 | The screens are drawn on the panel and by a simulator on a computer; the look follows the phone app. The alarm detail, the energy page and the cell charts are drawn by the simulator and tested on a computer, not tried on a board. |
| Hardware | 🟡 | Runs on the Guition JC1060P470C (chip revision 3.2, new panel); the Wi-Fi radio is irregular. |
| Security | 🟠 | PIN and sealed settings are used on the board; signed updates are tested on a computer only; no independent review. |
| Updates | 🟠 | The daily look for a newer release and the install by a touch are written; signed images are published, but an update has not been installed on the board yet. A failed download says why (no connection, no answer, redirect refused or an HTTP status); the first update over the network on the board failed and its cause is not confirmed. |
| Integration | 🟡 | Signs in to ARMOR-SERVER from the board and reads the solar equipment, over the cable or Wi-Fi. |
| Documentation | 🟡 | README in eight languages and the design note. |

## 🎯 Overview

* Shows the energy side of an installation: totals, battery stacks, cells and inverters.
* Reads everything from the server over the network; it has no serial or battery cable.
* Becomes read-only, and says so, when the data is old.

## 🧩 Role in A.R.M.O.R.

[ARMOR-NODE-SOLAR](https://github.com/JuanenRac/ARMOR-NODE-SOLAR) reads the equipment, [ARMOR-SERVER](https://github.com/JuanenRac/ARMOR-SERVER) keeps what it says and decides every order, and this screen shows it. [ARMOR-NODE-HMI](https://github.com/JuanenRac/ARMOR-NODE-HMI) is the panel of the whole system; this one is only about energy.

## 🏛️ Architecture

<p align="center">
  <img src="images/architecture.svg" alt="ARMOR-NODE-SOLAR-HMI architecture: the simulator, the tested core and the server" width="100%">
</p>

## 🖼️ Screenshots

Captured on a test bench with made-up sample data and no real installation behind them.

<p align="center">
  <img src="images/screenshots/summary.png" alt="Summary" width="100%">
</p>

<p align="center"><em>Summary: panels, batteries and consumption joined by lines that follow the real power.</em></p>

<p align="center">
  <img src="images/screenshots/flow.png" alt="Power flow" width="100%">
</p>

<p align="center"><em>Power flow: panels, grid, inverter, house and batteries.</em></p>

<p align="center">
  <img src="images/screenshots/batteries.png" alt="Batteries" width="100%">
</p>

<p align="center"><em>Batteries: the stack and each of its batteries.</em></p>

<p align="center">
  <img src="images/screenshots/detail.png" alt="Battery detail" width="100%">
</p>

<p align="center"><em>Detail of a battery: every cell, temperatures and its warnings.</em></p>

<p align="center">
  <img src="images/screenshots/inverters.png" alt="Inverters" width="100%">
</p>

<p align="center"><em>Inverters: grid, output, panels, battery and load.</em></p>

<p align="center">
  <img src="images/screenshots/alarms.png" alt="Alarms" width="100%">
</p>

<p align="center"><em>Alarms: what needs a look, with an icon and a word.</em></p>

<p align="center">
  <img src="images/screenshots/settings.png" alt="Settings" width="100%">
</p>

<p align="center"><em>Settings: the state of the screen and six sections, each one touch away.</em></p>

<p align="center">
  <img src="images/screenshots/updates.png" alt="Updates" width="100%">
</p>

<p align="center"><em>Updates: this screen, the two firmware slots and the ESP32-C6 radio chip.</em></p>

<p align="center">
  <img src="images/screenshots/system.png" alt="System" width="100%">
</p>

<p align="center"><em>System: PIN, board check, crash report, restart, factory reset, log and About.</em></p>

<p align="center">
  <img src="images/screenshots/about.png" alt="About" width="100%">
</p>

<p align="center"><em>About: the new emblem of the family.</em></p>

## ✨ Features

* A value that is missing or impossible is not shown, never as a zero.
* Cells, modules and stacks have a level with an icon and a word; only an alarm blinks, at most twice a second.
* A PIN kept as a salted hash, with growing locks and a short session.
* A battery operation is offered only when the server allows it, the data is fresh, the PIN is open and the person confirmed.
* One order can be sent: reset the counters of a battery. Off by default and turned on only at the screen with the PIN; the server keeps every guard; port, serial number and account PIN are typed, in two steps; the screen says sent, accepted, refused, not sent or unknown, and never repeats an order.
* Who made the equipment, and what a battery says of itself in three levels: a notice, a protection and a fault of its electronics, which is red and still.
* A simulator with six scenarios, checked against the message schemas.
* Screens at 1024 x 600 in eight languages, drawn on a computer by the same code as the firmware.
* A board check screen for the first day: chip, memory, panel, touch, I2C, cable network, colour bars and corners.
* A web page for the screen (off by default): it shows the same figures and, with a second switch, configures the screen from a browser; the screen shows the address or why it does not answer.
* The two firmware slots by hand (screen, web access and console): the other one is started only when its image is proved, and a start that fails is rolled back. Tested on a computer, not on a board.
* A maintenance page behind the PIN: board figures, crash report, log with passwords hidden and factory reset. Drawn by the simulator, not tried on a board.
* The power is seen moving on the summary and on a power flow page; the setting `screen.animations` stops all movement.
* One emblem, drawn with shapes, for the start-up picture, the About page and the web access.
* Each inverter shows its grid and output voltage and frequency, each panel input (one or two) with the total and the energy of the day, whether the house is fed from the grid, the sun or the battery, and the configured output priority. Display only. Drawn by the simulator.
* A demonstration mode with made-up readings, marked DEMO on every page.
* A file manager for the microSD card on the web pages, off by default. Not tried on a board.
* Equipment firmware can be prepared from a file of the microSD card (size, SHA-256, description and checks per battery or inverter), with nothing sent to any equipment. An inverter with two panel inputs has a chart of each one. Simulator and host tests only.
* Settings in six sections (Network, Screen, Equipment, microSD, Updates, System), none more than two touches deep, with a card of the state of the screen on top. Drawn by the simulator, not tried on a board.
* The radio chip (ESP32-C6) is shown on About, on the screen and on the web access (chip, firmware, `esp_hosted` version, link, Wi-Fi), and it can be updated from the screen or the web access: a newer image is put on the microSD card with a card signed with the firmware key, nothing is offered unless the signature is right and its version is newer than the one the chip runs, and nothing is sent before its size, hash, chip and version are proved. The radio chip of the board runs `esp_hosted` 3.1.0, as About confirms; the update from the screen is tested on a computer only.
* Settings exported to the microSD card can be taken back, from the screen or from the web access: each setting is shown before and after, and everything is applied only after a second touch. Tested on a computer, not on a board.
* Battery labels from the web access: a Labels page lists the batteries the screen knows and prints sheets of 150 x 100 mm with six labels of 50 x 50 mm for a 203 dpi thermal label printer, each with a QR `ARMOR-BAT:<brand>:<serial>` that the page draws itself, with no library. Tested on a computer; not printed on a label printer yet.
* A battery found by the QR of its label: the front camera (OV02C10) is off unless a build asks for it (`SOLAR_CAMERA`, off by default); where it is asked for and answers, a Scan button opens the page of the battery whose label is shown, or says that the label is of a battery this screen does not show, or that it is not an ARMOR battery label. The camera runs only while the view is open and is turned off after 60 s. Not tried on a board.
* The line that says which cells a module balances has a row of its own below the cell figures, no longer over the lowest and highest cell.
* A second kind of battery label for the slots: a sheet of six labels of 50 x 50 mm, each with the QR `ARMOR-SLOT:<node>:<device>:<direction>` and the node, group, port and address written beside it, made by the page of labels of the web access. Tested on a computer, not printed on a label printer yet.
* The battery maintenance assistant (setting `service.local`, off by default): it leads the person step by step through taking a module away for a while or for good, replacing one or adding one; it knows each battery by its code, only warns when a voltage differs by more than 500 mV, reminds on the screen every hour and goes back to the same step after a restart. Its orders wait in a tray of up to 32 for the route `POST /api/v1/panel/solar/service` of ARMOR-SERVER, which exists now; the screen hands them over one at a time and in order, from the house or the VPN only; an order waits when there is no server, no sign-in or the option `solar.service` is off, and one the server still refuses after five minutes is let go. Handing them over is tested on a computer only. Drawn by the simulator and tested on a computer, not on a board.
* A protected route `POST /api/v1/update/push` takes a new firmware image sent from a computer: off by default (setting `web.push`), it asks for the account and its password, takes only an image signed with the key of the releases that is newer than the running one, and starts the other slot, going back if it does not start. Tested on a computer, not on a board.
* A backup Wi-Fi network; an optional public HTTPS address of the server, used only when the house one does not answer; updates of the screen from the ARMOR server or the microSD card with the same signature checks; the battery of the screen read from its voltage, beeps through the speaker and a microphone level test. Tested on a computer only, not on a board.
* A clock view, a button that looks for a newer release, the two checkers in the demonstration with made-up units, and settings saved to the microSD card (passwords only when switched on, and encrypted). The web access also draws the energy flow and shows the history charts. Tested on a computer.
* Adapter board for the checker, on the JP1 header: RS232 TX GPIO2 / RX GPIO3 (MAX3232), TTL UART TX GPIO4 / RX GPIO5, CAN TX GPIO32 / RX GPIO33 (TJA1057, 120 ohm fitted); RS485 on J4 (GPIO26 / GPIO27). CAN only listens unless the confirmation of frames is switched on; no frame is ever sent. Not tried on the board.
* The web access has a Clock view page to read from across a room: the time of the screen, the charge of the batteries, the mode of the inverter (it says bypass when the inverter does) and the power of the panels and of the house. Tested on a computer, not tried on a board or in a browser against one.
* The marks of the Summary, Batteries and Inverters pages of the web access move as they do on the screen: two dots that turn while an inverter feeds the house, a halo for a fault or a bypass, a light for each panel input that gives current, and a bar that fills while a battery charges and empties while it discharges. A mark stands still for an old reading, with `screen.animations` off and when the browser asks for less motion. Simulator and host tests only, not tried on a board.
* The web access can prepare an equipment firmware from the microSD card: a page (signed in, changes from the web on) chooses a file one folder at a time, shows its size, SHA-256 and description and what each battery or inverter says of it, and notes a line on the card. No order sends anything to a battery, an inverter, a node or the server, and nothing is noted in the demonstration. Simulator and host tests only, not tried on a board.
* Alarms told in full: each line of the Alarms page says the equipment, the battery, the cell, what is wrong with its value and the limit it passed, the node and for how long the screen has seen it, and a touch opens a detail page with one line for each of those. The levels are settings (`alarm.cell_high`, `alarm.cell_low`, `alarm.spread`, `alarm.temp_high`, `alarm.temp_low`, `alarm.soc_low`; console and settings file only) with the old values as defaults, and `alarm.forget` says how long an alarm may be away before its time starts again. Drawn by the simulator and tested on a computer, not tried on a board.
* Battery notices of the server on the Alarms page (read only, `GET /api/v1/panel/solar/notices`): a title with the server's own count and one quiet line for each (battery and module, what is wrong, new, known or silenced). A server without the route leaves them unknown and nothing is said; nothing can be acknowledged from the screen, and silencing from it is a setting of its own (below). Simulator and host tests only.
* An energy page and charts of the cells: from the power flow page, Energy opens what the server counted for the inverters over a day, a week or a month (six totals and bars in kWh, the grid import told as an estimate); the cells page of a battery opens one chart for each cell on one common scale, with its lowest, highest and latest voltage, a red mark for a cell outside the limits and a last chart for the temperature, over 1 h to 30 d. Both read the server through the same link and session and ask again every 30 s while open. Simulator and host tests only.
* Wi-Fi: a coverage icon in the header (four bars, a cross, a warning triangle or a LAN plug) that opens About; a refresh icon that reads the server again now; the setting `wifi.prefer` (`auto`, `main` or `backup`) to choose the network by hand; a steadier link (no radio sleep, a 20 MHz channel, the strongest access point of the name, growing waits after a cut and one open connection with keep-alive); and the figures of the link on About and on the web access. Host tests; the radio is still irregular on the board and these changes are not verified there.
* A failed update download says why: four reasons of the network in the eight languages (could not connect, no answer, redirect refused, an HTTP status) instead of one, a busy server (5xx) is tried again, and the log has a line for each step (`update: step N, host: ...`) that never carries the signed address. Host tests; the first update over the network on the board failed and its cause is not confirmed.
* The PIN is asked once, on the way into Settings, and stays open for 1, 5 (the default) or 60 minutes; the export to the microSD card can carry the passwords, always encrypted with a passphrase (`sd.passwords`, off by default, HTTPS needed on the web access); a setting Confirm CAN frames (off by default) lets the CAN controller acknowledge what it hears, and no frame is ever sent. Host tests, not tried on a board.
* Spoken orders (`voice.orders`, off by default): a button in the header records one order, ARMOR-SERVER has it written down (it needs `ARMOR_PANEL_VOICE=1`) and the screen acts only on an exact phrase of a closed list of ten orders in the eight languages, kept in `main/voice_config.json`. Orders show pages, read the alarms or stop the sound; none changes anything. There is no wake word: the microphone records only after the touch. Simulator and host tests only, not tried on a board.
* Repeated spoken alarms (`sound.repeat`, off by default): while an alarm for a battery or an inverter lasts it is said again as `main/voice_config.json` sets it (`speak.repeat`, 2 by default and at most 5), and the order to be quiet stops it. Spoken messages are off by default. Not tried on a board.
* Silencing a battery notice from the screen (`alerts.silence`, off by default): a button on each notice, a question and then the PIN of the panel account. The order is sent once, never over the public address, and the server applies its own switch (`ARMOR_PANEL_SILENCE=1`) and its account, origin and PIN checks; the alarm is still raised and kept. Not tried on a board.
* Charts of the whole bank (`view.bank`, off by default): the histories of the stacks merged on the screen with the rule of ARMOR-STUDIO. Not tried on a board.
* Installation page (`view.topology`, off by default): what belongs to what in the energy installation, read only, from the energy flow page. Not tried on a board.
* The RS-485 reading of the checker tells how many cells the battery has (`cell_count`, 15 or 16 alike) and makes up nothing the battery does not say (model, maker, serial number, chip). Host tests against simulated units only.
* The batteries page says how long each bank lasts (to full while charging, to empty while discharging, at the current of now, with the rule of ARMOR-STUDIO) and, when the cells are far apart, which module and cell are the lowest and the highest. Host tests only.
* An update over Wi-Fi writes at a pace: after every block the loop gives the processor to the other tasks for a pause and feeds the watchdog (`CONFIG_SOLAR_OTA_PAUSE_MS`, 20 ms by default, and `CONFIG_SOLAR_OTA_BLOCK_BYTES`, 4096 by default, both in the build configuration), the same for an image uploaded from the web page; and the last step, the bytes and the block count are kept in memory that a restart without power loss does not erase and are shown in About and in the web status after the restart. Host tests with a slow or cut transport only; not tried on a board, and the cause of the reset it answers is the most likely one from the code, not a proven one.
* The batteries page says how many sockets the server lists and how many of them answer now ("3", or "2 / 3" when one is old), as the top of the Batteries menu of ARMOR-STUDIO does. Host tests; not tried on a board.

## 🔒 Security & Safety

| Threat | Defence |
|---|---|
| Somebody guesses the PIN | Growing locks that survive a restart; a short session that ends without touches |
| Old data is acted on | Without a fresh answer the screen only reads and offers no operation |
| The flash is read | A short PIN does not resist this: the board will have to encrypt its flash; the server still decides every order |

## 🚀 Quick start

**Requirements:** CMake 3.16+, a C++17 compiler and Python 3.11+.

```powershell
python tools/armor_project_tool.py build-test .  # the host tests (needs CMake and a C++17 compiler)
build/host/solar_sim cell-high                   # one answer of the simulator
```

## 🧪 Testing

```powershell
python tools/armor_project_tool.py build-test .
python -I tools/armor_ci_validate.py
```

| File | What it covers |
|---|---|
| `test_solar_data.cpp` | what is read and what is left out |
| `test_solar_view.cpp` | old data, levels, blinking |
| `test_pin_gate.cpp` | PIN hash, locks, session |
| `test_write_gate.cpp` | every reason that stops an operation |
| `test_battery_order.cpp` | the order to a battery: two steps, refusals, silences, nothing sent twice |
| `test_plant.cpp` | the six scenarios |
| `test_screen_text.cpp` | every word in the eight languages |
| `test_server_link.cpp` | the reading of the server: cuts, refusals |
| `test_panel.cpp` | settings, serial console, session, update check |
| `test_screen_model.cpp` | the alarms listed, numbers, board pins |
| `test_slot_trust.cpp` | which firmware slot may be started |
| `test_flow_model.cpp` | which way the power is shown to move |
| `test_battery_code.cpp` | the code of a battery label, written and read |
| `test_scan_model.cpp` | what the scan view says for each code read |
| `test_radio_update.cpp` | the radio chip warning, the signed card of the update on the microSD card, the offer, the proof of its image and every step of the update |
| `test_order_log.cpp` | the history of the orders sent to the server, the orders that end into it and the figures of the PIN session from the settings file |
| `test_config_import.cpp` | importing the settings exported to the card, setting by setting |
| `test_labels.js` | the label page: the QR it draws and the sheet |
| `test_service_session.cpp` | the phases, questions and answers of the battery maintenance assistant |
| `test_remote_and_backup.cpp` | the backup Wi-Fi network, the public address and its password, the firmware asked from the server |
| `test_board_extras.cpp` | the battery of the screen, its sounds and the microphone level |
| `test_push_gate.cpp` | every reason that refuses a pushed firmware image |
| `check_font_glyphs.py` | the fonts hold every character |
| `check_simulator.py` | the simulator follows the schemas |
| `check_base_copies.py` | shared files match their source |
| `test_energy_data.cpp` | the energy page: totals, bars and gaps |
| `test_cell_history.cpp` | the history of each cell and its charts |
| `test_notices_data.cpp` | the battery notices of the server |
| `test_wifi_prefer.cpp` | the choice of the Wi-Fi network and the refresh icon |
| `test_service_delivery.cpp` | the orders of the service mode handed to the server |
| `test_screen_extras.cpp` | the spoken order, silencing a notice, the charts of the bank and the installation page |
| `test_voice_orders.cpp` | the spoken orders: grammar, match and repeats |
| `test_ota_pacing.cpp` | the pace of an update written to the flash and the breadcrumb of its last step |

## 🏗️ Build & Release

The release carries one file per variant (screen revision, panel and Wi-Fi), built in GitHub Actions, with its hash and its signature, and a complete image written at address 0 with `esptool`; the application image alone is written at 0x20000 and keeps the settings (`flash_screen.py` of the project's tools does it). **Tried on the Guition JC1060P470C with chip revision 3.2 and the new panel; the other variants are built but not tried.** The workflow `Screen pictures (simulator)` draws the screens.

## 📂 Repository Structure

<p align="center">
  <img src="images/repository-structure.svg" alt="Repository structure of ARMOR-NODE-SOLAR-HMI" width="100%">
</p>

<details>
<summary>Text version of the tree</summary>

```text
ARMOR-NODE-SOLAR-HMI/
├── core/
│   ├── solar_data.hpp       what is read of the server
│   ├── solar_view.hpp       old data, levels, blinking
│   ├── pin_gate.hpp         the PIN of the screen
│   ├── battery_order.hpp    the order to a battery
│   ├── write_gate.hpp       when a battery operation is offered
│   ├── screen_text.hpp      words in 8 languages
│   ├── screen_model.hpp     alarms and numbers
│   ├── server_link.hpp      reads the server
│   ├── history_data.hpp     history of a stack from the server
│   ├── chart_model.hpp      charts: scale, zoom, points
│   ├── web_config.hpp       changes from a browser
│   ├── panel_*.hpp          settings, console, session
│   ├── update_policy.hpp    which image installs
│   ├── slot_trust.hpp       which slot may start
│   ├── flow_model.hpp       which way the power goes
│   ├── device_facts.hpp     what a unit says of itself
│   ├── crash_store.hpp      the kept crash report
│   ├── board_p4_jc1060.h    pins of the board
│   ├── json.hpp             from the shared firmware base
│   ├── hmac_sha256.hpp      from the shared firmware base
│   ├── tester_eval.hpp      checker limits, verdict
│   └── tester_drivers.hpp   protocol readers
├── main/
│   ├── ui.cpp               the solar pages
│   ├── diag_ui.cpp          the board check
│   ├── board.c              screen, touch, network
│   ├── link.cpp             reads the server
│   ├── store.cpp            settings in flash
│   ├── serial_console.cpp   the serial console
│   ├── ota.cpp              signed updates
│   ├── web_panel.cpp        the web access
│   ├── emblem.cpp           the emblem, drawn
│   ├── motion.cpp           the movement on screen
│   ├── app_main.cpp         the start and the log
│   ├── fonts/               fonts of the screen
│   └── tester_ui.cpp        checker screen
├── components/
│   └── fatfs/               FAT with exFAT on
├── solar_wifi/
│   └── solar_wifi.c         Wi-Fi by the ESP32-C6
├── simulator/
│   ├── plant.hpp            six scenarios
│   ├── main.cpp             prints the answers
│   ├── screens/             pictures on a PC
│   └── tester_sim.hpp       simulated units
├── tests/                   host tests and contract checks
├── docs/                    design and picture sources
├── CMakeLists.txt           firmware project
├── sdkconfig.defaults       build settings
├── partitions.csv           flash layout
├── variants/                other chip or panel
├── panel/                   web pages
├── tools/                   shared checks
├── images/                  banner, pictures, screenshots
├── .github/                 workflows and forms
├── armor.project.json       manifest
├── CHANGELOG.md             changes
├── LICENSE                  GPL-3.0-or-later
├── CONTRIBUTING.md          how to contribute
├── CODE_OF_CONDUCT.md       code of conduct
├── SECURITY.md              reporting a vulnerability
└── SUPPORT.md               getting help
```

</details>

## 🗺️ Roadmap & Known limits

**Known limits today**

* **What it does**: Shows the totals, the batteries with their cells and the inverters from ARMOR-SERVER on the board, with the look of the phone app; keeps its settings in flash, joins Wi-Fi (it looks for the networks around), takes a fixed address, shows the time in the chosen zone, goes dark after a time, asks for a PIN, and looks once a day for a signed update that a person installs by a touch. A checker of batteries and inverters (read only, off until its warning is read) gives a verdict with the reasons and the faults the unit lists, over the RS485 of the board and, with an adapter board, RS232, a TTL UART and CAN; so far tested only against simulated units.
* **What it does not do**: Send any other order to a battery than resetting its counters (and that one has never run against real equipment), solve the problems of the Wi-Fi radio yet, or install an update by itself.

**Next**

* Try an update installed over the network on the board.
* Try the setup with the keyboard on the screen on the board.
* Try the order that resets the counters on the board, with a server and a battery.
* The board layer shared with ARMOR-NODE-HMI.
* Try the checker on real batteries and inverters with the adapter board.
* Try the battery label scanner with the front camera on the board.
* Print the battery labels on the label printer and measure them.
* Try the sections of the settings, the import of the settings and the update of the radio chip on the board.
* Try the firmware slots and the maintenance page on the board.
* Try on the board the battery maintenance assistant with a real group of batteries, the printed sheet of slot labels and an image pushed from a computer.
* Try on the board the alarm detail, the energy page, the cell charts, the choice of the Wi-Fi network and the refresh icon, and an update over the network again now that its failures are told.
* Try on the board the spoken orders, the repeated alarms, silencing a notice, the bank charts and the installation page.

## 🌍 Languages

README and texts exist in English, Spanish, French, Italian, German, Chinese, Japanese and European Portuguese.

## 🔗 Related Projects

**A.R.M.O.R.** (Autonomous Radar & Multimodal Observation Range) is a perimeter-security system made of independent repositories. Each one has its own version, its own tests and its own README; this is the family:

* **[ARMOR-COMMON](https://github.com/JuanenRac/ARMOR-COMMON)** - Message contracts, validators, conformance vectors and generated types
* **[ARMOR-NODE-RADAR](https://github.com/JuanenRac/ARMOR-NODE-RADAR)** - Field-node firmware for ESP32-S3 with three radars and its own web panel
* **[ARMOR-NODE-SOLAR](https://github.com/JuanenRac/ARMOR-NODE-SOLAR)** - Solar inverter and battery protocols and the messages of a gateway node
* **[ARMOR-NODE-ELECTRICAL](https://github.com/JuanenRac/ARMOR-NODE-ELECTRICAL)** - Electrical node: meters, the message of the network's readings and the rules for switching
* **[ARMOR-NODE-ALARM](https://github.com/JuanenRac/ARMOR-NODE-ALARM)** - Alarm node and panel: zones, arming, delays, siren and PIN, with the server or without it
* **[ARMOR-NODE-HMI](https://github.com/JuanenRac/ARMOR-NODE-HMI)** - Touch panel: the state of the system on a wall screen, arming and acknowledging, and the home of the voice assistant
* **ARMOR-NODE-SOLAR-HMI** (this repository) - Solar touch screen: the batteries and the inverters as ARMOR-SERVER knows them (runs on its real board; updates over the network not tried there)
* **[ARMOR-NETWORK](https://github.com/JuanenRac/ARMOR-NETWORK)** - The local network: its devices, the internet and what changes
* **[ARMOR-SERVER](https://github.com/JuanenRac/ARMOR-SERVER)** - Central coordinator: telemetry, alarms, devices, solar readings and cameras
* **[ARMOR-STUDIO](https://github.com/JuanenRac/ARMOR-STUDIO)** - Web console: cameras, radar, alarms, solar energy and the 2D/3D site designer
* **[ARMOR-ANDROID-CONTROL](https://github.com/JuanenRac/ARMOR-ANDROID-CONTROL)** - Android operator client with a live 2D/3D radar
* **[ARMOR-IOS-CONTROL](https://github.com/JuanenRac/ARMOR-IOS-CONTROL)** - iPhone operator client
* **[ARMOR-WATCH](https://github.com/JuanenRac/ARMOR-WATCH)** - Minimal watch client: alarm notices and alarm confirmation
* **[ARMOR-SERVER-AI](https://github.com/JuanenRac/ARMOR-SERVER-AI)** - Visual inference policy that explains its decisions and never actuates
* **[ARMOR-VISION](https://github.com/JuanenRac/ARMOR-VISION)** - Camera zones, masks and detection rules for the Jetson Orin NX
* **[ARMOR-VOICE-AI](https://github.com/JuanenRac/ARMOR-VOICE-AI)** - Offline voice intents with a confirmation that cannot be forged
* **[ARMOR-HARDWARE](https://github.com/JuanenRac/ARMOR-HARDWARE)** - Enclosures, electronics and the bench acceptance matrix
* **[ARMOR-DEVOPS](https://github.com/JuanenRac/ARMOR-DEVOPS)** - Deployment, the CM5 test bench, backup and TLS
* **[ARMOR-SIMULATOR](https://github.com/JuanenRac/ARMOR-SIMULATOR)** - Offline telemetry simulator with repeatable faults
* **[ARMOR-UPDATER](https://github.com/JuanenRac/ARMOR-UPDATER)** - Detects, installs and updates the ecosystem's own repositories
* **[ARMOR-DOCS](https://github.com/JuanenRac/ARMOR-DOCS)** - Architecture, security baseline and the capability matrix

## 📚 Documentation

* [Design](docs/DESIGN.md): the rules and the plan
* [Capability matrix: what is proven and what is not](https://github.com/JuanenRac/ARMOR-DOCS/blob/main/docs/CAPABILITY_MATRIX.md)
* [Project catalogue: versions and how the repositories depend on each other](https://github.com/JuanenRac/ARMOR-DOCS/blob/main/docs/PROJECT_CATALOG.md)
* [Changelog of this repository](CHANGELOG.md)

## 🤝 Contributing & Community

* Before a pull request run `python tools/armor_project_tool.py build-test .` and `python -I tools/armor_ci_validate.py`: both must pass. See [CONTRIBUTING.md](CONTRIBUTING.md) and the [code of conduct](CODE_OF_CONDUCT.md).
* The README exists in eight languages and is generated from the sources in ARMOR-DOCS: a change to the text is made there.
* A change to a message between components starts in ARMOR-COMMON.
* Do not describe as working on a board what has only been built.
* Report a vulnerability privately: [SECURITY.md](SECURITY.md). Questions, ideas and reports: electrohobby3d@gmail.com ([SUPPORT.md](SUPPORT.md)).

## 👤 AUTHOR

**JuanenRac (Electro Hobby 3D)** · electrohobby3d@gmail.com

## 📜 LICENSE

GPL-3.0-or-later - see [LICENSE](LICENSE).
