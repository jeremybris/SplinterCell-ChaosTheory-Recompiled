#include "common/enhanced.h"

#include <algorithm>
#include <string>

#include "app/app.h"
#include "app/panel.h"
#include "common/mouse.h"

namespace enhanced {

namespace {

void Switch(const char* label, bool& on) {
    if (!app::panel::OptionRow(label, on ? "ON" : "OFF")) return;
    on = !on;
    app::Save();
}

void HudRows() {
    Switch("SHOW HUD", show_hud);
    Switch("GOGGLE BORDER", goggle_border);
}

void PlayRows() {
    const std::string speed = std::to_string(stick_speed) + "%";
    if (const int step = app::panel::OptionRow("CONTROLLER SENSITIVITY", speed.c_str())) {
        stick_speed = uint32_t(std::clamp(int(stick_speed) + step * 10, int(kStickMin), int(kStickMax)));
        app::Save();
    }
    Switch("CHECKPOINTS AT OBJECTIVES", objective_checkpoints);
    Switch("RANDOM LOCK COMBINATIONS", random_locks);
    Switch("UNLOCK ALL MISSIONS", all_missions);
}

}  // namespace

void AddRows() {
    app::panel::AddRows({"RESOLUTION", HudRows, [] { show_hud = goggle_border = true; }});
    app::panel::AddRows({"AUDIO MODE", PlayRows, [] {
                             stick_speed = 100;
                             random_locks = true;
                             objective_checkpoints = false;
                             all_missions = false;
                         }});
    if (g_versus) g_versus();
}

void Check() {
    stick_speed = std::clamp(stick_speed, kStickMin, kStickMax);
    for (uint32_t* percent : {&mouse::mercenary, &mouse::zoomed, &mouse::cameras}) *percent = std::clamp(*percent, 10u, 500u);
}

}  // namespace enhanced
