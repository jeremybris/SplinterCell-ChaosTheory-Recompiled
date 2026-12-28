// Recomp Settings in Versus's own Options, from the main menu and the pause menu alike: on Y, named in the line of buttons
// below the page, as other pages do with X and Y. It opens the settings panel, the one on F10. The page's list has its
// buttons drawn in the menu's files, so none is added there.
#include "common/recomp_menu.h"
#include "kernel/kernel.h"
#include "xdk/hle.h"

using namespace kernel;

static bool IsOptions(uint32_t page) { return R32(page) == 0x3373AC; }  // by its virtual functions

// the texts of the line of buttons. this = the page; A, B, X, Y; ret 16. They are kept as pointers
X86_EXTERN_FUNC(__imp__sub_00137CC0);
X86_FUNC(sub_00137CC0) {
    static const uint32_t text = recomp_menu::Text("Recomp Settings");
    if (IsOptions(ctx.ecx)) W32(ctx.esp + 16, text);
    __imp__sub_00137CC0(ctx, base);
}

// a key on the Options page. this = the page; the key, what happened to it; ret 12
X86_EXTERN_FUNC(__imp__sub_00144240);
X86_FUNC(sub_00144240) {
    constexpr uint32_t kY = 0xCB, kReleased = 3;
    if (IsOptions(ctx.ecx) && R32(ctx.esp + 4) == kY && R32(ctx.esp + 8) == kReleased) recomp_menu::Open();
    __imp__sub_00144240(ctx, base);
}
