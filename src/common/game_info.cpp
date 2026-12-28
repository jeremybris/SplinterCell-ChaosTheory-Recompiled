#include <algorithm>
#include <string>

#include "app/app.h"
#include "app/panel.h"
#include "common/hints.h"
#include "common/mouse.h"
#include "common/wide.h"
#include "kernel/kernel.h"

void CtPadInput(int port, input::Pad& pad);  // pad_input.cpp: keyboard and scripted pad

static bool Message(void* hwnd, uint32_t msg, uintptr_t wp, intptr_t lp, intptr_t* result) {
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
    if (app::panel::OptionRow("INVERT MOUSE", mouse::invert_y ? "ON" : "OFF")) {
        mouse::invert_y = !mouse::invert_y;
        app::Save();
    }
}

static void RestoreGameRows() {
    mouse::sensitivity = 100;
    mouse::invert_y = false;
}

static void Init() {
    app::panel::AddRows({"RESOLUTION", DisplayRows, [] { app::g_widescreen = 0; }});
    app::panel::AddRows({"AUDIO MODE", GameRows, RestoreGameRows});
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
                {"widescreen", nullptr, &app::g_widescreen}},
    .load = nullptr,
    .save = nullptr,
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
