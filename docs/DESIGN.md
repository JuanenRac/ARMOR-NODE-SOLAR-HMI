# ARMOR-NODE-SOLAR-HMI - design

ARMOR-NODE-SOLAR-HMI is a 7-inch touch screen for the energy side of an A.R.M.O.R. installation: the battery stacks, their cells and the inverters. Its sibling
[ARMOR-NODE-HMI](https://github.com/JuanenRac/ARMOR-NODE-HMI) is the panel of the whole system.

## Where the data comes from

The screen reads nothing by wire. The gateway ([ARMOR-NODE-SOLAR](https://github.com/JuanenRac/ARMOR-NODE-SOLAR)) reads the equipment, ARMOR-SERVER keeps what it says and the screen
asks the server. The names it reads are the ones of the server's solar answer, whose readings are the `solar_battery` and `solar_inverter` messages of ARMOR-COMMON. The server's sums
are shown as they come, so that the screen says what Studio and the phone say.

The JSON reader of the family takes at most 64 KB and 4096 values, so the screen reads the compact answer of the server (`GET /api/v1/panel/solar`: a list of devices, then one device at
a time). It signs in with the account of a wall panel (`POST /api/v1/studio/session`), and the server answers that account only while its option `panel.solar` is on.

## The line under the figures of a bank

On the batteries page, under the figures of each bank, one line says what is wrong with it (battery alarm, protection), then how long it lasts ("Full in about" while charging, "Empty in about" while discharging, at the current of now; the rule of ARMOR-STUDIO, `time_left` in `core/solar_view.hpp`: nothing under 0.5 A, with old data or with a missing figure) and, only when the cells are further apart than the warning limit, the module and cell with the lowest and the highest voltage (`bank_ends`). With old data the line only says that the data is old.

## Charts and the detail of a battery

The charts page reads `GET /api/v1/panel/solar/history?node=&device=&minutes=` (at most 96 evenly spread points of one stack, 1440 minutes at most) with the session the lists use, one request over the same connection, so the memory a TLS connection takes is not asked twice. `core/history_data.hpp` reads it (a value out of the range of the contract is not there, a point out of order is skipped, power and spread of the cells are derived as Studio does); `core/chart_model.hpp` works out the charts (the seven of Studio with its colours and units), the round scale, the levels worth drawing, the touch zoom and a grid of 96 points between the real samples, with a gap wherever the node was silent for more than three usual intervals. The drawing is an LVGL line chart over that grid: about 1.5 KB of values in the chart and the 96 samples held (a few KB), no canvas and no web view. If the server does not answer, the last history stays on the screen with the reason under it and the header says the data is old; the lists keep their own rules. `docs/parity_studio.json` says what of Studio the screen has and what it does not, and the "Studio parity" workflow checks that list when it changes or when it is run by hand.

## The charts of the cells

From the cells page of a battery, "Cell charts" opens one small chart for each of its cells (and one for the temperature of the battery) over 1 h, 6 h, 24 h, 7 d or 30 d. It reads `GET /api/v1/panel/solar/history?node=&device=&minutes=&module=` (the route the charts of a stack use, with the number of the battery in the stack; the answer carries `cell1`, `cell2` ... in every sample) through the same link, session and connection as the other readings: the page asks once when it opens and again every 30 s while it stays open, only the newest ask counts, and nothing is asked outside it. `core/cell_history.hpp` reads the answer (a value out of the range of the contract, a text where a number should be, a cell beyond the 32 the server records or a sample out of order is simply not there, never a zero; an answer about another battery or device is never taken for the asked one); `core/cell_chart_model.hpp` works out the charts: the same grid of 96 points between real samples as the charts of a stack (a gap in the readings is a gap in the line), ONE vertical scale for every cell so that a cell that drifts away is seen against the others, the limits of a cell as lines when they are near the readings, and the lowest, highest and latest value of each. A cell whose latest voltage is outside the cell limits of the screen (`Thresholds` in `core/solar_view.hpp`, the same ones the cells page and the alarms use) has a red name and value, a border and an icon (never colour alone). The server records no temperature for each cell, only the one of the battery, so the last chart is that one. Memory: the readings are two flat lists of 32-bit numbers (about 25 KB for 32 cells over the most points the server gives) and each chart keeps its 96 points; all of it is far above the 128 bytes under which an allocation stays in the internal RAM, so it lives in the external RAM (`tests/test_memory_budget.cpp` counts what stays internal), the LVGL charts are line charts with 96 points each, and no task, canvas or web view is added.

## The energy page

From the energy flow page, "Energy" opens what the server counted for the inverters (`GET /api/v1/energy/history?kind=inverter&subject=total`, read through the same link and session as the other pages; the panel account may read it while the solar panel is on): six totals (solar, consumption, into the battery, out of the battery, grid import and self-sufficiency) and, under five tabs, one figure at a time as bars in kWh from zero over 24 h by hours, 7 d by six hours or 30 d by days. The grid import is the one the server estimates and is told so; a period the server has no figure for is a gap, never a zero. Nothing is added up on the screen: the totals, the estimate and the self-sufficiency are the server's. The page asks when it opens and again every 30 s while it stays open. `core/energy_data.hpp` reads the answer and works out the bars; the periods live in the external RAM. Seen working on the board.

## Alarms told in full

The server does not keep a list of alarms: the screen works them out from each answer (`alarms_of` in `core/screen_model.hpp`, the same limits as the pages of batteries and cells), so there is no onset time or acknowledgement to read from it. Each alarm carries the node and the equipment (`node/device`), the battery (module) and the cell it is on, the value and the limit it passed, and a level (notice, alarm or fault), and `core/alarm_text.hpp` turns that into words in the eight languages.

- **The list** (Alarms page): one card per alarm, the worst first. The first line says the equipment, the battery and the cell, the second what is wrong with its value and limit, the third the node and for how long the screen has seen it. The level is an icon and a word (only an alarm blinks, never more than twice a second). A touch on a card opens its detail.
- **The detail** (`alarm_rows`): the level, the node, the equipment, the battery, the cell, the problem, the value, the limit and for how long it has been seen, one line each; a line with nothing to say (a whole device has no cell) is left out. If the alarm clears while the detail is open the last figures stay, marked as cleared; Back returns to the list.
- **Since when:** the time is counted by the screen from the first reading that showed the alarm (`AlarmClock`), because the server gives no onset. An alarm away for less than the forget time (`alarm.forget`, 60 s by default, 10 to 3600; console and settings file) keeps its time, so a missed reading is not a new alarm; a restart of the screen starts the count again. PENDING: the real onset time from the server when it gives one.
- **Sound:** the beeps and the spoken message of an alarm are the ones of `core/audio_plan.hpp`, played once when an alarm begins or when there are more of them than before, and the sign of the level is the same icon and word everywhere (list, detail, batteries, cells).
- The list and the detail page are also checked by the simulator and the host tests; the alarm detail has been seen working on the board.

## The levels of the alarms are settings

What was fixed in the code is read from the settings file (`core/panel_config.hpp`, `thresholds_of`): the cell levels (`alarm_cell_high_mv`, `alarm_cell_low_mv`), the gap between cells (`alarm_spread_mv`), the temperatures (`alarm_temp_high_c`, `alarm_temp_low_c`), the low charge (`alarm_soc_low_percent`) and the margin of the coverage icon (`wifi_hysteresis_db`). The starting values are the old ones (3550 and 2900 mV, 100 mV, 55 and 0 degrees, 20 %, 3 dB); a value out of its range, or a low level that is not under its high one, is read as the starting values. They are set at the serial console (`set alarm.cell_high 3600`, `help` lists them, `config` shows them) and apply to the pages and to the alarm list of the screen (the server's own alarm levels are its business, in Studio). The timing of the Wi-Fi watcher (how long a network may fail to join) stays in the code for now.

## Battery notices of the server

Under the alarms the screen works out itself, the Alarms page lists the battery alarms the server keeps (`GET /api/v1/panel/solar/notices`, read only, `core/notices_data.hpp`): a title with how many there are (the server's own count, also when not all are listed) and one quiet line for each (the battery and its module, what is wrong, and whether the server calls it new, known or silenced). The notices are read after the equipment in every turn of the link, with the same session; the screen cannot acknowledge them. With the setting `alerts.silence` on (off by default) each notice has a button to silence it or to let it alert again: the screen asks first, then takes the PIN of the panel account (typed each time, never kept), and the link sends the order once to the house address (`POST /api/v1/panel/solar/notices/silence`, `core/notice_silence.hpp`). The server checks its own switch (`ARMOR_PANEL_SILENCE`, off by default), the account, where it comes from and the PIN, with the same lockout as disarming. Only the announcements change: the alarm stays raised and shown. A server that does not answer the route (an older one, or the option `panel.solar` off) leaves the notices "not known": nothing is said and the list of an earlier turn is never kept as current. Not tried on a board: the page is drawn and checked by the simulator and the host tests only.

## Reading a battery label with the camera

The board has a front camera (OV02C10 on MIPI-CSI, its SCCB on the I2C bus of the touch panel, no reset or power-down pin). At the start the screen only asks the sensor for its id (`main/camera.cpp`, sharing the handle of the bus the touch uses, at 100 kHz); when it does not answer, or answers as another sensor, the reason goes to the log and to the board check (row Camera) and no Scan button is shown. `SOLAR_CAMERA` decides whether the look is made at all: it is off by default (until the camera is proven on a board, the screen never asks the sensor and shows no Scan button); a build that wants the scan sets it to `y`.

Scan is on the batteries page and on the page of one battery. It opens a view of its own (`main/scan_ui.cpp`): the picture of the camera turned left to right, because it looks at the person, lines to aim, the seconds left and Cancel. The camera runs only while the view is open, in a task of its own (`camera-scan`, 16 KB of internal stack, listed in `tests/check_task_stacks.py`) that ends itself and gives every buffer back when the view is left. It sets the sensor with the maker's table for 1288 x 728 RAW10 on one lane at 400 Mbps (`main/ov02c10_tables.h`, Apache-2.0; `SOLAR_CAMERA_LANES` and `SOLAR_CAMERA_LANE_MBPS` in the build settings), lets the ISP of the chip give 8-bit raw points, makes a grey picture of 644 x 364 from each square of four points, keeps the middle of the picture near a mean grey with the exposure first and the gain after (`core/scan_model.hpp`: `next_exposure`), and reads the QR codes with quirc (`espressif/quirc`, a mirrored code included). The colour pipeline of the ISP and its own control loop are not used: a QR needs neither, and the image stays small. The pictures and the texts reach the drawing task through a mailbox that copies under a lock (`scan::Mailbox`), so neither side sees half of a picture; the view takes the newest picture ten times a second.

What a text means is decided by `core/scan_model.hpp` (`match`), which reads the code with `core/battery_code.hpp`, the same file that writes the labels (`ARMOR-BAT:<brand>:<serial>`): a label whose serial is one of the batteries of the screen with the same maker (letters and digits, case aside; the maker of the battery or of its stack) closes the view and opens the page of that battery. A battery whose maker the screen does not know is found by its serial alone when no other battery has it. Any other label says that this screen does not show that battery, with the serial read, and a text that is not a label says so; both leave the view looking, so another label can be shown at once. After 60 s without a battery the camera is turned off and the view offers Scan again. The serials of the batteries only come to a screen whose account may order a battery, so with another account every label is unknown.

On the board (notes of version 0.2.2) the camera starts and reads a QR; the rest of the view has not been tried on it. The screen simulator draws the view with a made-up picture and reads made-up labels (`scan_looking`, `scan_unknown`, `scan_foreign`, `scan_timeout`, `scan_found`).

## Preparing an equipment firmware update (nothing is sent)

`core/fw_prepare.hpp` (description, checks, record) and `main/fw_files.cpp` (the card). The file stays on the card: it is hashed in a task of its own and never leaves the screen. A description is
taken whole or refused; a check that cannot be made is "not known" and never counts as a pass; readings of a demonstration are not recent real readings and nothing of them is recorded.
`tests/test_fw_prepare.cpp` fails if this code ever names a network, serial, bus or flash writing interface.

## The microSD card and the Wi-Fi link

The card (slot 0) and the SDIO link to the ESP32-C6 (slot 1) share one SDMMC controller, and a look for a card that is not there sends commands that time out on it: the screen
once restarted every few minutes because an empty slot was tried every ten seconds while the link moved data. `core/sd_plan.hpp` decides when the card is touched: two looks after
the start (8 s, then 6 s later) or after the switch is turned on, then only when a person asks (the Files page of the web access, the firmware page of the screen), at most once
every 10 s; a mounted card is checked every 300 s (a use of the card counts as a check) and let go at its first failure, without being chased. `tests/test_sd_plan.cpp` runs an
hour of the board with and without a card and counts every command sent to the controller. The timings are `CONFIG_SOLAR_SD_*` settings of the build (main/Kconfig.projbuild).
In the Wi-Fi build `solar_wifi/sdmmc_share.c` puts one recursive lock over the controller: the linker sends the register and block transfers of esp_hosted 3.1.0 and the sectors of
the card through it, and the card task holds it to mount, check and let go. esp_hosted keeps its own lock to itself, so this relies on the names of its port functions: a new
version of the component must be checked against them (the build fails if one is gone; nothing tells if one is added). The pins of the card are powered by LDO channel 4, taken
once at 3.3 V and kept.

### A Wi-Fi link that stays up

The screen hangs on the wall and has mains power, so the radio is driven for a steady link rather than for saving energy. `solar_wifi/solar_wifi.c` turns the power save of the radio off
(`wifi.powersave`, off by default: with it on the ESP32-C6 sleeps between beacons and delays or drops the packets that arrive meanwhile), asks for a 20 MHz channel on 2.4 GHz
(`wifi.ht20`, on by default) and joins the strongest access point of the name, not the first one found. Both are applied when the radio starts and again at every join, because the C6
forgets them when it restarts. After a cut the radio waits 0.25 s, then 1, 2, 4, 8 and at most 15 s before it asks for the network again (`solar_wifi/include/solar_wifi_backoff.h`), and
the code of the cut is kept.

The reading link keeps one HTTP connection open from turn to turn (with TCP keep-alive probes) instead of opening one, with its TLS handshake, every few seconds. A request that
fails at once on a connection the server closed meanwhile is made again, once, on a new one; a request that fails after waiting ends the turn. After turns with no answer the wait
between turns doubles up to `link.backoff` seconds (10 by default, `core/link_backoff.hpp`) and goes back to the usual two seconds with the first answer. The screen keeps showing the
last reading, marked as old, and offers no order, as before.

`main/wifi_stats.cpp` asks the radio for the network, the signal, the channel and the cuts every three seconds in a task of its own (the drawing task and the web pages only take the
last figures) and writes a line to the log every half minute. The same figures are on the About page of the screen and of the web access, and drive the coverage icon of the header,
between the state of the link and the clock (`core/wifi_cover.hpp`): four bars lit by the signal against four levels in dBm (`wifi.bars`, `-85,-75,-67,-55` by default), a cross when
the radio is off (grey) or not joined (red), a warning triangle when it is joined but the server does not answer, and a LAN plug when the cable carries the traffic. A touch on it opens
About, and Back returns to the page it was on. None of this is tried on a board.

The signal the icon is drawn from is steadied (`core/wifi_smooth.hpp`, `steady_bars` in `core/wifi_cover.hpp`): the radio chip is asked across the SDIO link and a question can fail or
answer 0 for a moment while the network is still joined, which showed the icon with no bars and back. The signal is the mean of the last four readings; a reading that fails while the
network still has its address is replaced by the last good one for 15 seconds; a bar is lost only when the signal is 3 dB under its level. A real cut takes the address away at once
(`solar_wifi.c`) and is shown at once as not joined, with nothing held. The log of a board says why a reading failed (once for each change), writes every radio event with its number
and the uptime, and a disconnection that is not counted as a cut, to tell a failed question from a cut. None of this is tried on a board.

### Choosing the Wi-Fi network by hand

The rules are in `core/wifi_fallback.hpp` and applied by `main/wifi_watch.cpp`. By default (`wifi.prefer` = `auto`) the main network is the home one: the backup network is taken only
when the main one has not been joined for 30 seconds, and the screen goes back when the main one is on the air. A main network that is joined with a very weak signal never lets
go, so the backup one is never tried. `wifi.prefer` = `backup` makes the backup network the home one: it is asked for at once, kept while it can be joined whatever its signal, and
the main network is only the rescue (taken after 30 seconds without a join, the backup one looked for every minute, less and less often while it is seen and cannot be joined). `main`
asks for the main network at once and behaves as `auto` after it. A choice never leaves the screen without a network. The setting is used at once (no restart), is saved with the others
(file, export to the card, web access, console `set wifi.prefer auto|main|backup`) and read by the watch at the start. The About page, opened by the coverage icon, shows the network
asked for, its name and signal and how it was chosen, and has one button for the other one; there is no PIN for it, because it only picks between two networks already set up. With no
backup network the page says so and the button does nothing. Not tried on a board.

### The refresh icon

Left of the coverage icon (and only while the screen reads a server) a refresh icon asks for a try now. The state of the try is `core/manual_retry.hpp` (idle, under way, answered, not
answered; one at a time; a turn that began before the touch does not count; a try with no turn is told as failed after 25 seconds; the result stays four seconds). The link task
(`main/link.cpp`) waits between turns on a task notification, so the touch cuts the growing pause short; the drawing task only takes the state under a lock of its own. When the radio has
no address the Wi-Fi watch task (`main/wifi_watch.cpp`, now also started on a screen with no backup network) asks it to join its network again and starts its wait over. Only the icon is
drawn again while it tries (blue arrows and a small bar that runs under them), then a tick or a cross. Not tried on a board.

### Settings to the card and back

The export (firmware page of the screen, Files page of the web access) writes a new folder `/armor-export/<date-time>` (or `/armor-export/up-<seconds since the start>` while the
clock is not set, with `-2`, `-3`... when the name exists) holding `settings.json` and `log.txt` (all of the log kept in memory, without passwords). Each file is written under a
`.part` name, flushed, synced and closed, and only then renamed, so a cut never leaves a half settings file under its real name. The file (`core/config_backup.hpp`, format
`armor-solar-hmi-settings` version 1, unchanged since the first version with the export) holds every setting a browser may change (`web::kPlainKeys`, the levels of the alarms among them); the screen exports it
without any password. The passwords travel only when a passphrase is given, encrypted (PBKDF2-HMAC-SHA256, ChaCha20-Poly1305, the plain settings authenticated with them in
the order of the file). An export with them is off by default (`sd.passwords`, switched only at the screen with the PIN or on the console): the screen then asks the passphrase
twice, and a browser needs HTTPS, the passphrase and the current password (`backup::export_refusal`). The PIN and its rules, the web account, the certificate, the switch of the battery orders, `web.edit` and the demonstration never travel, and neither do the other switches that let the screen act (battery service mode, silencing a notice, spoken orders), `web.push`, `sd.passwords`, the microSD card, the console's update switch and `diag.heap`: a replaced screen sets them again.

The import (`core/config_import.hpp`) takes such a folder back. On the screen it is next to the export and needs the PIN session: the exports are listed when the page opens
or when asked (the card is never read in a loop), the file is read in a task of its own (the rounds of a passphrase run with the SHA of the chip at the lowest priority), the
page shows each setting before and after and only the names of the passwords, and a second touch applies. On the web access (System page) the same needs a signed-in browser
with `web.edit` on: `GET /api/v1/sd/imports` lists the exports, `POST /api/v1/config/import/preview` (a folder or the text of a file, and the passphrase) answers the changes
and a token, and `POST /api/v1/config/import` applies with the token, the word `IMPORT` and the current password of the account (with the waits of a sign-in). The board reads
the file again and applies only when the token still matches: another file, or settings changed in between, and nothing is applied. What is applied is saved as a whole or
not at all, with the checks of the keyboard of the screen; another server or account turns the battery orders off, a `web.sources` that would shut the browser out is refused,
and the screen restarts when a setting that is only read at the start changed. So that a file of another version is always read, a setting this screen does not know (or that
never travels), a value it refuses and a setting the file does not have are left out with the value of now, and the summary names them; only a file that is not of this kind,
or whose passwords do not open, is refused as a whole. `tests/test_config_import.cpp` rebuilds a file of the first version with the export and runs export and import setting
by setting, with and without passwords, and with a table of another version.

## The adapter board of the checker

The checker reads through the RS485 of the screen or through an adapter board wired to the JP1 header. A port is opened only while it is chosen; the checker shows where it is.

| Port | Where | Transmit | Receive | Part |
| --- | --- | --- | --- | --- |
| RS485 | J4 of the screen | GPIO26 | GPIO27 | the transceiver of the screen |
| RS232 | JP1 | GPIO2 | GPIO3 | MAX3232 |
| TTL UART | JP1 | GPIO4 | GPIO5 | 3.3 V, not isolated |
| CAN | JP1 | GPIO32 | GPIO33 | TJA1057, 120 ohm fitted; the S pin goes to a jumper, not to a GPIO |

The console stays on UART0 and is not used for RS232. CAN only listens. With one battery alone on the bus nobody acknowledges its frames and it may stop sending them: the setting "Confirm CAN frames" (`set can.ack on`, off by default) starts the controller in normal mode so that it acknowledges; the transmit queue stays at zero and no frame is sent. Not tried on a board.

## Web access

Off by default. When it is switched on (Settings, Network on the screen, or the console) it starts without a restart: an HTTPS server on port 443 with a certificate the screen made for itself (its key is sealed in flash, and both go with `forget`). While `web.http` is on (the default once the access is on) a second server answers plain HTTP on port 80 with the very same pages, paths and rules: both register one table of endpoints (`kEndpoints` in `core/web_api.hpp`) with the same handlers, and the only difference is that the cookie of an HTTP request has no `Secure` attribute (a browser would drop it, and nobody could sign in). A password sent over HTTP is readable on the network: switch it off with `set web.http off` where that matters. The TLS handshake offers HTTP/1.1 only (never `h2`), and every answer says `Connection: close` so that a browser opening several connections for the four files of a page does not leave the two served sockets waiting. Only the private networks of a house, or the list of `web.sources`, are answered. At most two connections are served, the buffers of TLS are taken from the external RAM, the HTTPS server is not started with less than 64 KB of internal memory free (the HTTP one needs 32 KB) and answers `busy` when the largest free block is under 8 KB. Its task has a stack of 12 KB in the internal memory (it writes to flash). `GET /api/v1/status` says the free memory and what is left of that stack, and the same figures go to the log.

Signing in: one account, written on the screen or on the console, never from a browser; no account to start with. The password is 8 to 64 characters and only its PBKDF2 hash with a random salt is stored, sealed. The session cookie is HttpOnly, Secure and SameSite=Strict and ends after 30 minutes idle; wrong passwords make the address and the account wait. A request that changes something needs the header `X-Requested-With: armor`. The screen's PIN is a separate thing.

The pages (`panel/`, inside the image) only read: Summary (refreshed every five seconds), Network, Configuration, Update, Labels and About, behind the sign-in. `index.html` and `style.css` are the shared ones of the field nodes; `app.js`, `labels.js` and `text.js` are the screen's own (the build joins them into the one script the page loads) and write everything as text.

### Changing settings from a browser

A second switch, `web.edit` (off by default, only at the screen or on the console), lets a signed-in browser change the settings listed in `core/web_config.hpp` (`GET` and `POST /api/v1/config`), with the checks of the keyboard of the screen. A change is taken as a whole or not at all, secrets are never given back (an empty field keeps one, `-` erases it), and a `web.sources` list that would shut out the browser that sends it is refused. The same switch guards `POST /api/v1/password` (the current password is asked again), `/api/v1/thresholds` (the file of the checker, stored only when every line is taken), `/api/v1/update` (the signed newer release, never an address typed in a browser) `/api/v1/factory-reset` (the word RESET and the current password; it erases the settings, the PIN, the web account and the certificate), `/api/v1/coredump/erase` (the download of the core dump asks for the switch and HTTPS), `/api/v1/update/check` (look at GitHub now, also with the daily look off), `/api/v1/update/image` and `/api/v1/restart`. An image sent by a browser (the body, with the text of its `.sig2` file in the header `X-Armor-Signature`) is written to the other slot and set to start only if it is signed with the key of the releases for this variant, is this program and is newer than the one that runs; there is no switch that skips the signature, and the rollback of an image that does not come up is the same as for a download. The PIN, the first web account and `web.edit` itself cannot be set over the web.

### The clock view, the moving marks and the preparation of firmware

The clock view and the marks that move are drawn from the member `energy` of `GET /api/v1/solar` (`core/web_energy.hpp`), which follows the rules of the screen (`core/flow_model.hpp`): the panels, the house and the battery of the totals and each inverter and battery give a direction and the time a mark takes to go along, and a period of 0 is a mark that stands still. Nothing moves for an old reading or a server that does not answer, and with `screen.animations` off the same marks are sent with `animate` false and the page leaves them still (it also leaves them still when the browser asks for less motion). The page Clock view shows the time of the screen, the charge of the batteries, the mode of the inverter (in bypass it says so) and the power of the panels and of the house; the Summary, Batteries and Inverters pages carry the marks of each card.

The page Equipment firmware (`GET` and `POST /api/v1/firmware`, `core/web_firmware.hpp`) is the page of the screen with the same words: one folder of the microSD card at a time (it starts in `/firmware`, falls back to the card itself and has a way up), the size, SHA-256 and description of the file chosen, what each battery or inverter of its kind says of it, and the line of the record on the card. It needs a signed-in browser and `web.edit` on, as the Files page does. The only orders are `choose` (a file that the card lists in its own folder; anything else is refused) and `record` (refused in the demonstration and for a file that is not the one read): no order sends a file to a battery, an inverter, a node or the server, here or anywhere else. The screen and the browser share the one reading of a file, and a screen that finds another file chosen says to pick one again. Tested on a computer, not tried on a board.

### Battery labels

The page Labels prints labels for the batteries the screen knows, from the browser, for a thermal label printer of 203 dpi (8 dots a millimetre, black only) with its own driver on the computer. Anybody signed in may print: a label only shows what the page already reads, and no PIN is asked.

- What is printed: for every module of every battery the view of `GET /api/v1/solar` carries a `label` (`core/web_solar.hpp`): the brand id of its maker, the maker, model, serial number, firmware (`soft_version`, else `main_soft_version`) and chip as the server told them, its console port and its address in the stack; a battery that says no module has one at the battery. The chip is printed by its name (TM4C123BH6PZ, STM32F107, N32G455VEL7), never as older or newer. A battery whose serial number the server does not send (it gives serial numbers only to a screen whose account may order a battery) has no QR and cannot be chosen.
- The QR holds `ARMOR-BAT:<brand>:<serial>` (`core/battery_code.hpp`, mirrored in `panel/labels.js`): the brand is the maker in lowercase letters and digits with `-` for anything else (`pylontech`), and in both fields `:` `%`, the space and every byte outside printable ASCII are written `%XX` from the UTF-8 bytes. `battery_code::decode()` takes back only what `encode()` writes (one prefix, two fields, no raw byte that should be escaped, at most 64 bytes each), so a scanner can jump straight to the battery. The vectors of `tests/battery_code_vectors.json` are run by the C++ test and by the page's test, so both write the same text.
- The QR encoder is the page's own (`panel/labels.js`, no library: the panel works without Internet and its policy loads nothing from elsewhere): byte mode, versions 1 to 10, error correction M, the mask of lowest penalty. A Pylontech code is version 3 drawn with modules of 6 dots (0.75 mm); no module is ever smaller than 3 dots, and the quiet zone is 4 modules. `tests/test_labels.js` checks the tables of the standard, the error correction of a published example and reads every symbol back with a reader of its own (format, version, unmasking, the syndromes of every block, the data).
- The sheet is 150 x 100 mm with six labels of 50 x 50 mm, three across and two down, drawn as one SVG in printer dots (1200 x 800) so that every edge falls on a dot: the QR as one path with crisp edges, the text in a bold sans font sized for the label, everything black. Short cut marks of one dot sit on the border of the sheet only, never across a label; the labels are cut by hand. The first label can start at any of the six places, to finish a sheet already begun, and the page asks how many labels of each battery.
- Printing opens the browser's dialog with `@page { size: 150mm 100mm; margin: 0 }` and nothing of the panel on the page; those rules are added in a style sheet built by the script (the policy refuses a `<style>` element) only while printing. In the dialog: the label printer, paper of 150 x 100 mm, scale 100 % and no margins.

### When it does not answer

The main task looks every second at what the settings ask and starts, stops or starts again the servers; a start that failed is tried again after 30 s. The HTTP server starts first and does not depend on the HTTPS one. The page of the web access on the screen shows the addresses and, when something is not running, why: no network, not enough internal memory, no certificate or a server that could not start. A screen whose internal memory has run out cannot serve any page: the `Diagnostics` page and the log give the figures.

## Setting it up

The screen is set up on the glass, with its keyboard, and it can also be set up from the serial console (UART0 or the USB of the chip, 115200). Type `help` for the commands. Everything starts
off: `set link on` reads the server, `set wifi on` joins Wi-Fi (Wi-Fi image only), `set update on` accepts `update URL`. Passwords and PINs are never written back.

| Stored | Where | How |
| --- | --- | --- |
| Settings and PIN record | the settings partition (NVS) | passwords, salt and hash sealed with ChaCha20-Poly1305 |
| The sealing key | the `nvs_keys` partition of the same chip | no eFuse is burned: whoever reads the whole flash reads the key too |

An update must be of this program, for this board (`jc1060-rev1-newpanel` and the like), newer than the one that runs, hash to its `.sha256` and carry the signature `.sig2` of its
manifest made with the key of the A.R.M.O.R. releases. A file of the release that cannot be read is never told as a wrong one: `no_connect` (the connection did not open), `no_answer` (it opened and nothing readable came back), `redirect_refused` (GitHub sent the download somewhere that is not followed: not https, not a host of its release files, or an address longer than the request buffer; the address is read from the `Location` header of the answer through the event handler of the HTTP client, collected by `release_check::LocationCatcher`, because the getter of the client only gives the headers of the request), `http_NNN` (any other status, told as "GitHub answered HTTP NNN"), `low_memory` and `hash_missing` (or `sig_missing`, `image_missing`) are
different faults, a fault of the connection or a busy server (5xx) is tried again after a pause, the log names the host of every step of a download but never its address (the signed address of a release file carries a token), and the Updates section of the settings says when GitHub was last asked and why a look failed (`core/release_check.hpp`).
The new image is on probation. It is confirmed after one minute of running with the screen up and, when the cable or Wi-Fi is set up, with an address from the network (a fixed address
counts once the cable or the Wi-Fi network is there). Without that for five minutes (`CONFIG_SOLAR_OTA_CONFIRM_DEADLINE_S`, 90 to 1800 seconds) the screen goes back to the previous
image and restarts; a restart during the probation does the same. So a router that is off for longer than the deadline undoes an update, which is then installed again by hand. A normal
start, an image written by cable and a confirmed one are never rolled back (`core/update_confirm.hpp`). The log says why. Tried on a computer only, not on a board.

## The two firmware slots by hand

The Updates section of the settings of the screen (with the PIN), the update page of the web access (signed in, changes from the web switched on, asked again) and the console (`slots`, `slot switch`, `slot copy`) show the version and state of `ota_0` and `ota_1`, start the other one and copy the running one into it. Before the other slot is set to start, the screen reads all of it and asks for the signature of the releases for this variant, or for the very bytes of an image that already ran here and was confirmed (`core/slot_trust.hpp`). An image refused after it was written, or cut half way, is erased at its header, so it cannot start. The start of the other slot is rolled back as an update is. A slot written by cable that never ran cannot be started from here. Tested on a computer; not tried on a board.

## The settings on the screen

Settings opens on a card with the state of the screen (network address, version, microSD card and its free space, PIN, the version of the radio chip against that of the screen, and the language) and six sections, each one touch away and none deeper than that; a section that does not fit the glass scrolls, and Back always returns to Settings. About, the file explorer of the microSD card and the clock view open from their section and go back to it.

| Section | What it holds |
| --- | --- |
| Network | Wi-Fi (switch, search and choice of a network, its password), the fixed address of the cable and of Wi-Fi (or DHCP) and the rescue network, the ARMOR server (address, port, TLS, fingerprint, account, reading switch) and the web access (switches, account, allowed addresses, the address to type in a browser and the fingerprint of its certificate) |
| Screen | language, brightness, animations, switch-off after a time without a touch, time zone and time server, and the clock view |
| Equipment | the switch of the orders to a battery, the demonstration mode and the checkers of batteries and of inverters |
| microSD | its state and free space, switching it on or off, the export of the settings and the log and, with the PIN, their import, and the explorer that prepares the firmware of an equipment (and installs a signed image of this screen) |
| Updates | this screen (the daily look, look now, install), the two firmware slots and the radio chip (ESP32-C6), with its update |
| System | the PIN, the board check with the figures of the board, the guard of a frozen screen, the crash report, the restart, the factory reset, the log with passwords hidden and About |

Nothing asks for less than it did: what needs the PIN (every setting, the switches, the slots, the updates, the crash report, the restart, the factory reset, the figures and the log) is drawn only with the PIN session open, and a section that holds it shows instead a button that opens the PIN pad. A screen with a server set up and no PIN has its settings closed and nobody holds a PIN to open them: Settings and each closed section then ask for a first PIN on the glass, typed twice (`core/panel_console.hpp` `offer_new_pin`, `core/pin_gate.hpp` `check_new_pin`), set as the PIN row and the console set it, with its session open; a screen that has a PIN keeps its lock, and a lost PIN is cleared only with `pin forget` on the serial console. The warning of another major version of the radio chip opens Settings, Updates at the radio chip, through the PIN first when the session is not open; the board check, About, the clock view, the checkers, the export and the file explorer need no PIN, as before. Each destructive order (start the other slot, copy it, install, erase the crash report, factory reset, update the radio chip) is touched twice, and opening a section forgets a first touch. The simulator checks every section in the eight languages: no word cut short, nothing out of its card and nothing drawn over something else. Drawn by the simulator; not tried on a board.

## Emblem and movement

The start-up picture, the About page and the web access show one emblem drawn with shapes (`main/emblem.cpp`, the same file as in the shared firmware base). The summary and the power flow page move marks the way of the real power; nothing moves for a missing or old figure, off screen or while the picture is dark. The setting `screen.animations` (on by default) stops all movement and leaves a still arrow. Drawn by the simulator; the cost has not been measured on a board.

## Rules

| Rule | Where |
| --- | --- |
| A missing or impossible value is not shown, never as a zero | `core/solar_data.hpp` |
| Without a fresh answer the data is marked old and nothing can be ordered | `core/solar_view.hpp` |
| A level is said with an icon and a word; only an alarm blinks, at most twice a second | `core/solar_view.hpp` |
| The PIN is never stored, shown or logged; wrong tries lock it for a growing time that survives a restart | `core/pin_gate.hpp` |
| Only three operations exist from the screen: checking a battery (reads), resetting its counters and clearing its stored errors | `core/write_gate.hpp` |
| An operation is offered only when the server allows it, the data is fresh, the PIN session is open and the person confirmed | `core/write_gate.hpp` |
| The order is sent only while the switch of the screen is on: off by default, turned on only at the screen with the PIN, never from the console or the web | `core/panel_console.hpp`, `main/app_main.cpp` |
| A step that may have changed a battery is never repeated, and silence after the second step is "unknown" | `core/battery_order.hpp` |
| The PIN is asked once, on the way into Settings, and they stay open 1, 5 (by default) or 60 minutes (`pin_unlock_min`, chosen under System), or until a restart or the lock button; the wrong tries before a lock and the first lock are `pin_attempts` and `pin_lock_s`, read at the start. None of it is changeable from the web | `core/panel_config.hpp`, `core/pin_gate.hpp` |
| Every order that ends, or is dropped before it leaves, is written in a history kept in flash (forty lines, no PIN, only the end of the serial number), shown behind the PIN session | `core/order_log.hpp`, `main/link.cpp` |

A short PIN hashed in flash does not resist somebody who can read the flash: the board has to encrypt it. Whatever the screen allows, the server decides every order on its own, and
writing to batteries is off in the server unless an administrator turns it on.

## Decided for the next steps

* **Network:** Ethernet when a cable is in, Wi-Fi through the ESP32-C6 as the fallback.
* **Display:** the newer panel of the board by default; the older one chosen by a build option.
## The orders to a battery

The screen sends two orders, and no other: `clear_stats` (reset all the counters of a battery) and `fault_clear` (the button "Clear errors": erase the errors the battery has stored; it repairs nothing, and a fault still
present comes back). Both go by `POST /api/v1/panel/solar/battery-ops`, `GET .../{id}` and `POST .../{id}/execute` of ARMOR-SERVER. Nothing is asked of the server that it did not already offer.



**An administrator at the screen (`service.admin`, off by default).** The server asks for an ARMOR administrator for the sessions that retire or move a battery (a long stop, a swap, moving out or in, leaving one retired or saying it is gone). With the switch on (Settings, Equipment, or `set service.admin on` on the console; never from the web page) the screen asks for that administrator's name and PIN before it hands such an order over. They are kept in memory only, for two minutes at most, are let go at the first answer that does not accept them, and are never written with the order.

1. A person turns on "Battery orders" in Settings, Equipment, on the screen. It takes the PIN of the screen. It is off by default; the console and the web access cannot turn it on, and it goes off
   when the web access changes the server or the account, or when the PIN is set or forgotten from the console.
2. On the cells page, "Reset counters" or "Clear errors", then the confirmation. The server must say that both of its switches are on and that the account may order, the data must be fresh and the PIN session open.
3. The person types the port of the battery on its node, its serial number and the PIN of the panel account in the server. The screen keeps neither once the step has left.
4. When the node accepts, nothing is erased yet: the person types the serial number and the account PIN again to carry it out.
5. The screen says what it knows: sent, accepted, done as the node reports it, partly, failed, refused, not sent (the battery was not changed) or unknown. A step is sent once; when nothing
   comes back after the second step the screen only reads the state of the operation, and ends as unknown.

Tested on a computer against made-up server answers (`tests/test_battery_order.cpp`). On the bench, the reset of a battery's counters has worked from the screen, and the notes of version 0.1.9 record the clearing of its errors ending done.

## The battery service mode

A person takes a battery out of a group, puts one in, or moves one to another group, and the screen keeps the session and guides it: Settings, Equipment, "Battery maintenance" (the switch `service.local` is off by default and is the screen's own, apart from any switch of the server). The decisions are in `core/service_session.hpp` (tested by `tests/test_service_session.cpp`, which compares the phases and the answers with `service_phases.json` of ARMOR-COMMON when it is next to this repository); the drawing is `main/service_ui.cpp` and the book of the sessions is kept in flash by `main/service_store.cpp`.

- The cases are the short stop, the long retirement, the swap, the addition and the two linked sessions of a move (`move_out` in the group a battery leaves, `move_in` in the group it goes to, joined by the link id). An operator may open and close a short stop and an addition; a retirement, a swap, a move and "leave it retired" ask for the PIN session.
- The order of a session is always: the group is switched off, the battery is taken out (or put in), the cables are changed when the chain changed, the group is switched on, and the screen compares what the group says with what it expected, by serial and never by place (the addresses are given again when the chain changes). While the group is off, out or half read nothing is a fault: no module absent, no zero charge.
- An order that did not fit the outbox, or that the server refused for good (an administrator is needed), marks its session: the screen keeps saying so and asks to note it in ARMOR Studio. Declaring a battery missing when that retires it asks for the PIN session.
- It asks, and never registers by itself: a battery nobody expected (it is registered only from the QR of its label, never from a serial typed by hand, and only the one the group shows), a battery that does not answer, a count that does not fit, a voltage more than `service_voltage_mv` (500) from the group (it only warns) and two batteries with one serial (none is registered). A session past its time asks whether to keep waiting or leave the battery retired, and reminds on the screen every `service_reminder_min` minutes (60), never as an alert.
- The stickers are the two codes of the family: the battery's `ARMOR-BAT:<brand>:<serial>` and the slot's `ARMOR-SLOT:<node>:<device>:<address>` (the port of the node and the address of the module on its bus); the camera reads both, and the web access prints the slot stickers on sheets of their own.
- While a session is open on a group, the screen offers no order to a battery of that group.
- Everything the screen does is kept, as the commands a server is given (`solar_service_command`), in an outbox of at most 32, and the screen says how many wait. While the link to the server is on, they are handed over one at a time and in order to `POST /api/v1/panel/solar/service`, from the house or the VPN only (`core/service_delivery.hpp`): taken ones leave the outbox; with no answer, no sign-in, too many or the option `solar.service` off it waits; an order still refused after five minutes is let go.
- Not tried on a board, on a battery or against a server; the pictures of `simulator/screens` show what the code draws with a made-up installation and a made-up camera.

## Firmware pushed from ARMOR Studio

`POST /api/v1/update/push` (`core/push_gate.hpp`) takes an image as its body, the signature of its manifest in `X-Armor-Signature` and the current password of the signed-in account in `X-Armor-Password`. It is closed unless "Firmware from Studio" (`web.push`) is on at the screen or on the console: off by default, never switched from the web access or by an imported file, and independent of the switch of changes from the web. Once the gate lets it in (switch, account, password checked with the waits of a sign-in, form of the signature, size of the image) the image goes the way of an image sent by a browser (`ota::install_upload`): it is written to the OTHER application slot while its SHA-256 is worked out, and the slot is set to start only when the signature of the manifest holds with the key of the releases, and the image is for this program and this board and is newer than the one that runs. The new image is on probation until the screen is up, and the board goes back to the previous slot when it is not. An older image is refused (going back is the slots page, or the older image in the other slot).

## What is tested where

| Part | Where | How |
| --- | --- | --- |
| The core | the computer | `ctest`: the host programs |
| The battery service mode | the computer | `test_service_session` (phases against the shared table, the cases, the questions, the QR a new battery needs, a restart, the outbox); the view in `simulator/screens` |
| The push of a firmware from Studio | the computer | `test_push_gate` (the order of the refusals, the signature form, the size, the route, the switch); the install itself is the one of the browser upload |
| The battery labels | the computer | `tests/test_labels.js` with node (`tests/check_labels.py` in `ctest`): the code of the QR against the vectors of `test_battery_code`, the QR read back, the sheets in printer dots; the print on the label printer and the scan of a printed QR are tried by hand |
| The simulator | the computer | its readings are checked against the schemas of ARMOR-COMMON (`tests/check_simulator.py`) |
| The files taken from the shared firmware base | the computer | `tests/check_base_copies.py` |
| The screens | the computer | `simulator/screens` draws them (workflow `Screen pictures (simulator)`) |
| The firmware | GitHub Actions | it compiles (workflow `Firmware check (ESP32-P4)`); on the board it boots, reads the server, draws the charts and serves the web access |

## The board

The pins in `core/board_p4_jc1060.h` and the settings in `main/Kconfig.projbuild` come from the maker's documents; the screen, the touch, the cable network and Wi-Fi are used on the real board (revision 3.2, new panel). Where the documents disagree (the reset of
the screen, the interrupt and reset of the touch, the size the touch controller is set up for) the value is a build setting. The old panel is started with the default commands of the component
`esp_lcd_jd9165`; the new panel with the commands of the maker's own example (`kNewPanelInit` in `main/board.c`).

The ordinary images do not start the ESP32-C6, so that a radio chip with another firmware version cannot stop the board from starting. Wi-Fi is in an image of its own
(`rev1-newpanel-wifi`); on the real board the radio works but irregularly, and the C6 may need its firmware updated.

The C6 of the board came with `esp_hosted` 2.3.2 and the screen carries 3.1.0, another major version. `solar_wifi/radio_c6` builds the C6 side with the same 3.1.0 and the link of
the screen. The screen carries no image of the C6 any more: a newer one is put on the microSD card, in the folder `/armor-radio`, with its card `radio-c6.json` (made with
`tools/make_radio_card.py`), which names the image, its size, its SHA-256 and its version and holds the Ed25519 signature, made with the key of the A.R.M.O.R. firmware releases (the one the
screen already uses to verify its own updates, `core/fw_trust.hpp`), of the manifest `armor-fw/1|armor-solar-radio-c6|esp32c6|<version>|<sha256>`. The screen looks at the card once each
time it finds a card in its slot (and when a person touches "Look on the card" in Settings, Updates), reads nothing but that small file, and offers the update only when the signature
verifies AND the version on the card is newer than the one the C6 says it runs: the same version, an older one, a C6 that does not say its version, a signature that does not cover what
the card says and a card of another project or chip offer nothing, and each says so in words (`rc_*`). Only when a person asks for the update is the image read into PSRAM with the lock of
the card held, so that the transfer to the C6 never touches the shared SDMMC controller from the card side; it is proved again before the link is used (size, SHA-256, the chip and the version
inside the image), and the update itself refuses to write an image that is not newer than what the C6 reports. The C6 writes it to the slot it does not run and checks it before it starts
from it; the screen then restarts, which resets the C6. A cut before that leaves the C6 with the firmware it had; an image that the C6 accepts but cannot start leaves it without Wi-Fi
until it is written by cable (CN3, its serial port). The tests use a key made for them; the key of the releases is never in the repository.
It is asked by a person only: Settings, Updates on the screen with the PIN, or the Update page of the web access with the word RADIO and the password. Not tried on a board. About, on the screen and on the web access, ends with the facts of the C6 that the screen already read (`core/radio_about.hpp`): the chip, its firmware and the `esp_hosted` of the screen, whether they get on, the version of the signed update found on the microSD card, the SDIO link, its Wi-Fi address and whether it joined a network; a dash for what is not known. Opening the page never asks the C6.

## Plan

1. The first power-up on the board with the board check screen, and the pins and timings it shows to be right.
2. On the board: the sign-in and the reading link, Wi-Fi and an update.
3. Trying the order that resets the counters on the board, with a server and a battery, and setting up from the screen.
4. The board layer shared with ARMOR-NODE-HMI in the firmware base of ARMOR-COMMON.

## Internal and external memory

The internal memory (L2MEM) is what the radio, the cable, the transfers to the panel and every flash write need; the external RAM (PSRAM, 32 MB) is nearly empty. What is already out of the internal one: every allocation above 128 bytes, the memory and the draw buffers of LVGL, the frame buffer, TLS (`install_tls_memory`), Wi-Fi and lwIP where they can, and the stacks of the two tasks that never touch the flash (`solar-link`, `update-look`; `main/psram_task.hpp`).

What stays, and why:

| What | Why |
| --- | --- |
| Stacks of the drawing task, the main task, the console, both web servers, the install, the rescue network and the Wi-Fi search | they save settings or write the flash (or set up the radio): the external RAM cannot be read while the flash is busy |
| DMA buffers (SDIO to the radio, Ethernet, UART rings, I2C, display commands), interrupt data and stacks, the kernel's objects | hardware or interrupts use them |
| Static variables (`.data` and `.bss`, about 38.6 KB in the build) | `.data` cannot move; putting `.bss` outside needs a setting that makes a board whose external RAM does not answer stop at the start instead of saying so |

`tests/check_task_stacks.py` fails when a task is added without a decision or a setting of the above is lost; `tools/build_firmware.sh` writes the size report of each image and fails above 48 KB of static data. The figures of the board are in its log (`memory after ...`); the gain of the two stacks has not been measured on one.

### The memory of the radio transfers

The log of a screen whose Wi-Fi stopped showed the largest free block of internal DMA memory at 1 KB and thousands of failed allocations, with esp-hosted reporting that the radio chip granted no credits. esp-hosted takes the buffers of its SDIO transfers (the aggregate written to the radio and each read from it) with `eh_host_port_dma_alloc_aligned`; with `CONFIG_EH_HOST_PORT_DMA_PREFER_SPIRAM=y` (in `sdkconfig.defaults`) it asks for DMA-capable external RAM first, aligned to a whole cache line as the SDMMC driver needs for a buffer there, and falls back to the internal DMA memory. Not verified on a board; setting it back to `n` restores the old behaviour. Stacks, the buffers of the Ethernet and the display, and everything that asks for internal memory by name stay where they were.

What to read in the log: the Wi-Fi sampling task writes `memory: internal free ..., DMA free ... (largest ...), external free ...` every half minute; `solar-crash` writes once the first allocation that failed (size, flags, task, caller, uptime, and the DMA memory left at that moment), which says what began the shortage. The setting `diag.heap` (console and settings file, off by default, read at the start) also walks the whole heap every half minute and logs the first corrupt block; for a diagnostic build a commented `CONFIG_HEAP_POISONING_COMPREHENSIVE` line of `sdkconfig.defaults` adds guard bytes to every allocation, at the price of internal RAM and CPU. A search of Wi-Fi networks that gets no answer is let go after 15 s (`ScanHandoff::give_up`), so a stalled radio never leaves the page on "searching".

The Wi-Fi sampling task also writes the times of a start (`timeline:` lines: the address, the first answer of the server) and, when the address appears, asks the reading link for a turn at once (`net::wake`).

## Spoken messages

With the sound on and *spoken messages* on (both settings of the screen; spoken messages are off from the factory), an alarm, a question, a cut in the chain of batteries and a low battery play
`/armor-audio/<language>/<event>.wav` of the microSD card instead of the beeps (16 kHz, one channel, 16 bits, at most 512 KB). `tools/make_voice_messages.py` writes the files:

```
python tools/make_voice_messages.py --tts "<the text-to-speech command>" --out card
```

The command reads a sentence from its standard input, takes the language from `ARMOR_VOICE_LANGUAGE` and writes a WAVE file (ARMOR-DEVOPS `scripts/voice_engines/tts.py` is one). There is no
Japanese voice: the screen beeps.

### Spoken alarms and spoken orders (`main/voice_config.json`)

The sentences of the spoken messages are not in code: they are in `main/voice_config.json`, in the eight languages, for six events: an alarm, a battery alarm, an inverter alarm, a question,
a cut in the chain of batteries and a low battery. A battery alarm (an alarm of a module or a cell) and an inverter alarm (any other alarm of the level of an alarm) say which one it is; any
other new alarm says only that there is one. The switch is the existing *spoken messages* (off from the factory) and the volume is the volume of the screen. The file holds how often a spoken
alarm is said while it lasts: `speak.repeat` times in all (2 by default, at most 5), `speak.repeat_every_s` seconds apart (60 by default, 15 to 3600); the order "be quiet" holds it until it ends.

The same file lists the orders the screen understands by voice, with their phrases in each language: show the summary, the batteries, the inverters, the alarms, the history, the flow or the
energy; go back; read the alarms; be quiet. The recogniser (Vosk, on the voice engine of the server) runs with a CLOSED grammar: `python tools/make_voice_grammar.py --out grammars` writes
`grammar_<language>.json` from that list, and the engine can only answer with one of those phrases or `[unk]`. What comes back is matched again on the screen (`core/voice_orders.hpp`):
only a text that is exactly one phrase of the list is an order; a close phrase, a phrase of another language or a partial phrase is nothing. No order changes the state of an alarm or a
setting, so none asks for a confirmation or a PIN. `tests/check_voice_config.py` checks that the list is whole (every order has phrases in the eight languages, none is written
twice, every action is a page the screen has, every spoken event exists in the eight languages and is an event of `core/audio_plan.hpp`) and `tests/test_voice_orders.cpp` runs the grammar, the
match and the repeats against the real file.

On the screen the spoken order is off until a person turns on `voice.orders` (Screen section, behind the PIN). A button then appears in the header: a touch records, a second touch or
`listen.max_seconds` ends it (there is no wake word and the microphone is never left open). The recording and the closed list of the language go once to
`POST /api/v1/panel/solar/voice` of the house address (`core/voice_link.hpp`), where `ARMOR_PANEL_VOICE` (off by default) must allow it; the voice gateway writes down which phrase it
heard and the screen decides. An order said while a question or a PIN pad is shown is not taken. With `sound.repeat` on (off by default) a spoken alarm is said again as `speak` sets
it. The file is the one built into the firmware; a copy on the card is not read.

Not verified on a board: recording, sending and playing have not been tried with the codec, a server or a recogniser.
phrases of Japanese and Chinese are written as the words a recogniser of those languages separates with blanks; they have not been tried with a real model.

## The bank and the installation

Both are off by default. With `view.bank` on, the batteries page has a button for the charts of the whole bank: the screen reads the history of every stack and merges them with the rule of
ARMOR-STUDIO (`core/bank_history.hpp`): a step is shown only when every stack said something in it, currents and powers add up, voltage and charge are the mean, temperature and cells the
extremes. With `view.topology` on, the energy flow has a button for the installation of the energy accounting, as `GET /api/v1/energy/topology` tells it (`core/topology_data.hpp`):
inverters with their principal and backup paths, battery groups and the inverters they work with, what is heard and belongs to nothing, and the warnings. It is read only, and the serial
numbers of the answer are not kept. Tried with host tests and the simulator only.
