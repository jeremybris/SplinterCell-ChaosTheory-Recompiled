#include "common/effects.h"

#include <algorithm>
#include <iterator>
#include <string>

#include "app/app.h"
#include "app/panel.h"

namespace effects {

namespace {

constexpr uint32_t kSizes[] = {0, 512, 1024, 2048, 4096, 8192};
constexpr uint32_t kDistances[] = {1, 2, 4, 8};

template <size_t N>
uint32_t Next(const uint32_t (&values)[N], uint32_t now, int step) {
    const auto at = std::find(std::begin(values), std::end(values), now);
    return values[app::panel::Wrap(at == std::end(values) ? 0 : int(at - std::begin(values)), step, int(N))];
}

void Switch(const char* label, bool& on) {
    if (!app::panel::OptionRow(label, on ? "ON" : "OFF")) return;
    on = !on;
    app::Save();
}

void Rows() {
    using app::panel::OptionRow;
    std::string text = shadow_resolution ? std::to_string(shadow_resolution) + "x" + std::to_string(shadow_resolution) : "AUTO";
    if (shadow_resolution == 512) text += " (XBOX)";
    if (int step = OptionRow("SHADOW RESOLUTION", text.c_str())) {
        shadow_resolution = Next(kSizes, shadow_resolution, step);
        app::Save();
    }
    text = std::to_string(shadow_distance) + "x";
    if (int step = OptionRow("SHADOW DISTANCE", text.c_str())) {
        shadow_distance = Next(kDistances, shadow_distance, step);
        app::Save();
    }
    if (OptionRow("SHADOW FILTER", shadow_filter >= 3 ? "SM3 SOFT" : "SM1.1")) {
        shadow_filter = shadow_filter >= 3 ? 1 : 3;
        app::Save();
    }
    static const char* const kOcclusion[] = {"OFF", "SSAO", "GTAO"};
    if (int step = OptionRow("AMBIENT OCCLUSION", kOcclusion[std::min(ambient_occlusion, 2u)])) {
        ambient_occlusion = uint32_t(app::panel::Wrap(int(ambient_occlusion), step, 3));
        app::Save();
    }
    if (OptionRow("SHADER MODEL", shader_model >= 3 ? "3.0" : "1.1")) {
        shader_model = shader_model >= 3 ? 1 : 3;
        app::Save();
    }
    if (shader_model < 3) return;
    Switch("HDR RENDERING", hdr_rendering);
    if (hdr_rendering) Switch("TONE MAPPING", tone_mapping);
}

void SmoothRow() { Switch("SMAA", smaa); }

void ViewRow() {
    std::string text = std::to_string(fov);
    if (fov == kFovOwn) text += " (DEFAULT)";
    if (int step = app::panel::OptionRow("FIELD OF VIEW", text.c_str())) {
        fov = uint32_t(app::panel::StepRange(int(fov), int(kFovMin), int(kFovMax), 5, step));
        app::Save();
    }
}

}  // namespace

void AddRows() {
    app::panel::AddRows({"RESOLUTION", ViewRow, [] { fov = kFovOwn; }});
    app::panel::AddRows({"MSAA", SmoothRow, [] { smaa = false; }});
    app::panel::AddRows({"ANISOTROPIC FILTERING", Rows, [] {
                             shadow_resolution = 0;
                             shadow_distance = shadow_filter = shader_model = 1;
                             ambient_occlusion = 0;
                             hdr_rendering = tone_mapping = true;
                         }});
}

void Check() {
    if (std::find(std::begin(kSizes), std::end(kSizes), shadow_resolution) == std::end(kSizes)) shadow_resolution = 0;
    if (std::find(std::begin(kDistances), std::end(kDistances), shadow_distance) == std::end(kDistances)) shadow_distance = 1;
    shadow_filter = shadow_filter >= 3 ? 3 : 1;
    shader_model = shader_model >= 3 ? 3 : 1;
    ambient_occlusion = std::min(ambient_occlusion, 2u);
    fov = std::clamp(fov, kFovMin, kFovMax);
}

}  // namespace effects
