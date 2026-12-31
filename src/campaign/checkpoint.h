#pragma once

#include <cstdint>
#include <string>

#include "xdk/hle.h"

// The solo missions' last checkpoint, kept with the profile and offered in the main menu.
namespace checkpoint {
void Saved(X86Context& ctx, uint32_t engine, uint32_t path);  // the engine wrote a save there, 16-bit text
bool Kept(X86Context& ctx, uint32_t menus);                   // the menus' profile has one
bool Continue(X86Context& ctx, uint32_t menus);               // starts it
bool Travel(X86Context& ctx, uint32_t menus, const std::string& map, const std::string& save = "");
bool Now(X86Context& ctx, void (*before)() = nullptr);        // makes one, after before(); false where the game does not allow saving
void QuickSave(X86Context& ctx);                             // makes one now, where the game allows saving
uint32_t Player();                                            // of a solo mission under way, else 0
void QuickLoad(X86Context& ctx);                             // back to the last one
}  // namespace checkpoint
