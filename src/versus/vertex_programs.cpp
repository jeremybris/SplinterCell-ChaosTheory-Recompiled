// Versus writes a few of its vertex programs itself, one for each set of options, when it first draws with one, and lets go
// of them at every map's load. The one its maps were seen to use is made as soon as there is a device and after each load,
// so the shaders listed for it are built ahead too. The others are still made when first drawn.
#include "kernel/memory.h"
#include "xdk/hle.h"

using namespace kernel;

namespace {

// device: +46A8 Direct3D's, 0 before there is one, +30CC8 the programs, 16 by their options
constexpr uint32_t kReady = 0x46A8, kPrograms = 0x30CC8;
constexpr uint32_t kMake = 0x679D0, kDevice = 0x110;  // (what draws, options); what draws: its device
constexpr uint32_t kSeen[] = {4};

void Make(X86Context& ctx, uint32_t device) {
    if (!R32(device + kReady)) return;
    static const uint32_t draws = mem::AllocSystem(kDevice + 4);
    W32(draws + kDevice, device);
    const X86Context kept = ctx;
    ctx.esp = (ctx.esp - 0x40) & ~0xFu;
    for (const uint32_t options : kSeen)
        if (!R32(device + kPrograms + 4 * options)) CallGuest(ctx, kMake, {draws, options});
    ctx = kept;
}

}  // namespace

// SetRes. this = the device
X86_EXTERN_FUNC(__imp__sub_0004D5D0);
X86_FUNC(sub_0004D5D0) {
    const uint32_t device = ctx.ecx;
    __imp__sub_0004D5D0(ctx, base);
    if (ctx.eax) Make(ctx, device);
}

// Flush. this = the device
X86_EXTERN_FUNC(__imp__sub_0004C8C0);
X86_FUNC(sub_0004C8C0) {
    const uint32_t device = ctx.ecx;
    __imp__sub_0004C8C0(ctx, base);
    Make(ctx, device);
}
