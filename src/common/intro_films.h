// The films shown between starting the game and its main menu, which are skipped. The others play as before.
#pragma once
#include <cstdint>
#include <initializer_list>
#include <string>

#include "xdk/hle.h"

namespace intro_films {

inline bool Is(uint32_t name, std::initializer_list<const char*> films) {  // name: 16-bit characters, maybe with a path
    std::string film;
    for (uint32_t c; name && film.size() < 260 && (c = kernel::G<uint16_t>(name)); name += 2)
        film = c == '\\' || c == '/' ? std::string() : film + char(c < 0x80 ? c | (c >= 'A' && c <= 'Z' ? 0x20 : 0) : '?');
    for (const char* f : films)
        if (film == f) return true;
    return false;
}

}  // namespace intro_films
