// ARMOR-NODE-SOLAR-HMI host tests - the history and the flow of energy for the web access: the query is read strictly, a missing value stays null and nothing is guessed.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <string>

#include "check.hpp"
#include "web_api.hpp"
#include "web_history.hpp"
#include "web_solar.hpp"

using namespace armor::solarhmi;

int main() {
  CHECK(web::route_of("/api/v1/history?node=a&device=b&minutes=60") == web::Route::kHistory);

  // the query: decoded, and refused when it is not clean
  CHECK(web::query_value("/api/v1/history?node=solar-1&device=pylon%201&minutes=60", "node") == "solar-1");
  CHECK(web::query_value("/api/v1/history?node=solar-1&device=pylon%201&minutes=60", "device") == "pylon 1");
  CHECK(web::query_value("/api/v1/history?device=a+b", "device") == "a b");
  CHECK(web::query_value("/api/v1/history?device=a%0Ab", "device").empty());   // a control character
  CHECK(web::query_value("/api/v1/history?device=a%4", "device").empty());     // half an escape
  CHECK(web::query_value("/api/v1/history?device=a%zzb", "device").empty());
  CHECK(web::query_value("/api/v1/history?nodes=x", "node").empty());
  CHECK(web::query_value("/api/v1/history", "node").empty());
  CHECK(web::query_value("/api/v1/history?device=" + std::string(65, 'a'), "device").empty());
  CHECK(web::history_minutes("/api/v1/history?minutes=1440") == 1440);
  CHECK(web::history_minutes("/api/v1/history?minutes=43200") == 43200);
  CHECK(web::history_minutes("/api/v1/history?minutes=61") == 0);       // only the ranges offered
  CHECK(web::history_minutes("/api/v1/history?minutes=-60") == 0);
  CHECK(web::history_minutes("/api/v1/history?minutes=999999") == 0);
  CHECK(web::history_minutes("/api/v1/history") == 0);

  // the answer: the series present, numbers, and null for a gap
  History history;
  history.node = "solar-1";
  history.device = "pylon-1";
  history.minutes = 60;
  HistoryPoint first;
  first.t_ms = 1000;
  first.v[static_cast<std::size_t>(Metric::kSoc)] = 80.5;
  HistoryPoint second;
  second.t_ms = 2000;
  history.points = {first, second};
  const std::string text = web::history_json(history, "ok");
  armor::json::Value document;
  CHECK(armor::json::parse(text, document));
  CHECK(document.string_or("state", "") == "ok" && document.string_or("device", "") == "pylon-1");
  const armor::json::Value* present = document.get("present");
  CHECK(present != nullptr && present->items.size() == 1 && present->items[0].text == "soc");
  const armor::json::Value* points = document.get("points");
  CHECK(points != nullptr && points->items.size() == 2);
  CHECK(text.find("\"v\":[null,null,null,80.5,") != std::string::npos);
  CHECK(text.find("80.5") == text.rfind("80.5"));   // the second point holds no value at all
  const std::string loading = web::history_json(History{}, "loading");
  CHECK(loading.find("\"state\":\"loading\"") != std::string::npos && loading.find("\"points\":[]") != std::string::npos);

  // the flow: numbers where the server gives them, null where it does not
  Snapshot snapshot;
  snapshot.totals.pv_w = 1500.0;
  snapshot.totals.battery_w = -300.0;
  armor::json::Writer w;
  w.begin_object();
  web::solar_view(w, snapshot, "en");
  w.end_object();
  const std::string view = w.str();
  CHECK(view.find("\"flow\":{\"pv_w\":1500,\"load_w\":null,\"battery_w\":-300,\"grid_w\":null,\"soc\":null}") != std::string::npos);

  {   // the glass and the web say the same of the same data and the same limits: every alarm of one is in the other
    Snapshot snapshot;
    Battery battery;
    battery.node = "solar-1";
    battery.device = "stack-1";
    Module module;
    module.n = 1;
    module.present = true;
    module.soc_percent = 30;
    battery.stack.push_back(module);
    snapshot.batteries.push_back(battery);
    Thresholds owner;
    owner.soc_low_percent = 40;
    for (const Thresholds& limits : {Thresholds{}, owner}) {
      armor::json::Writer w;
      w.begin_object();
      web::solar_view(w, snapshot, "en", limits);
      w.end_object();
      armor::json::Value said;
      CHECK(armor::json::parse(w.str(), said));
      const armor::json::Value* view = said.get("view");
      const armor::json::Value* alarms = view != nullptr ? view->get("alarms") : nullptr;
      CHECK(alarms != nullptr && alarms->items.size() == alarms_of(snapshot, limits).size());
    }
    CHECK(alarms_of(snapshot, owner).size() > alarms_of(snapshot, Thresholds{}).size());   // the limit of the owner changes both
  }
  FINISH("web_history");
}
