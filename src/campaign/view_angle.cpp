// Field of view, in play only: films, scopes, cameras and what is worked on up close (locks, keypads, computers) keep the
// game's own angle, and the view eases from one to the other.
#include <algorithm>
#include <chrono>
#include <cmath>

#include "campaign/script.h"
#include "common/effects.h"
#include "core/log.h"
#include "xdk/hle.h"

using namespace kernel;

namespace {

constexpr uint32_t kPlayer = 0x30;                       // of a viewport
constexpr uint32_t kFlags = 0x450, kInFilm = 4;          // of a player: bCinActor
constexpr uint32_t kOwnAngle = 0x1D98A5;                 // the caller that draws a picture in a menu at an angle it gives itself
constexpr float kEase = 0.25f;                           // seconds

bool CloseUp(uint32_t player) {
    static const char* const kStates[] = {"s_EEV", "s_OpticCable", "S_Camera", "s_PlayerSniping", "s_RappellingSniping", "s_SplitSniping",
                                          "s_PickLock", "s_HackWire", "s_HotWire", "s_KeyPadInteract", "s_Computer", "s_Keyboard",
                                          "s_DefuseBomb", "s_Conversation", "s_MemorableShetland", "s_HandCuffed"};
    return std::any_of(std::begin(kStates), std::end(kStates), [&](const char* s) { return script::InState(player, s); });
}

// how much wider the view is for this player, 1 the game's own
float Wider(uint32_t player) {
    static struct {
        uint32_t player = 0;
        float share = 1;  // 0 the game's own angle, 1 the setting's
        std::chrono::steady_clock::time_point at;
    } eased[2];
    constexpr float kHalf = 3.14159265f / 360;
    const float wanted = std::tan(float(effects::fov) * kHalf) / std::tan(float(effects::kFovOwn) * kHalf);
    const bool film = R32(player + kFlags) & kInFilm;
    const float to = film || CloseUp(player) ? 0.0f : 1.0f;
    auto& e = eased[0].player == player || eased[1].player != player && eased[0].player == 0 ? eased[0] : eased[1];
    const auto now = std::chrono::steady_clock::now();
    const float step = std::chrono::duration<float>(now - e.at).count() / kEase;
    if (e.player != player || film) e.share = to;  // a film cuts
    else e.share = std::clamp(to, e.share - step, e.share + step);
    e.player = player;
    e.at = now;
    const float s = e.share * e.share * (3 - 2 * e.share);
    return 1 + (wanted - 1) * s;
}

}  // namespace

// a camera's scene: (viewport, the actor seen through, place, rotation, angle in degrees)
X86_EXTERN_FUNC(__imp__sub_002108B0);
X86_FUNC(sub_002108B0) {
    const uint32_t viewport = R32(ctx.esp + 4), player = viewport ? R32(viewport + kPlayer) : 0;
    if (effects::fov != effects::kFovOwn && player && R32(ctx.esp) != kOwnAngle) {
        constexpr float kHalf = 3.14159265f / 360;
        float& angle = G<float>(ctx.esp + 0x24);
        const float own = angle;
        angle = std::min(std::atan(std::tan(angle * kHalf) * Wider(player)) / kHalf, 170.0f);
        LOG_FIRST(8, "view angle: %g to %g from %06X", own, angle, R32(ctx.esp));
    }
    __imp__sub_002108B0(ctx, base);
}
