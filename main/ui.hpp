// ARMOR-NODE-SOLAR-HMI - the screen, 1024 x 600, drawn with LVGL 9. It calls nothing of the board: what it shows comes from `State` and what a person does leaves through `Actions`,
// so the simulator on a computer draws the very same screen as the firmware.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "notice_silence.hpp"
#include "voice_link.hpp"
#include "battery_order.hpp"
#include "config_import.hpp"
#include "fw_prepare.hpp"
#include "service_delivery.hpp"
#include "manual_retry.hpp"
#include "web_api.hpp"
#include "web_board.hpp"
#include "pin_gate.hpp"
#include "radio_about.hpp"
#include "server_link.hpp"
#include "order_log.hpp"
#include "service_session.hpp"
#include "solar_data.hpp"
#include "solar_view.hpp"
#include "audio_plan.hpp"
#include "battery_level.hpp"
#include "update_progress.hpp"
#include "wifi_cover.hpp"
#include "write_gate.hpp"

namespace armor::solarhmi::ui {

struct State {
  std::string language = "en";
  std::string version;
  std::string address;            // "" until the screen has one
  Snapshot snapshot;              // the last answer of the server
  Notices notices;                // the battery notices of the server (core/notices_data.hpp); kept with the snapshot while it is not copied again
  bool snapshot_kept = false;     // the source did not copy it again because the screen already holds this answer
  std::uint32_t generation = 0;   // goes up with every new answer, so that the screen knows when to draw again
  Link link = Link::kNever;
  Thresholds limits;
  int alarm_forget_s = 60;        // how long an alarm may be away before its "seen for" time starts again (setting alarm.forget)
  bool server_allows = false;     // the server's switch for battery operations from a screen
  bool account_may = false;       // the server says this account may ask
  bool account_no_pin = false;    // and if not, that only its PIN on the server is missing
  bool orders_on = false;         // the switch of this screen for sending orders to a battery
  // The options of the screen, all off by default, and what runs behind them.
  bool voice_orders = false;      // the spoken order button (setting voice.orders)
  bool spoken_repeat = false;     // spoken alarms are said again (sound.repeat with sound.voice)
  bool view_bank = false;         // the charts of the whole bank (view.bank)
  bool view_topology = false;     // the installation page (view.topology)
  bool alert_silence = false;     // notices may be silenced here (alerts.silence)
  voice::Turn voice;              // the spoken order on its way (core/voice_link.hpp)
  silence::View silence;          // the notice being silenced (core/notice_silence.hpp)
  order::View battery_order;      // the order on its way, or how the last one ended
  bool pin_set = false;
  bool pin_session = false;
  int pin_locked_s = 0;
  bool configured = false;         // a server was set up when the screen started
  int sd_state = 0;                // the microSD card: 0 off, 1 no card, 2 ready
  std::uint64_t sd_total = 0, sd_free = 0;
  bool demo = false;               // a demonstration: made-up readings, DEMO is shown on every page
  std::string update_available;    // the tag of a newer release on GitHub ("v0.0.5"), or ""
  std::string update_state;        // "", "installing", "restarting" or "failed:<reason>"
  long update_look_age_s = -1;     // how long ago GitHub was last asked (-1: not yet)
  std::string update_look_reason;  // why that look failed ("no_answer", "low_memory"...), "" when it worked
  std::string update_latest;       // the latest release GitHub told, "" while none was read
  bool update_checking = false;    // GitHub is being asked now
  battery::State board_battery;                     // the battery of the screen itself (main/battery.hpp)
  std::string server_fw_state, server_fw_version;   // the newer firmware of the ARMOR server (main/server_firmware.hpp)
  std::string wifi_using;                           // "" without a backup network; "main" or "backup"
  std::string wifi_prefer = "auto";                 // the choice of a person (setting wifi.prefer): "auto", "main" or "backup"
  bool refresh_ok = false;                          // the reading link runs (a server is set up and read), so the refresh icon of the header is offered
  cover::Cover cover;                               // the coverage icon of the header: the state and the bars (core/wifi_cover.hpp)
  update_progress::Progress update_progress_now;   // of an install under way, asked from the screen or from the console
  bool web_running = false;        // a server of the web access is answering
  web::State web_state = web::State::kOff;   // what runs of it and, when not everything, why
  bool web_on = false, web_http = true;      // the settings as they are now
  std::string web_fingerprint;     // SHA-256 of its certificate in hexadecimal, or ""
  web::Radio radio;                // the radio chip (ESP32-C6) as last read, with its update (core/radio_update.hpp); state "none" without one
  std::optional<web::Radio> demo_radio;   // while the demonstration runs: its made-up radio, shown beside the real one
};

// One Wi-Fi network found around the screen.
struct WifiNetwork {
  std::string ssid;
  int rssi = -100;       // dBm
  bool secure = true;    // asks for a password
};

// What a settings file of the card would change, as the import page shows it before anything is applied (core/config_import.hpp). No password is in it, only names.
struct ImportView {
  std::string folder;
  std::string error;                  // "" or why it cannot be applied: "needs_passphrase", "wrong_passphrase", "invalid", "refused" (key), "unchanged", "no_card", "no_file"...
  std::string key;
  bool has_secrets = false, restart = false, orders_off = false;
  std::vector<restore::Line> lines;   // each plain setting before and after
  std::vector<std::string> secrets;   // the names of the passwords that change
  std::vector<std::string> unknown, refused, missing;   // left out, the value of now kept: not known here, refused here, not in the file
};

struct Actions {
  std::function<PinResult(const std::string&)> unlock;   // the digits typed; absent: the PIN pad refuses everything
  std::function<void()> lock;
  std::function<void()> diagnostics;                     // present on a board: the System section offers the board check
  std::function<void(bool inverters)> tester;            // the checker of batteries and BMS (false) or of inverters (true), main/tester_ui.cpp; absent: no checker offered
  std::function<void()> touched;                          // any touch, so that an idle session ends
  // The order that resets the counters of a battery (core/battery_order.hpp). Absent, or false: nothing is sent. The switch is refused without the PIN session.
  std::function<bool(bool on)> orders_switch;
  std::function<bool(const std::string& node, int port, const std::string& serial, const std::string& pin, const std::string& op)> order_start;
  std::function<bool(const std::string& serial, const std::string& pin)> order_execute;
  std::function<void()> order_dismiss;
  // The history of the orders that ended, newest first (core/order_log.hpp), shown behind the PIN session from the Equipment section. Absent: no button.
  std::function<std::vector<order::LogEntry>()> order_history;
  // The setup by touch (core/panel_console.hpp: the keys, and that a secret is never given back). Without them the sections of the settings offer no setup.
  std::function<std::string(const std::string& key)> value;
  std::function<bool(const std::string& key, const std::string& text)> apply;   // false: the value was refused, or it could not be saved
  std::function<bool()> save_failed;   // true when the last apply was refused because the flash did not take it
  std::function<void()> restart;
  // The networks around, the strongest first; empty when there are none or the radio is not there. It may take a few seconds. Absent: the Network section offers no search.
  std::function<std::vector<WifiNetwork>()> wifi_scan;
  // The same search made by another task, so that the radio can never hold the drawing task (watchdog.guard, core/screen_watchdog.hpp). Both present: the screen starts it and
  // asks every 200 ms for the answer; absent: the screen calls wifi_scan itself, as it always did. begin returns false while a search is running.
  std::function<bool()> wifi_scan_begin;
  std::function<bool(std::vector<WifiNetwork>& out)> wifi_scan_take;
  // The page waited too long (kScanGiveUpPolls): the search is let go so that the next one can start.
  std::function<void()> wifi_scan_cancel;
  // The light of the glass, 0 to 100. Absent (the simulator): the screen never goes dark.
  std::function<void(int percent)> backlight;
  // The facts of the About page as (word of the label, value). Absent: the page shows only the name, the author and the licences.
  std::function<std::vector<std::pair<std::string, std::string>>()> about;
  std::function<std::vector<radio::Fact>()> radio_about;   // the block of the radio chip on About (core/radio_about.hpp); absent: no block
  // Installs the release that State::update_available names (the screen restarts by itself). Absent: the page offers no button.
  std::function<bool()> update_install;
  // Asks GitHub now (it only looks, nothing is installed). Absent: the page offers no button.
  std::function<bool()> update_check_now;
  // The two application slots; switching to the other one (proved first) and copying the running one into it: "" or why not. Absent: no page of slots.
  std::function<std::vector<web::Slot>()> slots;
  std::function<std::string()> slot_switch;
  std::function<std::string()> slot_copy;
  std::function<std::string()> slot_copy_result;   // "", "copying", "done" or why it failed
  // The page of maintenance: the figures of the board (word, value), the last lines of the log (passwords hidden), the core dump and the reset to the factory state (it restarts).
  std::function<std::vector<std::pair<std::string, std::string>>()> board_figures;
  std::function<std::string()> log_tail;
  std::function<std::size_t()> dump_size;
  std::function<bool()> dump_erase;
  std::function<bool()> factory_reset;
  // The refresh icon of the header (core/manual_retry.hpp): `refresh` asks the link to try the server again now, without the pause between turns, and the radio to join its network again
  // when it has none; `refresh_state` says how that try stands (under way, answered, not answered). Both present and State::refresh_ok: the icon is drawn; absent: no icon.
  std::function<void()> refresh;
  std::function<retry::Phase()> refresh_state;
  // The time for the header as "14:05", or "--:--" while the clock has not been set. Absent: no clock.
  std::function<std::string()> clock;
  // The history of one battery stack for the charts page (GET /api/v1/panel/solar/history): `history_ask` says which stack and how many minutes (the link reads it with its next turn);
  // `history_take` gives what was read, and nothing is copied when the generation it is given is still the current one. Absent: the page offers no charts.
  std::function<void(const std::string& node, const std::string& device, int minutes)> history_ask;
  std::function<HistoryReply(std::uint32_t known_generation)> history_take;
  // The history of the cells of one battery (a module of a stack) for the page of the cell charts (the same route with `module`): `cell_history_ask` says which battery and how many
  // minutes, `cell_history_take` gives what was read and copies nothing when the generation it is given is still the current one. Absent: the cells page offers no cell charts.
  std::function<void(const std::string& node, const std::string& device, int module, int minutes)> cell_history_ask;
  std::function<CellHistoryReply(std::uint32_t known_generation)> cell_history_take;
  // The energy the server counted for the inverters (the energy page): `energy_ask` says which view (an index of energy_ranges()), `energy_take` gives what was read and copies nothing when
  // the generation it is given is still the current one. Absent: the flow page offers no energy page.
  std::function<void(int range)> energy_ask;
  std::function<EnergyReply(std::uint32_t known_generation)> energy_take;
  // Preparing a firmware update of a battery or an inverter from the microSD card, with nothing sent (core/fw_prepare.hpp): the files of the card, reading one (size, SHA-256 and
  // its description; it runs apart, `fw_reading` says where it is) and a line of the record on the card. Absent: no page.
  std::function<fw::Listing(const std::string&)> fw_list;
  std::function<void(const std::string& name)> fw_choose;
  std::function<fw::Reading()> fw_reading;
  std::function<bool(const std::string& line)> fw_record;
  // the card for the screen itself: its settings and log exported to a folder ("" or why not, the folder in the argument), and an image of the screen installed from
  // the card ("" when started), whether a file is such an image, and how the last install from the card went
  std::function<std::string(std::string& folder)> card_export;
  // the same export with the passwords, encrypted with the passphrase typed (only with the PIN and `sd.passwords` on; it runs apart: begin starts it, take gives how it went once)
  std::function<bool(const std::string& passphrase)> export_begin;
  std::function<bool(std::string& folder, std::string& error)> export_take;
  // the files of the card for the page that deletes them: what a folder holds ("" or why not) and deleting one of them, a folder with everything inside (it runs apart:
  // begin gives "" when started, result is "removing", then "done" or the reason). Absent: no page.
  std::function<std::string(const std::string& folder, std::vector<std::pair<std::string, bool>>& entries, bool& more)> card_entries;
  std::function<std::string(const std::string& path)> card_remove;
  std::function<std::string()> card_remove_result;
  std::function<bool(const std::string& path)> card_installable;
  std::function<std::string(const std::string& path)> card_install;
  std::function<std::string()> card_install_result;
  std::function<std::string(std::vector<std::string>& paths)> card_images;   // the images of the screen on the card; "" or why not
  std::function<bool()> server_fw_look;      // asks the ARMOR server for a newer firmware; absent: not offered
  std::function<bool()> server_fw_install;   // downloads and installs it
  std::function<void(sound::Event)> sound;   // the sound of an event, with the settings of now; absent: no speaker
  std::function<int()> microphone;           // the level of the microphone test, 0 to 100, -1 while there is none; absent: no test
  // Spoken orders: a touch of the button starts the recording, or ends it; `voice_config` is main/voice_config.json as it is; `sound_stop` cuts what plays. Absent: no button.
  std::function<void()> voice_touch;
  std::function<void()> voice_dismiss;
  std::function<std::string()> voice_config;
  std::function<void()> sound_stop;
  // Silencing a battery notice, or letting it alert again, with the PIN of the panel account (core/notice_silence.hpp). Absent: no button on the notices.
  std::function<bool(const std::string& id, bool silenced, const std::string& pin)> notice_silence;
  std::function<void()> silence_dismiss;
  // The installation of the energy accounting, read only, as the history of the energy is asked and taken. Absent: no page.
  std::function<void()> topology_ask;
  std::function<TopologyReply(std::uint32_t known_generation)> topology_take;
  // Starts the update of the radio chip from the image of the card (main/radio_ota.hpp): "" when it started, or why not. Absent (a build without the radio): no button.
  std::function<std::string()> radio_update;
  std::function<void()> radio_look;   // reads the card of the update on the microSD card (in a task of its own); absent: no button
  // Settings exported to the card taken back, with the PIN session (core/config_import.hpp): the folders of the exports ("" or why not), reading one with the passphrase typed
  // ("" for a file without passwords; it runs apart: begin starts it, take gives what it found once), applying what was read as a whole ("" applied, "restart" applied and the
  // screen restarts by itself, or why not) and forgetting it. Absent: no button.
  std::function<std::string(std::vector<std::string>& folders)> import_list;
  std::function<bool(const std::string& folder, const std::string& passphrase)> import_begin;
  std::function<bool(ImportView& out)> import_take;
  std::function<std::string()> import_apply;
  std::function<void()> import_forget;
  // The front camera, to read the QR of a battery label and open the page of that battery (main/camera.hpp, main/scan_ui.hpp): on, off (it frees what it holds), its state
  // ("starting", "running", "off", "failed:<why>"), the newest picture (grey, turned left to right) and each text read. Absent (no camera answered at the start): no Scan button.
  std::function<bool()> camera_start;
  std::function<void()> camera_stop;
  std::function<std::string()> camera_state;
  std::function<bool(std::uint32_t& known, std::uint8_t* grey, int width, int height)> camera_picture;
  std::function<bool(std::string& text)> camera_text;
  bool camera_simulated = false;   // a made-up camera (the screen simulator)
  // The battery service mode (main/service_ui.cpp, core/service_session.hpp). `service_settings` gives the switch (service.local) and the figures of the settings file; the book of the
  // sessions is kept across restarts by `service_load` and `service_save`; `service_now` is a monotonic clock in milliseconds, `service_wall` the wall clock (0 while it is not set) and
  // `service_entropy` something unpredictable for the id of a session. Absent (`service_settings`): the screen has no service mode.
  std::function<service::Settings()> service_settings;
  std::function<std::string()> service_load;
  std::function<bool(const std::string&)> service_save;
  std::function<armor::solarhmi::service_delivery::Handover(const std::string&, bool needs_admin)> service_deliver;   // the kept orders towards the server (link.hpp)
  std::function<void(const std::string& user, const std::string& pin)> service_approve;   // an administrator's name and PIN for the orders that need one
  std::function<armor::solarhmi::service_delivery::ApprovalState()> service_approval;
  std::function<std::int64_t()> service_now;
  std::function<std::int64_t()> service_wall;
  std::function<std::uint64_t()> service_entropy;
};

// The settings: a page of their own (a card of state and the six sections) and one page per section, so that nothing is more than two touches away. About, the
// firmware of the equipment, the import of settings (microSD) and the clock view open from a section and go back to it.
enum class Page { kSummary, kBatteries, kCells, kInverters, kAlarms, kSettings, kNetwork, kScreen, kEquipment, kCard, kUpdates, kSystem, kAbout, kHistory, kDetail, kInverterDetail, kAlarmDetail, kFlow, kFirmware, kFiles, kClock, kImport, kOrders, kCellCharts, kEnergy, kTopology };

// The start-up picture: the emblem of the family, the type of node and the version. It goes away by itself after `milliseconds` or at a touch.
void splash(int milliseconds = 3200);
void skip_splash();   // as a touch on it does (the pictures of the simulator)

// Builds the screen on the active display and starts refreshing it twice a second from `state`.
bool start(std::function<State()> state, Actions actions);
// Goes to a page; `battery` is the index of a stack and `module` the number of a battery in it (the cells page).
void show(Page page, std::size_t battery = 0, int module = 1);
// Picks the chart of the charts page (0: voltage ... 6: spread, the order of its tabs), the range (0: 1 h, 1: 6 h, 2: 24 h) and how far it is zoomed in (0 to 3); call before `show(Page::kHistory, battery)`.
void choose_chart(int chart, int range, int zoom_level = 0);
void choose_energy(int view, int tab);   // the view (0 a day, 1 a week, 2 a month) and the figure the energy page shows
void open_pin();
void open_new_pin();                         // the pad of the first PIN, as a screen with a server set up and no PIN opens it
void open_scan();                            // the view that reads a battery label with the camera, as its button does (nothing without Actions::camera_start)
void open_service();                         // the battery service view, as its button in Settings, Equipment does (nothing without Actions::service_settings)
void type_pin(const std::string& digits);   // as if the keys were touched, without pressing OK
void ask(Operation operation);              // the question before an operation on the battery shown by the cells page
void close_overlay();
void show_bank();                            // the charts of the whole bank (setting view.bank)
void ask_silence(std::size_t notice);        // the question before silencing the notice at that place of the list
void answer_silence(bool yes);               // and its answer: the PIN pad, or nothing
void show_order(int step);                   // 0 the port, 1 the serial number, 2 the PIN of the account, 3 where the order stands
void edit(const std::string& key);           // the keyboard, for one field of the settings
void open_choice(const std::string& key);    // opens the drop-down list of a field, when the page shown has it
void scroll_to(int y);                       // moves a page that scrolls (the pictures of the simulator)
void show_inverter_chart();                  // the charts of the first inverter (the pictures of the simulator)
void choose_firmware(const std::string& name);   // as a touch on a file of the firmware page (the pictures of the simulator)
void refresh();

}  // namespace armor::solarhmi::ui
