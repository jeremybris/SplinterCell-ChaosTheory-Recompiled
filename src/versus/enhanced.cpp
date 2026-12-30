// Corrections from Enhanced SCCT Versus, a mod of the PC game by Joshhhuaaa with AllyPal
// (github.com/Joshhhuaaa/EnhancedSCCTVersus), made anew here for the Xbox game from the mod's notes: it has no source to
// carry over. Versus counts its own time 30 times a second here as on the console, so what the mod mends for higher rates
// needs nothing. The scripts' names are numbers in this game; they are the places in its list of names.
#include "common/enhanced.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

#include "app/app.h"
#include "app/panel.h"
#include "common/mouse.h"
#include "core/log.h"
#include "kernel/memory.h"
#include "versus/mouse_modes.h"
#include "xdk/hle.h"

using namespace kernel;

namespace {

// objects
constexpr uint32_t kOuter = 0x18, kName = 0x20, kClass = 0x24, kSuper = 0x28, kObjects = 0x3B8C9C;
constexpr uint32_t kCode = 0x3C, kCodeSize = 0x40;  // of a function of the scripts
// actors
constexpr uint32_t kVelocity = 0x8C, kOwner = 0x104, kLevelInfo = 0x1A0, kLevel = 0x1A4;
constexpr uint32_t kSpyClass = 0x3A6E80;
constexpr uint32_t kCamo = 0xAB5;        // of a player's pawn: how far the camouflage suit hides them, 0 while it is off
constexpr uint32_t kActors = 0x5C;       // of the level: its actors, then their number
constexpr uint32_t kControllers = 0x510; // of the level's description: the first controller
constexpr uint32_t kPawn = 0x2FC, kState = 0xC;  // of a controller

float& F(uint32_t address) { return G<float>(address); }

bool IsA(uint32_t object, uint32_t cls) {
    for (uint32_t c = R32(object + kClass); c; c = R32(c + kSuper))
        if (c == cls) return true;
    return false;
}

// Runs a search through the level's actors without the spies whom the camouflage suit hides. The searches pass over an
// empty place in the list.
template <class F>
void WithoutHidden(uint32_t searcher, F search) {
    std::vector<std::pair<uint32_t, uint32_t>> hidden;
    if (enhanced::versus_rules) {
        const uint32_t level = R32(searcher + kLevel), actors = R32(level + kActors), count = R32(level + kActors + 4);
        for (uint32_t i = 0; i < count; i++) {
            const uint32_t actor = R32(actors + 4 * i);
            if (actor && IsA(actor, kSpyClass) && G<uint8_t>(actor + kCamo)) hidden.push_back({actors + 4 * i, actor});
        }
    }
    for (const auto& h : hidden) W32(h.first, 0);
    search();
    for (const auto& h : hidden) W32(h.first, h.second);
}

// The game's own bytes in a script are put right in place, and put back when the option goes off.
struct Script {
    uint32_t function = 0, code = 0, size = 0;
    void Find(uint32_t name, uint32_t outer, uint32_t outer2) {
        if (function) return;
        const uint32_t objects = R32(kObjects), count = R32(kObjects + 4);
        for (uint32_t i = 0; i < count; i++) {
            const uint32_t o = R32(objects + 4 * i);
            if (!o || R32(o + kName) != name) continue;
            const uint32_t in = R32(o + kOuter);
            if (!in || R32(in + kName) != outer) continue;
            if (outer2 && (!R32(in + kOuter) || R32(R32(in + kOuter) + kName) != outer2)) continue;
            function = o;
            code = R32(o + kCode);
            size = R32(o + kCodeSize);
            return;
        }
    }
};

constexpr uint32_t kPlayer = 0x9CEC, kHacked = 0x11AC98, kHit = 0x3C4, kCanBeDropped = 0x2183;

// A spy who broke off at a computer or panel stays for a moment in the state after it, and for the host of a session until
// they move on: blows meet no answer there. The state's answer to a hit asks the player's general one, which ignores
// punches; it asks the state that the player is in by then instead, as while walking. And one can be jumped on.
void MendHacked() {
    static Script hit, dropped;
    static bool searched = false, mended = false;
    static uint32_t own = 0;
    if (!searched) {
        searched = true;
        hit.Find(kHit, kHacked, kPlayer);
        dropped.Find(kCanBeDropped, kPlayer, 0);
        if (hit.function && (hit.size != 0x31 || G<uint8_t>(hit.code + 6) != 0x38 || R32(hit.code + 7) != kHit)) hit = {};
        if (dropped.function && (dropped.size != 4 || R32(dropped.code) != 0x0B042804)) dropped = {};
        if (!hit.function || !dropped.function) LOGW("versus: the scripts of the state after hacking are not as expected");
        // return IsInState(the state after hacking)
        static constexpr uint8_t kAsk[] = {0x04, 0x47, 0x96, 0x21, 0x98, 0xAC, 0x11, 0x00, 0x16, 0x04, 0x0B};
        own = mem::AllocSystem(16);
        for (uint32_t i = 0; i < sizeof(kAsk); i++) G<uint8_t>(own + i) = kAsk[i];
    }
    if (mended == enhanced::versus_rules) return;
    mended = enhanced::versus_rules;
    if (hit.function) G<uint8_t>(hit.code + 6) = mended ? 0x1B : 0x38;
    if (dropped.function) {
        W32(dropped.function + kCode, mended ? own : dropped.code);
        W32(dropped.function + kCodeSize, mended ? 11 : dropped.size);
    }
}

std::string SoundName(uint32_t sound) {
    std::string name;
    const uint32_t text = R32(sound + 0x48), length = R32(sound + 0x4C);
    for (uint32_t i = 0; text && i < length && i < 64; i++) {
        const uint16_t c = G<uint16_t>(text + 2 * i);
        if (!c) break;
        name += char(c);
    }
    return name;
}

// by its name, some of French words: hands on a ledge, a ladder, a pole, the back to a wall, goggles, medical kits, the
// Shocker drawn, the camouflage suit, soft landings; and a spy's steps below the speed at which the suit gives them away
bool Careful(uint32_t actor, std::string_view name) {
    constexpr std::string_view kQuiet[] = {"LHCONH", "LHMETH", "LHWOOH", "LADMET", "TUBFOC", "TUBFOM", "TUBFOW", "TUBHHA", "TUBVHA",
                                           "BWGEAR", "Frottement_mur", "VisionRUN", "VisionSWIT", "AbaisseGoggles", "ReleveGoggles",
                                           "Medical_open", "SGEQUI", "Cape_InOut", "Landing_soft"};
    constexpr std::string_view kSteps[] = {"pasbet", "pasBet", "FootSt_", "WA", "RU", "PI"};
    constexpr float kSlow = 240.0f;
    const auto starts = [&](std::string_view with) { return name.starts_with(with); };
    if (std::ranges::any_of(kQuiet, starts)) return true;
    return IsA(actor, kSpyClass) && std::hypot(F(actor + kVelocity), F(actor + kVelocity + 4)) < kSlow && std::ranges::any_of(kSteps, starts);
}

bool IsOwn(uint32_t actor) {  // the player's, or of something they carry
    const uint32_t player = mouse_modes::Player(), pawn = player ? R32(player + kPawn) : 0;
    return actor == player || (pawn && (actor == pawn || R32(actor + kOwner) == pawn));
}

void Percent(const char* label, uint32_t& value) {
    if (const int step = app::panel::OptionRow(label, (std::to_string(value) + "%").c_str())) {
        value = uint32_t(std::clamp(int(value) + step * 10, 10, 500));
        app::Save();
    }
}

void Rows() {
    if (app::panel::OptionRow("ENHANCED VERSUS", enhanced::versus_rules ? "ON" : "OFF")) {
        enhanced::versus_rules = !enhanced::versus_rules;
        app::Save();
    }
    Percent("MOUSE AS MERCENARY", mouse::mercenary);
    Percent("MOUSE WHILE ZOOMED", mouse::zoomed);
    Percent("MOUSE ON CAMERAS", mouse::cameras);
}

const bool g_told = [] {
    enhanced::g_versus = [] {
        app::panel::AddRows({"AUDIO MODE", Rows, [] {
                                 enhanced::versus_rules = true;
                                 mouse::mercenary = mouse::zoomed = mouse::cameras = 100;
                             }});
    };
    return true;
}();

}  // namespace

// A turn of the mouse in percent, by whom and what the player looks through.
uint32_t mouse_modes::Now(uint32_t controller) {
    constexpr uint32_t kTeam = 0x77C, kNode = 0x18;
    MendHacked();
    uint32_t percent = G<uint8_t>(controller + kTeam) == 1 ? mouse::mercenary : 100;
    const uint32_t frame = R32(controller + kState);
    for (uint32_t state = frame ? R32(frame + kNode) : 0; state; state = R32(state + kSuper)) {
        const uint32_t name = R32(state + kName);
        if (name == 0x445 || name == 0x7F4) return percent * mouse::zoomed / 100;  // a weapon's sight, the binoculars
        if (name == 0x191 || name == 0x7EF) return percent * mouse::cameras / 100;  // a sticky camera, the camera network
    }
    return percent;
}

// Presence detectors look every second instead of every three. this = the detector, each step; seconds, kind of step
X86_EXTERN_FUNC(__imp__sub_0018D4B0);
X86_FUNC(sub_0018D4B0) {
    constexpr uint32_t kEvery = 0x388;
    if (enhanced::versus_rules && F(ctx.ecx + kEvery) == 3.0f) F(ctx.ecx + kEvery) = 1.0f;
    __imp__sub_0018D4B0(ctx, base);
}

// They do it in silence: the look begins with its sound, for each controller in the level's chain. this = the detector
X86_EXTERN_FUNC(__imp__sub_0018D610);
X86_FUNC(sub_0018D610) {
    if (!enhanced::versus_rules) return __imp__sub_0018D610(ctx, base);
    const uint32_t info = R32(ctx.ecx + kLevelInfo), first = R32(info + kControllers);
    W32(info + kControllers, 0);
    __imp__sub_0018D610(ctx, base);
    W32(info + kControllers, first);
}

// a security camera looks for spies. this = the camera
X86_EXTERN_FUNC(__imp__sub_00193050);
X86_FUNC(sub_00193050) {
    WithoutHidden(ctx.ecx, [&] { __imp__sub_00193050(ctx, base); });
}

// the mercenary's motion vision looks for what moves. this = the vision; a script's frame, its result
X86_EXTERN_FUNC(__imp__sub_001DC0C0);
X86_FUNC(sub_001DC0C0) {
    WithoutHidden(ctx.ecx, [&] { __imp__sub_001DC0C0(ctx, base); });
}

// A grenade that hits the world looks a second ahead for what it hit: the open sky takes it away with a bang. Finding
// nothing counted as the sky too, so a grenade that grazed something burst at once. It bounces now.
// this = the level; the hit, the actor asking, to, from, flags, size; ret 24
X86_EXTERN_FUNC(__imp__sub_00101D00);
X86_FUNC(sub_00101D00) {
    constexpr uint32_t kFromGrenade = 0x1A053D, kHitActor = 4;
    const uint32_t from = R32(ctx.esp), hit = R32(ctx.esp + 4), grenade = R32(ctx.esp + 8);
    __imp__sub_00101D00(ctx, base);
    if (from == kFromGrenade && enhanced::versus_rules && !R32(hit + kHitActor)) W32(hit + kHitActor, grenade);
}

// SetCollisionSize for the scripts. What a spy reaches a sticky camera by is 75 wide and high, other gadgets' 90; it takes
// a larger one. this = the actor; the script's frame, its result
X86_EXTERN_FUNC(__imp__sub_000E5AE0);
X86_FUNC(sub_000E5AE0) {
    constexpr uint32_t kReach = 0xEC4BA;
    constexpr float kWas = 75.0f, kIs = 110.0f;
    const uint32_t code = R32(R32(ctx.esp + 4) + 0xC);
    if (R32(R32(ctx.ecx + kClass) + kName) == kReach && G<uint8_t>(code) == 0x1E && G<uint8_t>(code + 5) == 0x1E) {
        const float want = enhanced::versus_rules ? kIs : kWas;
        for (uint32_t at : {code + 1, code + 6})
            if (F(at) == kWas || F(at) == kIs) F(at) = want;
    }
    __imp__sub_000E5AE0(ctx, base);
}

// What a careful spy does is heard by nobody else: the player keeps their own. Groups of sounds come by here first, then
// again with the one they chose. this = the sound; the actor, id, sound, place and more; ret 48
X86_EXTERN_FUNC(__imp__sub_001FA7B0);
X86_FUNC(sub_001FA7B0) {
    const uint32_t actor = R32(ctx.esp + 4), sound = R32(ctx.esp + 12);
    if (enhanced::versus_rules && actor && sound && !IsOwn(actor) && Careful(actor, SoundName(sound))) return Return(ctx, 0, 12);
    __imp__sub_001FA7B0(ctx, base);
}
