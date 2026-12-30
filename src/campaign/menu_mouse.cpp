// The PC game's mouse and keys where the console's game has none: a cursor and wheel in the menus, the wheel in the list of
// what can be done here, the keypads, reloading on its own, quick save and quick load.
//
// The menus' page library is that of Double Agent, whose recompilation (github.com/TGP482/SCDA-XBERecomp) showed how it
// takes a cursor. Pressing goes through the pad, as if the player had: so co-op's two consoles see the same.
#include "campaign/menu_mouse.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "app/app.h"
#include "campaign/checkpoint.h"
#include "campaign/elite.h"
#include "campaign/script.h"
#include "common/enhanced.h"
#include "common/keys.h"
#include "common/mouse.h"
#include "common/wide.h"
#include "core/log.h"

using namespace kernel;

namespace {

// library: +3C contexts, +40 how many; context: +18 the pages that have the input, a stack of 8 bytes each from +4 to +8;
// page: +4 its name, +C to +10 its controls, +24 the chosen one; control: +4 its name, +8 its shape, +14 which picture it
// shows, 12 bits, 0 none, +3C flags, 2 it can be chosen, 8 it is
constexpr uint32_t kLibrary = 0x624F00, kContexts = 0x3C, kInput = 0x18, kFirst = 0xC, kLast = 0x10, kFocus = 0x24;
constexpr uint32_t kControl = 0x4DC7D4, kList = 0x4DC760;  // by their virtual functions
constexpr uint32_t kShape = 8, kPicture = 0x14, kFlags = 0x3C, kCan = 2;
constexpr uint32_t kBounds = 0x10;                          // of a shape's functions: four shorts, left right top bottom
constexpr uint32_t kSetFocus = 0x248DBB, kSelect = 0x246C35;  // page: (control); list: (row, 0, tell the game)
// list: +54 its rows, +58 their end, 38 bytes each, +78 where the shown ones are, +88 how many fit, +8A the first, +8E how
// many the place is for, +90 the chosen
constexpr uint32_t kRows = 0x54, kRow = 0x38, kPlace = 0x78, kFit = 0x88, kTop = 0x8A, kFor = 0x8E, kChosen = 0x90;
constexpr uint32_t kTitle = 0xDBFB017D, kPause = 0x9318C61F;  // pages: the CRC-32 of P_Start and P_Pause
constexpr int kReach = 320;  // a row counts this far from its left: some lists are wider than the screen

uint32_t TopPage() {
    const uint32_t library = R32(kLibrary), list = library ? R32(library + kContexts) : 0;
    const uint32_t count = list ? std::min(R32(library + kContexts + 4), 8u) : 0;
    for (uint32_t i = 0; i < count; i++) {
        const uint32_t context = R32(list + 4 * i), stack = context ? R32(context + kInput) : 0;
        const uint32_t from = stack ? R32(stack + 4) : 0, to = stack ? R32(stack + 8) : 0;
        if (from && to > from && to - from <= 8 * 64) return R32(to - 8);
    }
    return 0;
}

struct Box {
    int left, right, top, bottom;
    bool Has(int x, int y) const { return left < right && top < bottom && x >= left && x < right && y >= top && y < bottom; }
};
Box At(uint32_t a) { return {int16_t(R16(a)), int16_t(R16(a + 2)), int16_t(R16(a + 4)), int16_t(R16(a + 6))}; }

// the cursor in the menus' own 640 by 480
bool Place(int& x, int& y) {
    float fx, fy, window;
    if (!mouse::Cursor(fx, fy, window)) return false;
    const bool wide = wide::Frame();
    const float frame = wide ? 16.0f / 9 : 4.0f / 3, w = std::min(1.0f, frame / window), h = std::min(1.0f, window / frame);
    fx = (fx - 0.5f) / w * (wide ? wide::kWiden : 1);
    fy = (fy - 0.5f) / h;
    x = int(std::lround(320 + fx * 640));
    y = int(std::lround(240 + fy * 480));
    return true;
}

// the row of a list there, -1 for none
int RowAt(uint32_t list, int x, int y) {
    Box place = At(list + kPlace);
    place.right = std::min(place.right, place.left + kReach);
    const int lines = G<uint8_t>(list + kFor), fit = G<uint8_t>(list + kFit), rows = int((R32(list + kRows + 4) - R32(list + kRows)) / kRow);
    if (!lines || !place.Has(x, y)) return -1;
    const int line = (y - place.top) * lines / (place.bottom - place.top), row = int16_t(R16(list + kTop)) + line;
    return line < fit && row < rows ? row : -1;
}

void Menu(X86Context& ctx, bool alone) {
    static uint32_t page = 0, clicks = 0;
    static int at_x = 0, at_y = 0;
    const uint32_t top = TopPage(), now = mouse::Clicks();
    int x = at_x, y = at_y;
    const bool over = Place(x, y), fresh = top != page;
    const bool moved = over && !fresh && (std::abs(x - at_x) > 1 || std::abs(y - at_y) > 1), clicked = over && !fresh && now != clicks;
    clicks = now;
    if (fresh) {
        const uint32_t name = top ? R32(top + 4) : 0;
        keys::SetPage(name == kTitle ? keys::Page::Title : name == kPause ? keys::Page::Pause : keys::Page::Other);
        page = top;
        LOGI("menu mouse: page %08X, name %08X", top, top ? R32(top + 4) : 0);
    }
    if (fresh || moved) at_x = x, at_y = y;  // a new page waits for the mouse to move
    if (const int wheel = mouse::TakeWheel())
        for (int i = 0; i < std::min(std::abs(wheel), 5); i++) keys::Do(wheel > 0 ? keys::Tap::Up : keys::Tap::Down);
    if (!top || !alone || (!moved && !clicked)) return;
    const uint32_t from = R32(top + kFirst), to = R32(top + kLast), focus = R32(top + kFocus);
    if (!from || to < from || to - from > 4 * 512) return;
    if (!focus || R32(top + 4) == kTitle) {  // a page to read: any button goes on
        if (clicked) keys::Do(R32(top + 4) == kTitle ? keys::Tap::Start : keys::Tap::A);
        return;
    }
    const uint32_t box = ctx.esp;
    ctx.esp -= 0x20;
    uint32_t hovered = 0;
    int row = -1;
    for (uint32_t i = from; i < to; i += 4) {
        const uint32_t control = R32(i), shape = control && R32(control) == kControl ? R32(control + kShape) : 0;
        if (!shape || !(G<uint8_t>(control + kFlags) & kCan) || !(R16(control + kPicture) & 0xFFF)) continue;
        const bool list = R32(shape) == kList;
        ctx.ecx = shape;
        CallGuest(ctx, R32(R32(shape) + kBounds), {box});
        const int r = list ? RowAt(shape, x, y) : -1;
        if (list ? r < 0 : !At(box).Has(x, y)) continue;
        if (hovered && control != focus) continue;
        hovered = control;
        row = r;
    }
    if (hovered) {
        const uint32_t shape = R32(hovered + kShape);
        if (hovered != focus) {
            ctx.ecx = top;
            CallGuest(ctx, kSetFocus, {hovered});
        }
        if (row >= 0 && row != int16_t(R16(shape + kChosen))) {
            ctx.ecx = shape;
            CallGuest(ctx, kSelect, {uint32_t(row), 0, 1});
        }
        if (clicked) keys::Do(keys::Tap::A);
    }
    ctx.esp += 0x20;
}

// ---- in play

uint32_t g_list = 0, g_list_is = 0;  // of what can be done here, and its virtual functions: +22 it has the stick
constexpr uint32_t kListHas = 0x22, kPlayerFlags = 0x398, kNoInput = 0x40;

// the button is held and the list waits for a choice
bool ListOpen(uint32_t flags) {
    return (flags & kNoInput) && g_list && R32(g_list) == g_list_is && G<uint8_t>(g_list + kListHas);
}

bool In(uint32_t player, std::initializer_list<const char*> states) {
    return std::any_of(states.begin(), states.end(), [&](const char* s) { return script::InState(player, s); });
}

// Keypads. player: +284 what it is at; that: +2F0 the keypad; keypad: +478 the chosen key, as keys::PressPad counts them.
// The mouse chooses as the stick does, a key for every so many counts
void Keypad(X86Context& ctx, uint32_t player) {
    constexpr uint32_t kAt = 0x284, kKeypad = 0x2F0, kKey = 0x478;
    constexpr float kCounts = 45;
    static float x = 0, y = 0;
    const uint32_t at = R32(player + kAt), keypad = at ? R32(at + kKeypad) : 0;
    float dx, dy;
    mouse::Take(dx, dy);
    const int number = keys::TakePad();
    if (!keypad || !script::InState(keypad, "s_Use")) {
        x = y = 0;
        return;
    }
    int key = int(R32(keypad + kKey));
    if (key < 0 || key > 11) key = 4;
    const int before = int(R32(keypad + kKey));
    if (number >= 0) {
        key = number;
    } else {
        x += dx, y += dy;
        const int right = int(x / kCounts), down = int(y / kCounts);
        x -= float(right) * kCounts, y -= float(down) * kCounts;
        if (!right && !down) return;
        key = std::clamp(key / 3 + down, 0, 3) * 3 + std::clamp(key % 3 + right, 0, 2);
    }
    if (key != before) {
        W32(keypad + kKey, uint32_t(key));
        script::Call(ctx, keypad, "GlowSelected");
    }
    if (number >= 0) keys::Do(keys::Tap::A);
}

// A step in or out. The game's own button only goes on to the next and round again, so it is set back first.
// player: +478 the binoculars, +538 the gun in hand; what zooms: how far each step goes, a list, and which step it is at
void Zoom(X86Context& ctx, uint32_t player, int step) {
    const bool goggles = script::InState(player, "s_EEV");
    const uint32_t gun = R32(player + 0x538);
    const uint32_t scope = goggles ? R32(player + 0x478) : gun ? script::Call(ctx, gun, "GetScope").At<uint32_t>() : 0;
    if (!scope) return;
    const uint32_t steps = R32(scope + (goggles ? 0x6C : 0x41C) + 4), at = scope + (goggles ? 0x7C : 0x434);
    const int was = int(R32(at)), want = was + step;
    if (want < 0 || want >= int(steps)) return;
    W32(at, uint32_t(want - 1));
    script::Call(ctx, player, "ZoomInOut");
    if (int(R32(at)) != want) W32(at, uint32_t(was));  // it would not just now
}

}  // namespace

bool menu_mouse::AtWork(uint32_t player, uint32_t flags) {
    return ListOpen(flags) || In(player, {"s_KeyPadInteract", "s_PickLock", "s_HackWire", "s_HotWire", "s_DefuseBomb", "S_Camera", "s_OpticCable"});
}

void menu_mouse::Tick(X86Context& ctx, uint32_t engine, uint32_t, uint32_t player) {
    // two consoles play in step by what their pads do: nothing here may act on one alone
    ctx.ecx = engine;
    const bool alone = !CallGuest(ctx, 0x169C8, {}) && !R32(engine + 0xB4);
    if (!player) {
        keys::SetMoment({});
        return Menu(ctx, alone);
    }
    keys::Moment m;
    m.own_reload = alone;
    m.steps = In(player, {"s_PlayerWalking", "s_FirstPersonTargeting", "s_Targeting", "s_Grab", "s_GrabTargeting", "s_SideToWall", "s_PlayerSniping"});
    m.scope = In(player, {"s_PlayerSniping", "s_RappellingSniping", "s_SplitSniping", "s_EEV"});
    m.camera = In(player, {"S_Camera", "s_OpticCable"});
    m.lock = In(player, {"s_PickLock"});
    m.keypad = alone && In(player, {"s_KeyPadInteract"});
    m.leaves = m.camera || m.lock || In(player, {"s_KeyPadInteract", "s_Computer", "s_Keyboard", "s_HackWire", "s_HotWire", "s_ScanFiles", "s_EEV"});
    m.list = ListOpen(R32(player + kPlayerFlags));
    if (m.list) m.steps = false;
    keys::SetMoment(m);
    if (m.list)
        if (const int wheel = mouse::TakeWheel())
            for (int i = 0; i < std::min(std::abs(wheel), 5); i++) keys::Do(wheel > 0 ? keys::Tap::StickUp : keys::Tap::StickDown);
    if (m.keypad) Keypad(ctx, player);
    else keys::TakePad();
    const bool reload = keys::Take(keys::Event::Reload), save = keys::Take(keys::Event::QuickSave), load = keys::Take(keys::Event::QuickLoad), hud = keys::Take(keys::Event::Hud);
    const int zoom = int(keys::Take(keys::Event::ZoomIn)) - int(keys::Take(keys::Event::ZoomOut));
    if (hud) {
        enhanced::show_hud = !enhanced::show_hud;
        app::Save();
    }
    if (!alone) return;
    elite::Tick(ctx, checkpoint::Player());
    if (reload) script::Call(ctx, player, "Reload");
    if (m.scope && zoom) Zoom(ctx, player, zoom);
    if (save) checkpoint::QuickSave(ctx);
    else if (load) checkpoint::QuickLoad(ctx);
}

// a key for the list of what can be done here. this = the list
X86_EXTERN_FUNC(__imp__sub_00158CE2);
X86_FUNC(sub_00158CE2) {
    g_list = ctx.ecx;
    g_list_is = R32(g_list);
    __imp__sub_00158CE2(ctx, base);
}

X86_EXTERN_FUNC(__imp__sub_0002403C);
// The stick as one of four keys, which only the game's lists and selectors take: (how far, which way, key C4 up, C5 down, C6
// left, C7 right). It counts from a push that slow walking does not reach, so a move key counts as a whole one
X86_FUNC(sub_0002403C) {
    constexpr uint32_t kUp = 0xC4, kPort = 0x1DC;
    const uint32_t key = R32(ctx.esp + 12) - kUp;
    if (key < 4 && R32(ctx.ecx + kPort) == 0 && keys::Moving() >> key & 1) G<float>(ctx.esp + 4) = float(int32_t(R32(ctx.esp + 8)));
    __imp__sub_0002403C(ctx, base);
}
