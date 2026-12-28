// 16:9 in Versus, which only knows 4:3: the camera's projection shows more to the sides, the height stays.
#include <bit>

#include "app/app.h"
#include "common/wide.h"
#include "xdk/hle.h"

using namespace kernel;

// FPerspectiveMatrix(half field of view, the same, 1.1, the shape, near, far), thiscall, called for the camera alone.
// Culling is worked out from the same matrix after this. The caller keeps the width at +3C of its frame.
X86_EXTERN_FUNC(__imp__sub_000F8060);
X86_FUNC(sub_000F8060) {
    const uint32_t matrix = ctx.ecx;
    const float width = std::bit_cast<float>(R32(ctx.esp + 0x14 + 0x3C));
    __imp__sub_000F8060(ctx, base);
    if (width < 640 || !app::Widescreen()) return;  // a picture within the picture
    W32(matrix, std::bit_cast<uint32_t>(std::bit_cast<float>(R32(matrix)) / wide::kWiden));
    wide::SawView();
}

// The canvas's tiles and text go out to be drawn, in one of two ways. this: +4 the kind of primitive, 0 triangles; +C how
// many; +94 the vertices, +98 their number, 0 after this
static void Squeeze(uint32_t canvas) {
    if (R32(canvas + 0xC) && R32(canvas + 4) == 0) wide::Tiles(R32(canvas + 0x94), R32(canvas + 0x98));
}

X86_EXTERN_FUNC(__imp__sub_000FD960);
X86_FUNC(sub_000FD960) {
    Squeeze(ctx.ecx);
    __imp__sub_000FD960(ctx, base);
}

X86_EXTERN_FUNC(__imp__sub_000FDB40);
X86_FUNC(sub_000FDB40) {
    Squeeze(ctx.ecx);
    __imp__sub_000FDB40(ctx, base);
}
