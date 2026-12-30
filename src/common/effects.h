#pragma once
// The picture options the panel offers beside the runtime's own: the campaign's and co-op's shadows, ambient occlusion,
// shader model 3 and field of view. All three programs keep them, src/campaign/effects.cpp and view_angle.cpp act on them.
#include <cstdint>

namespace effects {

inline uint32_t shadow_resolution = 0;  // the shadow map's edge in texels; 0 follows the render resolution, 512 is the console's
inline uint32_t shadow_distance = 1;    // lights and their shadows go out this many times further away
inline uint32_t shadow_filter = 1;      // 1 the console's blur of shadow edges, 3 the PC game's shader model 3 filter
inline uint32_t ambient_occlusion = 0;  // 0 off, 1 SSAO, 2 GTAO
inline uint32_t shader_model = 1;       // 3 the PC game's lighting: the two below
inline bool hdr_rendering = true;
inline bool tone_mapping = true;
inline bool smaa = false;  // smooths edges in the picture, before the HUD is over it
inline uint32_t fov = 75;  // degrees across a 4:3 screen, the game's own is 75

constexpr uint32_t kFovMin = 45, kFovMax = 140, kFovOwn = 75;

inline void (*g_start)() = nullptr;  // set by the program that draws them

void AddRows();
void Check();  // values from a settings file

}  // namespace effects
