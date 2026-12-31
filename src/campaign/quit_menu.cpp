// QUIT GAME, a last row on the game mode screen and in the main menu: ends the program as closing its window does.
// Above it in the main menu, LAST CHECKPOINT while the profile has one.
#include <cstdlib>

#include "app/app.h"
#include "campaign/checkpoint.h"
#include "common/recomp_menu.h"
#include "core/log.h"
#include "kernel/kernel.h"
#include "xdk/hle.h"

using namespace kernel;

namespace {

constexpr uint32_t kChosen = 0x90, kShown = 0x8E;  // of a list: the row chosen, 16 bits, and how many rows it shows, 8 bits
constexpr uint32_t kGameModeList = 0x4BC348, kMainList = 0x4BECFC;  // their names
struct Row {
    uint32_t list = 0, number = 0;
};
Row g_mode, g_main, g_checkpoint;  // ours, the game's own are above them

Row AddRow(X86Context& ctx, uint32_t panel, uint32_t name, uint32_t caption) {
    const uint32_t list = panel ? CallGuest(ctx, 0x1453A0, {panel, name}) : 0;
    if (!list) return {};
    ctx.ecx = list;
    const uint32_t number = CallGuest(ctx, 0x248B9E, {caption, 0});
    G<uint8_t>(list + kShown) = uint8_t(number + 1);
    ctx.ecx = list;
    CallGuest(ctx, 0x246533, {});  // lays the list out
    return {list, number};
}

uint32_t QuitCaption() {
    static const uint32_t caption = recomp_menu::Text("QUIT GAME");
    return caption;
}

// event: +8 the control
bool Chosen(uint32_t event, const Row& row) {
    return event && row.list && R32(event + 8) == row.list && G<uint16_t>(row.list + kChosen) == row.number;
}

void Quit() {
    LOGI("menu: quit game chosen");
    app::Quit();
}

}  // namespace

// this = the menus: sets up the first ones and fills the game mode list
X86_EXTERN_FUNC(__imp__sub_00131933);
X86_FUNC(sub_00131933) {
    const uint32_t menus = ctx.ecx;
    __imp__sub_00131933(ctx, base);
    const uint32_t result = ctx.eax;
    if (result & 0xFF) g_mode = AddRow(ctx, R32(menus + 0x1A64), kGameModeList, QuitCaption());
    ctx.eax = result;
}

// a control of the game mode screen was chosen. ret 4
X86_EXTERN_FUNC(__imp__sub_0013308B);
X86_FUNC(sub_0013308B) {
    if (!Chosen(R32(ctx.esp + 4), g_mode)) return __imp__sub_0013308B(ctx, base);
    Quit();  // the game would take any row after the third for Credits
    Return(ctx, 0, 1);
}

// this = the main menu: fills its list the first time, +14 says that it has. +1C its panel
X86_EXTERN_FUNC(__imp__sub_00145A10);
X86_FUNC(sub_00145A10) {
    const uint32_t menu = ctx.ecx;
    const bool filled = G<uint8_t>(menu + 0x14);
    __imp__sub_00145A10(ctx, base);
    const uint32_t result = ctx.eax;
    if (!filled && G<uint8_t>(menu + 0x14)) {
        static const uint32_t caption = recomp_menu::Text("LAST CHECKPOINT");
        g_checkpoint = checkpoint::Kept(ctx, R32(menu + 0x10)) ? AddRow(ctx, R32(menu + 0x1C), kMainList, caption) : Row{};
        g_main = AddRow(ctx, R32(menu + 0x1C), kMainList, QuitCaption());
    }
    ctx.eax = result;
}

// a control of the main menu was chosen; the game does nothing for a row it doesn't know. ret 4
X86_EXTERN_FUNC(__imp__sub_001457B3);
X86_FUNC(sub_001457B3) {
    if (Chosen(R32(ctx.esp + 4), g_main)) Quit();
    const char* level = std::getenv("CT_LEVEL");  // for tests: any row starts that map
    const bool test = level && *level;
    if (test || Chosen(R32(ctx.esp + 4), g_checkpoint)) {
        const X86Context kept = ctx;
        ctx.esp = (ctx.esp - 0x40) & ~0xFu;
        if (test) checkpoint::Travel(ctx, R32(kept.ecx + 8), level);
        else checkpoint::Continue(ctx, R32(kept.ecx + 8));
        ctx = kept;
    }
    __imp__sub_001457B3(ctx, base);
}
