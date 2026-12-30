// The HUD in 16:9: in its own shape, and at the sides of the wide picture as far from them as on a 4:3 screen. The game
// draws it as a film of named parts, each a tree of sprites; a part moves in one piece, so nothing in it comes apart.
#include <bit>
#include <utility>
#include <vector>

#include "app/app.h"
#include "common/enhanced.h"
#include "common/wide.h"
#include "xdk/hle.h"

using namespace kernel;

namespace {

constexpr uint32_t kSprite = 48, kBatch = 0x61A148, kBatched = 0x61AD70, kBatchSize = 64;  // the films' own batch, its number

constexpr uint32_t Name(const char* s) {  // films and their parts are found by the CRC-32 of their names
    uint32_t c = ~0u;
    for (; *s; s++) {
        c ^= uint8_t(*s);
        for (int i = 0; i < 8; i++) c = c >> 1 ^ (c & 1 ? 0xEDB88320 : 0);
    }
    return ~c;
}
static_assert(Name("P_hud") == 0x330C9548);

enum class Place { Middle, Left, Right, Seen };  // Seen: by where its first sprite is
Place PlaceOf(uint32_t part) {
    switch (part) {
        case Name("A_reticules"): case Name("A_Goggles"): case Name("B_EventsCatcher"):
        case 0xA63880ED:                                      // the line between two halves
        case 0xD4E96FC6: return Place::Middle;                // a message box
        case Name("A_Communications"): case Name("A_Info_teamate"): case Name("I_Talking"):
        case 0xCEB23E56: return Place::Left;                  // the round radar
        case Name("A_HUD"): case Name("Slider_soundmeter"): case Name("A_Interact"): case Name("B_interact"):
        case Name("List_interaction"): case Name("A_Goals"): case Name("A_Notes"): case Name("L_Alarms"):
        case 0xB308B658:                                      // the box that tells of a new goal, over the weapon
        case 0xD31BC540:                                      // the alarms' icon, and in split screen the frame around them
        case 0x319CC47A: case 0x8EE15B04: case 0xBFDBB2B3: case 0x469BF4EC: case 0xF9E66B92: case 0xC8DC8225:
            return Place::Right;
        default: return Place::Seen;
    }
}

bool g_hud, g_placed, g_went_out;
int g_depth, g_side;
uint32_t g_film;  // the film being drawn, by name
uint32_t g_part;  // the film's part being drawn, by name
Place g_place;
int8_t g_sides[kBatchSize];  // of each sprite in the batch: -1 left, 1 right

bool TwoViews() {
    const uint32_t engine = R32(R32(0x624F00) + 0x34), client = engine ? R32(engine + 0x44) : 0;
    return client && R32(client + 0x30) == 2;
}

// ---- parts left out, with SHOW HUD or GOGGLE BORDER off

// Fades to black, what the goggles do to the view and co-op's messages stay; so does the list of what can be done here while
// there is more than one thing in it. part: +8 what it is, a list with its items at +54, their number at +58
bool Hidden(uint32_t film, uint32_t part, bool top) {
    const uint32_t name = R32(part + 4);
    if (top && !enhanced::show_hud && (film == Name("P_hud") || film == Name("P_hudCoop"))) {
        static uint32_t items = 0;
        switch (name) {
            case Name("AInst_FadeToBlack"): case Name("A_Goggles"): case Name("A_Chat"): return false;
            case Name("List_interaction"):
                if (const uint32_t list = R32(part + 8)) items = R32(list + 0x58);
                [[fallthrough]];
            case Name("A_Interact"): case Name("B_interact"): return items < 2;
            default: return true;
        }
    }
    if (enhanced::goggle_border) return false;
    switch (name) {
        case Name("Goggles_border1"): case Name("Goggles_border2"): case Name("Goggles_border3"): case Name("Goggles_border4"):
        case Name("Goggles_border01"): case Name("Goggles_border02"): case Name("Goggles_border03"): case Name("Goggles_border04"):
        case Name("A_border_white"): case Name("check_left"): case Name("check_right"): return true;
        default: return false;
    }
}

int Side(float middle, float width, bool two) {  // of the part being drawn; middle and width: of a sprite of it on the canvas
    if (!g_hud || !g_depth || g_place == Place::Middle) return 0;
    if (two && g_place != Place::Seen) return middle < 320 ? -1 : 1;  // each half's HUD goes to its own side of the screen
    if (g_place != Place::Seen) return g_place == Place::Left ? -1 : 1;
    if (!g_placed) {
        g_placed = true;
        g_side = two ? 0 : wide::SideOf(g_part, middle, width);
    }
    return g_side;
}

}  // namespace

// this = a film, drawn part by part. +4 its name
X86_EXTERN_FUNC(__imp__sub_0024451A);
X86_FUNC(sub_0024451A) {
    const bool hud = g_hud;
    const uint32_t film = g_film;
    if (!g_depth) g_film = R32(ctx.ecx + 4);
    if (!g_depth) g_hud = R32(ctx.ecx + 4) == Name("P_hud");
    __imp__sub_0024451A(ctx, base);
    g_hud = hud;
    g_film = film;
}

// this = a part of a film, or of another part. +4 its name
X86_EXTERN_FUNC(__imp__sub_0024981E);
X86_FUNC(sub_0024981E) {
    if (Hidden(g_film, ctx.ecx, !g_depth)) return Return(ctx, 0, 0);
    if (!g_depth) {
        g_part = R32(ctx.ecx + 4);
        g_place = PlaceOf(g_part);
        g_placed = false;
        g_side = 0;
    }
    g_depth++;
    __imp__sub_0024981E(ctx, base);
    g_depth--;
}

// a sprite joins the batch, unless it can't be seen; a full batch, or one drawn another way, goes out first
X86_EXTERN_FUNC(__imp__sub_00229F05);
X86_FUNC(sub_00229F05) {
    const uint32_t before = R32(kBatched);
    g_went_out = false;
    __imp__sub_00229F05(ctx, base);
    const uint32_t now = R32(kBatched);
    if (!now || now > kBatchSize || (now == before && !g_went_out)) return;
    const uint32_t at = kBatch + (now - 1) * kSprite;
    g_sides[now - 1] = int8_t(Side(320 + std::bit_cast<float>(R32(at)) * 320, std::bit_cast<float>(R32(at + 8)), TwoViews()));
}

// A batch of sprites goes out, the HUD and its text among them. this: +12C the sprites, +130 their number. A sprite is 48
// bytes: x and y of its middle, its width and height in pixels, its place on the texture, its colour. The batch may be
// drawn again, so it is put back. Text goes out in batches of its own, while its part is drawn.
X86_EXTERN_FUNC(__imp__sub_00279430);
X86_FUNC(sub_00279430) {
    constexpr uint32_t kMost = 4096;
    const uint32_t sprites = R32(ctx.ecx + 0x12C), count = R32(ctx.ecx + 0x130);
    g_went_out = true;
    if (!sprites || !count || count > kMost || !wide::Frame()) return __imp__sub_00279430(ctx, base);
    const bool two = TwoViews();
    std::vector<std::pair<uint32_t, uint32_t>> kept(count);
    for (uint32_t i = 0; i < count; i++) {
        const uint32_t at = sprites + i * kSprite;
        kept[i] = {R32(at), R32(at + 8)};
        float x = std::bit_cast<float>(kept[i].first), width = std::bit_cast<float>(kept[i].second);
        const int side = sprites != kBatch ? Side(320 + x * 320, width, two) : i < kBatchSize ? g_sides[i] : 0;
        wide::Sprite(x, width, side);
        W32(at, std::bit_cast<uint32_t>(x));
        W32(at + 8, std::bit_cast<uint32_t>(width));
    }
    __imp__sub_00279430(ctx, base);
    for (uint32_t i = 0; i < count; i++) {
        W32(sprites + i * kSprite, kept[i].first);
        W32(sprites + i * kSprite + 8, kept[i].second);
    }
}
