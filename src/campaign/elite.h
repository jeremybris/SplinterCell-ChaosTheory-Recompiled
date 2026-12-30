#pragma once
#include "xdk/hle.h"

// ELITE, a fourth difficulty for the solo missions after EnhancedSCCT's: Expert, nothing but the launcher to start with, no
// ammunition lying about, and no saving but once at each medical kit.
namespace elite {
bool On();                                    // the solo mission under way is played on it
void Tick(X86Context& ctx, uint32_t player);  // each update, on the game's thread; player: of a solo mission under way, else 0
}  // namespace elite
