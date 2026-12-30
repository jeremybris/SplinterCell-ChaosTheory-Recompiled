// Mouse look in the campaign and co-op, sent after UXboxViewport::UpdateInput on the game thread: the counts go to
// UEngine::InputEvent as IK_MouseX and IK_MouseY axis events, as the PC viewport sends them. The disc's own default user ini
// still binds them (MouseX=Axis aMouseX Speed=0.001).
#include <cstdlib>
#include <cstring>

#include "campaign/menu_mouse.h"
#include "common/keys.h"
#include "common/mouse.h"
#include "core/log.h"
#include "xdk/hle.h"

using namespace kernel;

namespace {

// viewport: +0x18 client, +0x30 the player; client: +0x28 engine, +0x2C viewports
constexpr uint32_t kClient = 0x18, kPlayer = 0x30, kEngine = 0x28, kViewports = 0x2C;
// player: +0x398 flags. 0x10 is set in the pause and main menus and the briefing, 0x40 in the main menu, 0x20 and 0x40
// in the OPSAT; all are clear in play
constexpr uint32_t kFlags = 0x398, kMenuFlags = 0x70, kPaused = 0x10;
constexpr uint32_t kInputEvent = 0x7C;   // engine vtable: InputEvent(viewport, key, action, delta)
constexpr uint32_t kMouseX = 0xE4, kMouseY = 0xE5, kAxis = 4;
// at 100 percent 0.04 degrees a count: the game turns 0.1095 degrees a count sideways and 0.0682 up and down
constexpr float kYaw = 0.04f / 0.1095f, kPitch = 0.04f / 0.0682f;

void Event(X86Context& ctx, uint32_t engine, uint32_t viewport, uint32_t key, float delta) {
    uint32_t d;
    std::memcpy(&d, &delta, 4);
    ctx.ecx = engine;
    CallGuest(ctx, R32(R32(engine) + kInputEvent), {viewport, key, kAxis, d});
}

}  // namespace

X86_EXTERN_FUNC(__imp__sub_0002449E);
X86_FUNC(sub_0002449E) {
    const uint32_t viewport = ctx.ecx;
    __imp__sub_0002449E(ctx, base);
    const uint32_t client = R32(viewport + kClient);
    const uint32_t engine = client ? R32(client + kEngine) : 0;
    const uint32_t list = client ? R32(client + kViewports) : 0;
    if (!engine || !list || R32(list) != viewport) return;  // split screen: the first player has the mouse
    const uint32_t player = R32(viewport + kPlayer);
    const uint32_t flags = player ? R32(player + kFlags) : ~0u;
    static uint32_t told = 1;
    if (flags != told) {
        told = flags;
        LOGI("mouse: player %08X flags %X, %s", player, flags, flags & kMenuFlags ? "a menu" : "in play");
    }
    const uint32_t kept = ctx.esp;
    ctx.esp = (kept - 0x80) & ~0xFu;
    const bool menu = !player || (flags & kPaused) || ((flags & kMenuFlags) && !menu_mouse::AtWork(player, flags));
    menu_mouse::Tick(ctx, engine, viewport, menu ? 0 : player);
    ctx.esp = kept;
    if (menu) return;
    mouse::Looked();
    if (keys::Now().keypad) return;  // it has the mouse
    float dx, dy;
    mouse::Take(dx, dy);
    const float scale = float(mouse::sensitivity) / 100.0f;
    const uint32_t esp = ctx.esp;
    ctx.esp = (esp - 0x40) & ~0xFu;  // guest calls go below the caller's stack
    if (dx != 0) Event(ctx, engine, viewport, kMouseX, dx * scale * kYaw);
    if (dy != 0) Event(ctx, engine, viewport, kMouseY, (mouse::invert_y ? -dy : dy) * scale * float(mouse::vertical) / 100 * kPitch);
    ctx.esp = esp;
}
