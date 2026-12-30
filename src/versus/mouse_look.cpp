// Mouse look in Versus. The controller's native PlayerInput (sub_001A4830) runs in play for the local player's look; the
// mouse turns the controller's rotation there. Fed in as a stick it would go through the script's response curve and stop
// at the stick's top speed, so a quick move would turn less than a slow one.
#include <algorithm>
#include <cmath>

#include "common/mouse.h"
#include "core/log.h"
#include "versus/mouse_modes.h"
#include "xdk/hle.h"

using namespace kernel;

namespace {

constexpr uint32_t kViewportActor = 0x30;  // the local player's controller
constexpr uint32_t kPitch = 0xE0;  // controller: its rotation, pitch and yaw, 65536 a turn
constexpr uint32_t kAim = 0x8C0;                // where a mercenary aims, as kept from step to step: their view follows it
constexpr uint32_t kTeam = 0x77C;               // 0 a spy, 1 a mercenary
constexpr uint32_t kOptions = 0xC48, kInvert = 0x400;
constexpr uint32_t kGame = 0x3C8930, kInputBlocked = 0xB4570;  // PlayerInput's own test: a menu has the input
constexpr float kUnitsPerCount = 0.04f * 65536.0f / 360.0f;    // 0.04 degrees a count at 100 percent, as in the campaign
constexpr int32_t kPitchMax = 16000;

uint32_t g_player = 0;


// whole units, the rest waits for the next frame
int32_t Whole(float& rest, float add) {
    rest += add;
    const float whole = std::trunc(rest);
    rest -= whole;
    return int32_t(whole);
}

}  // namespace

uint32_t mouse_modes::Player() { return g_player; }

// UXboxViewport::UpdateInput
X86_EXTERN_FUNC(__imp__sub_00204900);
X86_FUNC(sub_00204900) {
    const uint32_t viewport = ctx.ecx;
    __imp__sub_00204900(ctx, base);
    g_player = R32(viewport + kViewportActor);
}

// thiscall(controller, seconds)
X86_EXTERN_FUNC(__imp__sub_001A4830);
X86_FUNC(sub_001A4830) {
    const uint32_t controller = ctx.ecx;
    __imp__sub_001A4830(ctx, base);
    if (controller != g_player) return;
    const X86Context saved = ctx;
    ctx.esp = (ctx.esp - 0x40) & ~0xFu;
    ctx.ecx = R32(kGame);
    const bool blocked = (CallGuest(ctx, kInputBlocked, {}) & 0xFF) != 0;
    ctx = saved;
    static int told = -1;
    if (told != blocked) {
        told = blocked;
        LOGI("mouse: %s", blocked ? "a menu" : "in play");
    }
    if (blocked) return;
    mouse::Looked();
    float dx, dy;
    mouse::Take(dx, dy);
    static float yaw = 0, pitch = 0;
    const float scale = kUnitsPerCount * float(mouse::sensitivity) * float(mouse_modes::Now(controller)) / 10000.0f;
    const bool invert = mouse::invert_y != ((R32(controller + kOptions) & kInvert) != 0);
    const int32_t turn = Whole(yaw, dx * scale), up = Whole(pitch, (invert ? dy : -dy) * scale * float(mouse::vertical) / 100);
    const auto add = [&](uint32_t rotation) {  // pitch, yaw
        if (turn) W32(rotation + 4, R32(rotation + 4) + uint32_t(turn));
        if (!up) return;
        const int32_t now = int16_t(R32(rotation));  // 0 to 65535 or signed: the same angle
        W32(rotation, uint32_t(std::clamp(now + up, std::min(now, -kPitchMax), std::max(now, kPitchMax))));
    };
    add(controller + kPitch);
    if (G<uint8_t>(controller + kTeam) == 1) add(controller + kAim);  // else the view springs back
}
