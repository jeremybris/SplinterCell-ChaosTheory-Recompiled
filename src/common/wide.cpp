#include "common/wide.h"

#include <atomic>
#include <bit>
#include <cmath>

#include "app/app.h"
#include "kernel/kernel.h"

namespace {
constexpr float kWidth = 640.0f;             // of the canvas
constexpr int64_t kLinger = 150'000'000;     // ns
constexpr uint32_t kFrames = 8;              // shown: a hitch is longer than kLinger, but shows nothing meanwhile
std::atomic<int64_t> g_view_at{-kLinger};
std::atomic<uint32_t> g_shown_since{kFrames};
std::atomic<bool> g_split;
}  // namespace

void wide::Split(bool on) { g_split = on; }
void wide::SawView() {
    g_view_at = kernel::GuestNs();
    g_shown_since = 0;
}
bool wide::Frame() {
    return app::Widescreen() && (g_shown_since < kFrames || kernel::GuestNs() - g_view_at < kLinger);
}
float wide::FrameAspect() {
    if (g_shown_since < kFrames) g_shown_since++;
    return Frame() ? 16.0f / 9.0f : 4.0f / 3.0f;
}

// What reaches a side of the frame keeps reaching it, so a fade or a goggles' picture, in one piece or several, still
// covers everything and its pieces still meet.
static float Squeeze(float x, float of) {  // of: a place on the same half of a split screen
    if (x <= 2 || x >= kWidth - 2) return x;
    if (!g_split) return kWidth / 2 + (x - kWidth / 2) / wide::kWiden;
    if (std::abs(x - kWidth / 2) <= 2) return x;
    const float middle = of < kWidth / 2 ? kWidth / 4 : kWidth * 3 / 4;
    return middle + (x - middle) / wide::kWiden;
}
static float Squeeze(float x) { return Squeeze(x, x); }
void wide::Tiles(uint32_t vertices, uint32_t count) {
    constexpr uint32_t kStride = 24;
    if (!vertices || !Frame()) return;
    for (uint32_t at = vertices; count; count--, at += kStride)
        kernel::W32(at, std::bit_cast<uint32_t>(Squeeze(std::bit_cast<float>(kernel::R32(at)))));
}

void wide::Sprite(float& x, float& width) {
    constexpr float kMiddle = kWidth / 2;
    const float middle = kMiddle + x * kMiddle, left = Squeeze(middle - width / 2, middle), right = Squeeze(middle + width / 2, middle);
    x = ((left + right) / 2 - kMiddle) / kMiddle;
    width = right - left;
}
