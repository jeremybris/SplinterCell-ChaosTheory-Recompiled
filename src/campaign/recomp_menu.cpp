// RECOMP SETTINGS, a last row in the game's own Options, from the main menu and the pause menu alike. It opens the settings
// panel, the one on F10.
#include "common/recomp_menu.h"
#include "kernel/kernel.h"
#include "xdk/hle.h"

using namespace kernel;

namespace {

constexpr uint32_t kChosen = 0x90, kShown = 0x8E;  // of a list: the row chosen, 16 bits, and how many rows it shows, 8 bits
uint32_t g_row = 0;                                // ours, the game's own are above it

}  // namespace

// this = the options menus: fills the list of the first one, at +28
X86_EXTERN_FUNC(__imp__sub_00143BA6);
X86_FUNC(sub_00143BA6) {
    const uint32_t list = R32(ctx.ecx + 0x28);
    __imp__sub_00143BA6(ctx, base);
    if (!list) return;
    static const uint32_t caption = recomp_menu::Text("RECOMP SETTINGS");
    ctx.ecx = list;
    g_row = CallGuest(ctx, 0x248B9E, {caption, 0});  // adds a row, returns its number
    G<uint8_t>(list + kShown) = uint8_t(g_row + 1);
    ctx.ecx = list;
    CallGuest(ctx, 0x246533, {});  // lays the list out
}

// a control of these menus was chosen. this = the same + 8; the event: +4 the control's name, +8 the control. ret 4
X86_EXTERN_FUNC(__imp__sub_00143E19);
X86_FUNC(sub_00143E19) {
    const uint32_t list = R32(ctx.ecx + 0x20), control = R32(R32(ctx.esp + 4) + 8);
    if (list && control == list && g_row && G<uint16_t>(list + kChosen) == g_row) recomp_menu::Open();
    __imp__sub_00143E19(ctx, base);  // does nothing for a row it doesn't know, but says that the button was taken
}
