// 16:9 in the campaign and co-op. The game widens its view of the world by itself when the console has a widescreen TV,
// but works that out once and keeps it, and it stretches everything else.
#include <bit>
#include <utility>
#include <vector>

#include "app/app.h"
#include "common/wide.h"
#include "xdk/hle.h"

using namespace kernel;

extern bool g_menu_open;  // split_screen.cpp

namespace {

// where each of the two scene setups keeps the x scale of its view: 3/4 with a widescreen TV, else 1, times 1.1 for some
constexpr uint32_t kSceneScale = 0x5F1BB0, kSliceScale = 0x5F1BB8;

void SetScale(uint32_t kept) {  // the setting as it is now
    float scale = std::bit_cast<float>(R32(kept));
    if (scale <= 0) return;  // not worked out yet
    if (scale < 0.9f) scale *= wide::kWiden;
    if (app::Widescreen()) scale /= wide::kWiden;
    W32(kept, std::bit_cast<uint32_t>(scale));
}

// scene: +4 the target, with its width at +8C and the player at +30; +8C the projection
void Seen(uint32_t scene) {
    const uint32_t projection = scene + 0x8C, view = R32(scene + 4), engine = R32(R32(0x624F00) + 0x34);
    const uint32_t client = engine ? R32(engine + 0x44) : 0, views = client ? R32(client + 0x2C) : 0;
    const bool split = client && R32(client + 0x30) == 2;
    const bool half = split && (view == R32(views) || view == R32(views + 4));
    if (g_menu_open) return;
    for (const uint32_t player : {R32(view + 0x30), split ? R32(R32(views) + 0x30) : 0})
        if (player && (R32(player + 0x398) & 0x10)) return;  // the pause menu, the main menu or a briefing covers the view
    if (app::Widescreen() && (R32(view + 0x8C) >= 640 || half)                   // not a picture within the picture
        && R32(projection + 0x2C) == 0x3F800000 && R32(projection + 0x3C) == 0) {  // nor a flat one
        wide::SawView();
        bool whole = false;  // one's OPSAT, which fills both halves
        const uint32_t level = R32(engine + 0x16C), info = level && R32(level + 0x28) ? R32(R32(level + 0x28)) : 0;
        const uint32_t open = info && R32(info + 0x5CC) & 1 ? 0x20 : 0x60;  // in co-op +40 alone also means other things
        if (split)
            for (uint32_t i = 0; i < 2; i++)
                if (const uint32_t player = R32(R32(views + 4 * i) + 0x30)) whole |= (R32(player + 0x398) & open) != 0;
        for (uint32_t i = 0; split && i < 2; i++) {  // nor co-op training's message box, which lies across both: drawn part +245C, +15 open
            const uint32_t menus = R32(R32(views + 4 * i) + 0x6C), drawn = menus ? R32(menus + 0x40) : 0, box = drawn ? R32(drawn + 0x245C) : 0;
            whole |= box && G<uint8_t>(box + 0x15);
        }
        wide::Split(split && !whole);
    }
}

}  // namespace

// a scene's matrices, this = the scene
X86_EXTERN_FUNC(__imp__sub_0020DEB5);
X86_FUNC(sub_0020DEB5) {
    const uint32_t scene = ctx.ecx;
    SetScale(kSceneScale);
    __imp__sub_0020DEB5(ctx, base);
    Seen(scene);
}

// the same for another kind of scene
X86_EXTERN_FUNC(__imp__sub_00210097);
X86_FUNC(sub_00210097) {
    const uint32_t scene = ctx.ecx;
    SetScale(kSliceScale);
    __imp__sub_00210097(ctx, base);
    Seen(scene);
}

// the scale itself, in xmm0, worked out by the console's flag as it was when the level began
X86_EXTERN_FUNC(__imp__sub_0020CD61);
X86_FUNC(sub_0020CD61) {
    __imp__sub_0020CD61(ctx, base);
    float scale = std::bit_cast<float>(ctx.xmm[0].u[0]);
    if (scale < 0.9f) scale *= wide::kWiden;
    if (app::Widescreen()) scale /= wide::kWiden;
    ctx.xmm[0].u[0] = std::bit_cast<uint32_t>(scale);
}

// the canvas's tiles and text go out to be drawn. this: +18 the kind of primitive, 5 triangles; +B4 the vertices, +B8
// their number, 0 after this
X86_EXTERN_FUNC(__imp__sub_0021506A);
X86_FUNC(sub_0021506A) {
    if (R32(ctx.ecx + 0x20) && R32(ctx.ecx + 0x18) == 5) wide::Tiles(R32(ctx.ecx + 0xB4), R32(ctx.ecx + 0xB8));
    __imp__sub_0021506A(ctx, base);
}

// The HUD and its text: a batch of sprites goes out. this: +12C the sprites, +130 their number. A sprite is 48 bytes: x and
// y of its middle, its width and height in pixels, its place on the texture, its colour. The batch may be drawn again,
// so it is put back.
X86_EXTERN_FUNC(__imp__sub_00279430);
X86_FUNC(sub_00279430) {
    constexpr uint32_t kSprite = 48, kMost = 4096;
    const uint32_t sprites = R32(ctx.ecx + 0x12C), count = R32(ctx.ecx + 0x130);
    if (!sprites || !count || count > kMost || !wide::Frame()) return __imp__sub_00279430(ctx, base);
    std::vector<std::pair<uint32_t, uint32_t>> kept(count);
    for (uint32_t i = 0; i < count; i++) {
        const uint32_t at = sprites + i * kSprite;
        kept[i] = {R32(at), R32(at + 8)};
        float x = std::bit_cast<float>(kept[i].first), width = std::bit_cast<float>(kept[i].second);
        wide::Sprite(x, width);
        W32(at, std::bit_cast<uint32_t>(x));
        W32(at + 8, std::bit_cast<uint32_t>(width));
    }
    __imp__sub_00279430(ctx, base);
    for (uint32_t i = 0; i < count; i++) {
        W32(sprites + i * kSprite, kept[i].first);
        W32(sprites + i * kSprite + 8, kept[i].second);
    }
}
