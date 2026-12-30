#pragma once
// What the panel offers of EnhancedSCCT, a mod of the PC game. All three programs keep the settings, the campaign acts on them.
#include <cstdint>

namespace enhanced {

inline bool random_locks = true;      // each lock wants other moves every time it is picked
inline bool all_missions = false;     // the load game page lists every mission
inline bool show_hud = true;
inline bool goggle_border = true;     // the rim of the goggles around night, thermal and EMF vision
inline uint32_t stick_speed = 100;    // percent, of looking around with the stick
constexpr uint32_t kStickMin = 10, kStickMax = 400;

void AddRows();
void Check();

}  // namespace enhanced
