#pragma once
#include "xdk/hle.h"

namespace menu_mouse {
// each update of the first player's input, on the game's thread; player: 0 while a menu has the input
void Tick(X86Context& ctx, uint32_t engine, uint32_t viewport, uint32_t player);
// what the game marks as a menu but plays with the stick, such as a keypad, a lock or the list of what can be done here
bool AtWork(uint32_t player, uint32_t flags);  // its +398
}  // namespace menu_mouse
