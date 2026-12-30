#pragma once
#include <cstdint>

namespace mouse_modes {
uint32_t Player();                  // the controller of the player at this machine, 0 before a level
uint32_t Now(uint32_t controller);  // how far the mouse turns the view just now, percent of the sensitivity
}
