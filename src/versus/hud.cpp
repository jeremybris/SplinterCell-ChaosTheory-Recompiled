// The HUD of Versus in 16:9: in its own shape, and at the sides of the wide picture as far from them as on a 4:3 screen.
// The game draws it as a film of parts, whose pictures gather in the canvas's vertices until one needs another texture.
#include <algorithm>
#include <bit>
#include <vector>

#include "app/app.h"
#include "common/wide.h"
#include "xdk/hle.h"

using namespace kernel;

namespace {

// the canvas: +4 the kind of primitive, 0 triangles; +C how many; +94 the vertices, +98 their number, 0 once they are out
constexpr uint32_t kVertices = 0x94, kCount = 0x98, kStride = 24;
constexpr uint32_t kSpies = 0x2810FDBB, kMercenaries = 0x8EBB6D08;  // CRC-32 of p_hudatt and p_huddef, their HUDs

struct Run {
    uint32_t from;  // the first of the vertices it is for
    int side;       // -1 left, 0 the middle, 1 right
};
std::vector<Run> g_runs;  // of the vertices gathered so far; none: all in the middle
bool g_hud, g_placed;
int g_depth, g_side;
uint32_t g_part;

void GoOut(uint32_t canvas) {
    if (R32(canvas + 0xC) && R32(canvas + 4) == 0) {
        const uint32_t vertices = R32(canvas + kVertices), count = R32(canvas + kCount);
        uint32_t from = 0;
        int side = 0;
        for (const Run& run : g_runs) {
            const uint32_t to = std::min(run.from, count);
            if (to > from) wide::Tiles(vertices + from * kStride, to - from, side);
            from = to;
            side = run.side;
        }
        if (count > from) wide::Tiles(vertices + from * kStride, count - from, side);
    }
    g_runs.clear();
}

}  // namespace

// the canvas's tiles and text go out to be drawn, in one of two ways
X86_EXTERN_FUNC(__imp__sub_000FD960);
X86_FUNC(sub_000FD960) {
    GoOut(ctx.ecx);
    __imp__sub_000FD960(ctx, base);
}

X86_EXTERN_FUNC(__imp__sub_000FDB40);
X86_FUNC(sub_000FDB40) {
    GoOut(ctx.ecx);
    __imp__sub_000FDB40(ctx, base);
}

// this = the canvas: a picture or a letter joins its vertices, which go out first if they have another texture or are many
X86_EXTERN_FUNC(__imp__sub_000FEF00);
X86_FUNC(sub_000FEF00) {
    const uint32_t canvas = ctx.ecx, before = R32(canvas + kCount);
    __imp__sub_000FEF00(ctx, base);
    const uint32_t now = R32(canvas + kCount), from = now > before ? before : 0;
    if (!now) return;
    if (!g_hud || !g_depth) {
        g_side = 0;
    } else if (!g_placed) {
        float left = 1e9f, right = -1e9f;
        for (uint32_t i = from; i < now; i++) {
            const float x = std::bit_cast<float>(R32(R32(canvas + kVertices) + i * kStride));
            left = std::min(left, x);
            right = std::max(right, x);
        }
        g_side = wide::SideOf(g_part, (left + right) / 2, right - left);
        g_placed = true;
    }
    if (g_side != (g_runs.empty() ? 0 : g_runs.back().side)) g_runs.push_back({from, g_side});
}

// this = a film, drawn part by part. +4 its name
X86_EXTERN_FUNC(__imp__sub_00265BE0);
X86_FUNC(sub_00265BE0) {
    const bool hud = g_hud;
    if (!g_depth) g_hud = R32(ctx.ecx + 4) == kSpies || R32(ctx.ecx + 4) == kMercenaries;
    __imp__sub_00265BE0(ctx, base);
    g_hud = hud;
}

// this = a part of a film, or of another part. +8 its name
X86_EXTERN_FUNC(__imp__sub_00273730);
X86_FUNC(sub_00273730) {
    if (!g_depth) {
        g_part = R32(ctx.ecx + 8);
        g_placed = false;
    }
    g_depth++;
    __imp__sub_00273730(ctx, base);
    g_depth--;
}
