#pragma once
#include <cstdint>

// The settings panel from the games' own Options menus
namespace recomp_menu {
uint32_t Text(const char* ascii);  // a guest address of it in UTF-16, one of its own for each call
void Open();
}  // namespace recomp_menu
