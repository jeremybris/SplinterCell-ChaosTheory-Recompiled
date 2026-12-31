// Each map load fades the sounds out twice, in 25 steps with a sleep of 10 ms each and nothing drawn: shorter ones here.
#include "kernel/memory.h"
#include "xdk/hle.h"

using namespace kernel;

// Sleep(ms), ret 4
X86_EXTERN_FUNC(__imp__sub_0001C1E2);
X86_FUNC(sub_0001C1E2) {
    constexpr uint32_t kFade = 0x1FA685;  // where the fade's call returns to
    if (R32(ctx.esp) == kFade) W32(ctx.esp + 4, 2);
    __imp__sub_0001C1E2(ctx, base);
}
