#include <algorithm>
#include <string>

#include <toml++/toml.hpp>

#include "app/app.h"
#include "app/panel.h"
#include "common/effects.h"
#include "common/enhanced.h"
#include "common/hints.h"
#include "common/keys.h"
#include "common/mouse.h"
#include "common/wide.h"
#include "kernel/kernel.h"

void CtPadInput(int port, input::Pad& pad);  // pad_input.cpp: keyboard and scripted pad

static bool Message(void* hwnd, uint32_t msg, uintptr_t wp, intptr_t lp, intptr_t* result) {
    constexpr uint32_t kKeyFirst = 0x100, kKeyLast = 0x109;  // WM_KEYDOWN on: the key is for the CONTROLS tab
    if (keys::Capturing() && msg >= kKeyFirst && msg <= kKeyLast) {
        *result = 0;
        return true;
    }
    return app::panel::Message(hwnd, msg, wp, lp, result) || mouse::Message(msg, lp, result);
}

static void Ui(double fps) {
    hints::Draw();
    app::panel::Draw(fps);
}

static void DisplayRows() {
    static const char* const kNames[] = {"AUTO", "ON", "OFF"};
    if (int step = app::panel::OptionRow("WIDESCREEN", kNames[app::g_widescreen < 3 ? app::g_widescreen : 0])) {
        app::g_widescreen = uint32_t(app::panel::Wrap(int(app::g_widescreen), step, 3));
        app::Save();
    }
}

// the panel's rows for this game
static void GameRows() {
    std::string speed = std::to_string(mouse::sensitivity) + "%";
    if (int step = app::panel::OptionRow("MOUSE SENSITIVITY", speed.c_str())) {
        mouse::sensitivity = uint32_t(std::clamp(int(mouse::sensitivity) + step * 10, 10, 500));
        app::Save();
    }
    std::string vertical = std::to_string(mouse::vertical) + "%";
    if (int step = app::panel::OptionRow("MOUSE UP AND DOWN", vertical.c_str())) {
        mouse::vertical = uint32_t(std::clamp(int(mouse::vertical) + step * 10, 10, 300));
        app::Save();
    }
    if (app::panel::OptionRow("INVERT MOUSE", mouse::invert_y ? "ON" : "OFF")) {
        mouse::invert_y = !mouse::invert_y;
        app::Save();
    }
}

static void RestoreGameRows() {
    mouse::sensitivity = mouse::vertical = 100;
    mouse::invert_y = false;
}

static void LoadKeys(const void* table) {
    const auto& t = *static_cast<const toml::table*>(table);
    effects::Check();
    enhanced::Check();
    mouse::vertical = std::clamp(mouse::vertical, 10u, 300u);
    for (uint32_t i = 0; i < keys::kActions; i++)
        if (const auto names = t[std::string("key_") + keys::Id(i)].value<std::string>()) keys::SetText(i, *names);
}

static void SaveKeys(void* table) {
    auto& t = *static_cast<toml::table*>(table);
    for (uint32_t i = 0; i < keys::kActions; i++) t.insert_or_assign(std::string("key_") + keys::Id(i), keys::Text(i));
}

static void Init() {
    app::panel::AddRows({"RESOLUTION", DisplayRows, [] { app::g_widescreen = 0; }});
    effects::AddRows();
    app::panel::AddRows({"AUDIO MODE", GameRows, RestoreGameRows});
    enhanced::AddRows();
    keys::AddTab();
    if (effects::g_start) effects::g_start();
}

// what the runtime asks of the game; strings must be set, hooks may stay null
const app::GameInfo app::kGame = {
    .title = L"Splinter Cell: Chaos Theory",  // window and splash
    .short_title = L"Chaos Theory",           // message boxes
    .name = L"SplinterCellCT",                // window classes, crash dumps, handover event
    .log = "splintercellct",                  // log file prefix
    .settings = "settings.toml",              // settings file beside the exe
    .splash = L"splash",                      // optional splash.png or splash.bmp beside the exe
    .missing = L"Put the game in the assets folder: its disc image (.iso), or default.xbe, sc3.xbe and sc3_adv.xbe with "
               L"the game's folders beside them.",
    // each recompiled xbe and its exe, for title launches
    .images = {{"default.xbe", "SplinterCellCT"}, {"sc3.xbe", "SplinterCellCT_Campaign"},
               {"sc3_adv.xbe", "SplinterCellCT_Versus"}},
    .options = {{"mouse_sensitivity", nullptr, &mouse::sensitivity}, {"mouse_invert_y", &mouse::invert_y, nullptr},
                {"mouse_vertical", nullptr, &mouse::vertical},
                {"versus_mouse_mercenary", nullptr, &mouse::mercenary},
                {"versus_mouse_zoomed", nullptr, &mouse::zoomed},
                {"versus_mouse_cameras", nullptr, &mouse::cameras},
                {"enhanced_versus", &enhanced::versus_rules, nullptr},
                {"widescreen", nullptr, &app::g_widescreen},
                {"field_of_view", nullptr, &effects::fov},
                {"shadow_resolution", nullptr, &effects::shadow_resolution},
                {"shadow_distance", nullptr, &effects::shadow_distance},
                {"shadow_filter", nullptr, &effects::shadow_filter},
                {"ambient_occlusion", nullptr, &effects::ambient_occlusion},
                {"shader_model", nullptr, &effects::shader_model},
                {"hdr_rendering", &effects::hdr_rendering, nullptr},
                {"tone_mapping", &effects::tone_mapping, nullptr},
                {"smaa", &effects::smaa, nullptr},
                {"show_hud", &enhanced::show_hud, nullptr},
                {"goggle_border", &enhanced::goggle_border, nullptr},
                {"stick_sensitivity", nullptr, &enhanced::stick_speed},
                {"random_lock_combinations", &enhanced::random_locks, nullptr},
                {"objective_checkpoints", &enhanced::objective_checkpoints, nullptr},
                {"unlock_all_missions", &enhanced::all_missions, nullptr}},
    .load = LoadKeys,
    .save = SaveKeys,
    .init = Init,
    .loaded = nullptr,
    .window = mouse::Start,
    .message = Message,       // window messages first; true takes one
    .ui = Ui,                 // ImGui drawing each frame: hints, the settings panel on F10
    .pad = CtPadInput,        // keyboard as port 0, scripted pad
    .rumble = nullptr,
    .max_fps = 60,  // the games' own clock; let run faster they drift to 65 with a frame of 7 ms every eighth or so
    .frame_aspect = wide::FrameAspect,
};
