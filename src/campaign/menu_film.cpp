// The menus over their background film at the full frame rate. The game draws them only when the film's next frame is due,
// 30 times a second at best, and a frame that comes late holds up the menu with it.
#include "xdk/hle.h"

using namespace kernel;

constexpr uint32_t kDrawAsks = 0x169E6E;  // where the drawing of a view asks, to skip it

// BinkWait: whether a film's next frame is still to come. ret 4
X86_EXTERN_FUNC(__imp__sub_00443C20);
X86_FUNC(sub_00443C20) {
    if (R32(ctx.esp) == kDrawAsks) return Return(ctx, 0, 1);  // draw: the runtime's BinkDoFrame keeps the picture until then
    __imp__sub_00443C20(ctx, base);
}
