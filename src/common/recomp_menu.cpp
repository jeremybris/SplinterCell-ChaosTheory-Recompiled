#include "common/recomp_menu.h"

#include <cstring>

#include "app/panel.h"
#include "core/log.h"
#include "kernel/kernel.h"
#include "kernel/memory.h"

uint32_t recomp_menu::Text(const char* ascii) {
    const uint32_t size = uint32_t(std::strlen(ascii)) + 1, text = mem::AllocSystem(size * 2);
    for (uint32_t i = 0; i < size; i++) kernel::G<uint16_t>(text + i * 2) = uint8_t(ascii[i]);
    return text;
}

void recomp_menu::Open() {
    LOGI("options: recomp settings opened");
    app::panel::Open();
}
