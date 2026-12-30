// Corrections from EnhancedSCCT, a mod of the PC game (github.com/Joshhhuaaa/EnhancedSCCT), carried over to the Xbox game's
// own functions. Much of the game counts in frames and was tuned at 30 a second; the port runs it at 60.
//
// MIT License. Copyright (c) 2026 Joshhhuaaa
// Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation
// files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy,
// modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the
// Software is furnished to do so, subject to the following conditions: The above copyright notice and this permission notice
// shall be included in all copies or substantial portions of the Software. THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY
// OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR
// PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR
// THE USE OR OTHER DEALINGS IN THE SOFTWARE.
#include "common/enhanced.h"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstring>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "campaign/script.h"
#include "core/log.h"
#include "cpu/x86_ops.h"
#include "xdk/hle.h"

using namespace kernel;

namespace {

float& F(uint32_t at) { return G<float>(at); }

constexpr float kStep = 1.0f / 30;
constexpr uint32_t kInfo = 0x78, kPlace = 0xE8, kSpeed = 0x100;  // of an actor: the level's LevelInfo, its place and velocity
constexpr uint32_t kTime = 0x430, kFrame = 0x75C;                // of a LevelInfo: seconds so far, and of this frame

uint32_t Engine() { return R32(R32(0x624F00) + 0x34); }

// two consoles in step: both must do the same, whatever their settings
bool Linked(X86Context& ctx) {
    const X86Context kept = ctx;
    const uint32_t engine = Engine();
    ctx.ecx = engine;
    const bool linked = CallGuest(ctx, 0x169C8, {}) != 0 || R32(engine + 0xB4) != 0;
    ctx = kept;
    return linked;
}

// the frame's length is a 30th of a second while one of these stands
class LongFrame {
public:
    explicit LongFrame(uint32_t actor) : at_(actor && R32(actor + kInfo) ? R32(actor + kInfo) + kFrame : 0) {
        if (!at_) return;
        own_ = F(at_);
        if (own_ > 0 && own_ < kStep) F(at_) = kStep;
        else at_ = 0;
    }
    ~LongFrame() { End(); }
    void End() {
        if (at_) F(at_) = own_;
        at_ = 0;
    }
    LongFrame(const LongFrame&) = delete;

private:
    uint32_t at_;
    float own_ = 0;
};

double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// true 30 times a second
struct Beat {
    double last = -1;
    bool Due() {
        const double now = Now(), since = now - last;
        if (last >= 0 && since >= 0 && since < kStep) return false;
        last = last >= 0 && since >= 0 && since < 1 ? last + std::floor(since / kStep) * kStep : now;
        return true;
    }
};

}  // namespace

// ---- people

// Is it there yet? The look ahead is one frame of its walk, so at 60 it overshoots. (where to, ..., the pawn)
X86_EXTERN_FUNC(__imp__sub_00075790);
X86_FUNC(sub_00075790) {
    const LongFrame frame(ctx.ecx);
    __imp__sub_00075790(ctx, base);
}

// Along a path it looks one and a half frames ahead for the next turn: how far is worked out between two calls, the first and
// the second below, from which it goes back to these places
static LongFrame* g_path = nullptr;
X86_EXTERN_FUNC(__imp__sub_0007C3C0);
X86_FUNC(sub_0007C3C0) {
    const uint32_t mind = ctx.ecx;
    const bool path = R32(ctx.esp) == 0x8994E;
    __imp__sub_0007C3C0(ctx, base);
    if (path && !g_path) g_path = new LongFrame(mind);
}
X86_EXTERN_FUNC(__imp__sub_0004D359);
X86_FUNC(sub_0004D359) {
    if (g_path) {
        delete g_path;
        g_path = nullptr;
    }
    __imp__sub_0004D359(ctx, base);
}

// Someone in the way: (pawn, ...), 0 when they are not ahead of it. A frame at 30 had brought it far enough to be past them
// when they no longer were; at 60 it stops and waits for each other.
X86_EXTERN_FUNC(__imp__sub_000CB32C);
X86_FUNC(sub_000CB32C) {
    constexpr uint32_t kMind = 0x161C, kAvoids = 0x57C, kGroundSpeed = 0x2E8;
    const uint32_t pawn = R32(ctx.esp + 4), mind = pawn ? R32(pawn + kMind) : 0, other = mind ? R32(mind + kAvoids) : 0;
    const uint32_t info = pawn ? R32(pawn + kInfo) : 0;
    if (!R32(ctx.esp + 8) && other && info) {
        const float lead = kStep - F(info + kFrame), vx = F(pawn + kSpeed), vy = F(pawn + kSpeed + 4), speed = std::sqrt(vx * vx + vy * vy);
        const float dx = F(other + kPlace) - F(pawn + kPlace), dy = F(other + kPlace + 4) - F(pawn + kPlace + 4);
        if (lead > 0 && speed != 0 && vx * dx + vy * dy < speed * F(pawn + kGroundSpeed) * lead) return Return(ctx, 0, 0);
    }
    __imp__sub_000CB32C(ctx, base);
}

// ---- the camera's jolts: a hit, a tilt and a shake, each eased by whole units a frame. this = the camera; (pitch, yaw, roll,
// relative). They go 30 steps a second, and what is drawn lies between the last two

namespace {
enum Jolt { kHitRoll, kHitFade, kTilt, kTiltTo, kTiltSpeed, kTiltFade, kShake, kShakeTo, kShakeSpeed, kShakeFade, kJolts };
using Jolts = std::array<int32_t, kJolts>;
struct Camera {
    Jolts now{}, left{}, before{};  // after the last step, as last written back, and before the last step
    float ahead = 0, time = 0;
};

float Toward(float from, float to, int32_t speed) {
    const float most = float(speed) * kStep;
    return from + std::clamp(to - from, -std::abs(most), std::abs(most));
}

void Swing(int32_t& roll, int32_t& to, int32_t speed, int32_t fade) {
    if (!roll && !to) return;
    if (roll == to) to = int32_t(-Toward(float(to), 0, fade));
    roll = int32_t(Toward(float(roll), float(to), speed));
}
}  // namespace

X86_EXTERN_FUNC(__imp__sub_000BC8B4);
X86_FUNC(sub_000BC8B4) {
    constexpr uint32_t kFields = 0x124C;
    static std::unordered_map<uint32_t, Camera> cameras;
    const uint32_t self = ctx.ecx, info = R32(self + kInfo);
    if (!info) return __imp__sub_000BC8B4(ctx, base);
    const float now = F(info + kTime);
    Jolts fields;
    std::memcpy(fields.data(), &G<uint8_t>(self + kFields), sizeof fields);
    if (cameras.size() > 64) cameras.clear();  // of levels long left
    auto [at, fresh] = cameras.try_emplace(self);
    Camera& c = at->second;
    if (fresh || now < c.time || now - c.time > 1) {
        c.now = c.left = c.before = fields;
        c.ahead = 0;
    } else {
        for (int i = 0; i < kJolts; i++)
            if (fields[i] != c.left[i]) c.now[i] = c.before[i] = fields[i];  // the scripts started another
        c.ahead += now - c.time;
    }
    c.time = now;
    for (int steps = 0; c.ahead >= kStep; steps++) {
        if (steps == 4) {
            c.ahead = 0;
            break;
        }
        c.before = c.now;
        if (c.now[kHitRoll]) c.now[kHitRoll] = int32_t(Toward(float(c.now[kHitRoll]), 0, c.now[kHitFade]));
        Swing(c.now[kTilt], c.now[kTiltTo], c.now[kTiltSpeed], c.now[kTiltFade]);
        Swing(c.now[kShake], c.now[kShakeTo], c.now[kShakeSpeed], c.now[kShakeFade]);
        c.ahead -= kStep;
    }
    Jolts drawn = c.now;
    for (const int i : {kHitRoll, kTilt, kShake})
        drawn[i] = int32_t(std::lround(float(c.before[i]) + float(c.now[i] - c.before[i]) * (c.ahead / kStep)));
    for (const int i : {kHitFade, kTiltSpeed, kTiltFade, kShakeSpeed, kShakeFade}) drawn[i] = 0;  // the game leaves them as they are
    std::memcpy(&G<uint8_t>(self + kFields), drawn.data(), sizeof drawn);
    __imp__sub_000BC8B4(ctx, base);
    c.left = c.now;
    std::memcpy(&G<uint8_t>(self + kFields), c.now.data(), sizeof c.now);
}

// ---- things that move

// A door or another mover on its way, (seconds): this +418 the ways it makes a second. Quick ones lose part of their push on
// what they hit when they go in smaller steps
X86_EXTERN_FUNC(__imp__sub_001FC670);
X86_FUNC(sub_001FC670) {
    constexpr uint32_t kRate = 0x418, kFlags = 0x2F;
    constexpr float kQuick = 5;
    struct Mover {
        float ahead = 0, time = 0;
    };
    static std::unordered_map<uint32_t, Mover> movers;
    static float last = 0;
    const uint32_t self = ctx.ecx, info = R32(self + kInfo);
    auto moving = [&] { return (G<uint8_t>(self + kFlags) & 1) != 0; };
    if (!info || !moving() || F(self + kRate) < kQuick) {
        movers.erase(self);
        return __imp__sub_001FC670(ctx, base);
    }
    const float now = F(info + kTime), seconds = F(ctx.esp + 4);
    if (now < last) movers.clear();  // another level, or an older moment
    last = now;
    auto [at, fresh] = movers.try_emplace(self);
    at->second.ahead = fresh || now - at->second.time > 1 ? kStep : at->second.ahead + std::max(seconds, 0.0f);
    at->second.time = now;
    float ahead = at->second.ahead;
    const uint32_t esp = ctx.esp;
    for (int steps = 0; ahead >= kStep && moving(); steps++) {
        if (steps == 8) {
            ahead = 0;
            break;
        }
        ctx.esp = esp - 8;  // its own call: where to go back to, and the seconds
        W32(ctx.esp, R32(esp));
        F(ctx.esp + 4) = kStep;
        ctx.ecx = self;
        __imp__sub_001FC670(ctx, base);
        ahead -= kStep;
    }
    ctx.esp = esp;
    if (moving()) movers[self].ahead = ahead;
    else movers.erase(self);
    Return(ctx, 0, 1);
}

// A camera or a turret sweeps, (seconds): it turns by whole units, which are cut short, and one that comes to none starts its
// sound over. +4A0 is only used by another state, which sets it first
static bool Gathered(uint32_t sensor, float& seconds) {
    float& sum = F(sensor + 0x4A0);
    sum += seconds;
    if (sum + seconds * 0.5f < kStep) return false;
    seconds = sum;
    sum = 0;
    return true;
}
X86_EXTERN_FUNC(__imp__sub_0010F02E);
X86_FUNC(sub_0010F02E) {
    if (!Gathered(ctx.ecx, F(ctx.esp + 4))) return Return(ctx, 0, 1);
    __imp__sub_0010F02E(ctx, base);
}
X86_EXTERN_FUNC(__imp__sub_00111A4D);
X86_FUNC(sub_00111A4D) {
    constexpr uint32_t kKind = 0x45C;  // any but 1 goes on to the one above
    if (G<uint8_t>(ctx.ecx + kKind) == 1 && !Gathered(ctx.ecx, F(ctx.esp + 4))) return Return(ctx, 0, 1);
    __imp__sub_00111A4D(ctx, base);
}

// ---- the picture

// An animated texture's time goes on, (seconds). this: +80 its clock, +AC and +B0 its least and most frames a second, +B4 the
// time since the last. The game threw away what was left over at each frame, so they ran slow
X86_FUNC(sub_0017901F) {
    const uint32_t self = ctx.ecx;
    const float seconds = F(ctx.esp + 4);
    auto call = [&](uint32_t slot) {
        ctx.ecx = self;
        CallGuest(ctx, R32(R32(self) + slot), {});
    };
    constexpr uint32_t kBegin = 0x118, kNext = 0x108;
    call(kBegin);
    float& sum = F(self + 0xB4);
    if (F(self + 0xB0) == 0) {
        call(kNext);
    } else if (seconds < 0) {
        G<double>(self + 0x80) += seconds;
        sum = 0;
    } else {
        const float step = 1 / std::max(F(0x487280), std::min(F(self + 0xB0), F(0x48FABC)));
        sum += seconds;
        if (sum >= step) {
            call(kNext);
            sum = std::min(sum - step, step);
        }
    }
    Return(ctx, 0, 1);
}

// The grain over night, thermal and EMF vision is thrown anew each frame, by three random numbers each. This is the random
// number they ask for, and they are known by where they go on
X86_EXTERN_FUNC(__imp__sub_0003FFAC);
X86_FUNC(sub_0003FFAC) {
    static constexpr uint32_t kGrain[3][3] = {{0x26E974, 0x26E9CF, 0x26E9DA}, {0x26F2F3, 0x26F318, 0x26F323}, {0x26F76A, 0x26F79D, 0x26F7B9}};
    static struct {
        Beat beat;
        double held[3] = {};
        bool fresh = false;
    } vision[3];
    const uint32_t from = R32(ctx.esp);
    __imp__sub_0003FFAC(ctx, base);
    if (from < kGrain[0][0] || from > kGrain[2][2]) return;
    for (int v = 0; v < 3; v++)
        for (int i = 0; i < 3; i++) {
            if (from != kGrain[v][i]) continue;
            if (i == 0) vision[v].fresh = vision[v].beat.Due();
            if (vision[v].fresh) vision[v].held[i] = X87_ST(0);
            else X87_ST(0) = vision[v].held[i];
        }
}

// and the same of the distortion in EMF vision
X86_EXTERN_FUNC(__imp__sub_0003FF7E);
X86_FUNC(sub_0003FF7E) {
    constexpr uint32_t kDistortion = 0x26FD6E;
    static Beat beat;
    static uint32_t held = 0;
    const uint32_t from = R32(ctx.esp);
    __imp__sub_0003FF7E(ctx, base);
    if (from != kDistortion) return;
    if (beat.Due()) held = ctx.eax;
    else ctx.eax = held;
}

// ---- how well the player is seen. The renderer finds the lights on each character, and gives them to the character, which
// works out from them how visible it is. In thermal and EMF vision it leaves out lights by how far their heat reaches, and
// the player was hidden in full light.

static bool g_seen = false;  // the character has its lights already

// (vision, ...) eax = the character's lighting: +0 the actor, +88 eight lists; ebx = the scene: +24 its lights, +8D4 those of
// each leaf of the level. A light's +98 are its marks. The caller takes the arguments off
X86_EXTERN_FUNC(__imp__sub_00236169);
X86_FUNC(sub_00236169) {
    constexpr uint32_t kLists = 0x88, kMarks = 0x98, kLeaves = 0xB8, kMost = 512;
    if (!R32(ctx.esp + 4)) return __imp__sub_00236169(ctx, base);
    const X86Context kept = ctx;
    const uint32_t lighting = ctx.eax, scene = ctx.ebx, actor = R32(lighting);
    uint32_t frame[5], lists[8];
    for (uint32_t i = 0; i < 5; i++) frame[i] = R32(ctx.esp + 4 * i);
    for (uint32_t i = 0; i < 8; i++) lists[i] = R32(lighting + kLists + 4 * i);
    static std::vector<std::pair<uint32_t, uint32_t>> marks;
    marks.clear();
    auto keep = [&](uint32_t entry) {
        for (uint32_t n = 0; entry && n < kMost && marks.size() < kMost; n++, entry = R32(entry + 4))
            if (const uint32_t light = R32(entry)) marks.emplace_back(light, R32(light + kMarks));
    };
    keep(R32(scene + 0x24));
    const uint32_t by_leaf = R32(scene + 0x8D4), leaves = actor ? R32(actor + kLeaves) : 0;
    if (by_leaf && leaves)
        for (uint32_t i = 0; i < R32(actor + kLeaves + 4); i++) keep(R32(by_leaf + 4 * R32(leaves + 4 * i)));
    // as without the goggles, for the character
    W32(ctx.esp + 4, 0);
    __imp__sub_00236169(ctx, base);
    // and as the vision has it, for the picture
    for (size_t i = marks.size(); i--;) W32(marks[i].first + kMarks, marks[i].second);
    for (uint32_t i = 0; i < 8; i++) W32(lighting + kLists + 4 * i, lists[i]);
    ctx = kept;
    for (uint32_t i = 0; i < 5; i++) W32(ctx.esp + 4 * i, frame[i]);
    g_seen = true;
    __imp__sub_00236169(ctx, base);
    g_seen = false;
}

// this = a character: takes its lights
X86_EXTERN_FUNC(__imp__sub_00065756);
X86_FUNC(sub_00065756) {
    if (g_seen) return Return(ctx, 0, 2);
    __imp__sub_00065756(ctx, base);
}

// ---- play

// A lock is about to be picked. this +418: the six pins, each with the quarter it wants, 4 where there is none
X86_EXTERN_FUNC(__imp__sub_0010E1C0);
X86_FUNC(sub_0010E1C0) {
    constexpr uint32_t kPins = 0x418;
    const uint32_t self = ctx.ecx;
    __imp__sub_0010E1C0(ctx, base);
    const uint32_t info = R32(self + kInfo);
    if (!enhanced::random_locks || !info || Linked(ctx)) return;
    const uint32_t seed = R32(info + kTime);
    for (uint32_t i = 0; i < 6; i++) {
        uint8_t& pin = G<uint8_t>(self + kPins + i);
        if (pin >= 4) continue;
        uint32_t x = seed + i * 0x9E3779B9;
        x = (x ^ x >> 16) * 0x7FEB352D;
        x = (x ^ x >> 15) * 0x846CA68B;
        pin = uint8_t((x ^ x >> 16) & 3);
    }
}

// How much the right stick turns the camera: (how far it is, from where on it is faster, the most). The mouse goes past this
X86_EXTERN_FUNC(__imp__sub_000BC21C);
X86_FUNC(sub_000BC21C) {
    __imp__sub_000BC21C(ctx, base);
    if (enhanced::stick_speed != 100) X87_ST(0) *= enhanced::stick_speed / 100.0;
}

// The load game page lists the missions the profile has reached. this +18 the menus, whose +C4 has them: eleven of the
// campaign at +38, five of co-op at +90, each with whether it was
X86_EXTERN_FUNC(__imp__sub_0015654C);
X86_FUNC(sub_0015654C) {
    const uint32_t menus = R32(ctx.ecx + 0x18);
    if (!enhanced::all_missions || !menus) return __imp__sub_0015654C(ctx, base);
    std::vector<std::pair<uint32_t, uint32_t>> own;
    auto open = [&](uint32_t from, uint32_t count) {
        for (uint32_t i = 0; i < count; i++) {
            const uint32_t at = menus + 0xC4 + from + 8 * i + 4;
            own.emplace_back(at, R32(at));
            W32(at, 1);
        }
    };
    open(0x38, 11);
    open(0x90, 5);
    __imp__sub_0015654C(ctx, base);
    for (const auto& [at, was] : own) W32(at, was);  // the profile keeps its own
}


// this = anything with states: goes to one, (its name, a number for it). A guard knocked out while at a keypad kept hold of
// it, and it went on being used
X86_EXTERN_FUNC(__imp__sub_00045B75);
X86_FUNC(sub_00045B75) {
    constexpr uint32_t kGuardsMind = 0x4922C8, kAtWork = 0x284;  // the kind of thing; what it is using
    const uint32_t self = ctx.ecx;
    if (R32(self) == kGuardsMind && R32(self + kAtWork) && R32(ctx.esp + 4) && R32(ctx.esp + 4) == script::Name("s_Unconscious")) {
        script::Call(ctx, R32(self + kAtWork), "PostInteract", script::Parms().Object(self));
        W32(self + kAtWork, 0);
    }
    __imp__sub_00045B75(ctx, base);
}

// A script adds an objective to the mission. this = the mission manager: +78 the map's name, +A8 the objectives. The opportunities
// of co-op's Seoul were worth nothing, so that no one could reach 100 percent there
X86_EXTERN_FUNC(__imp__sub_000D29F7);
X86_FUNC(sub_000D29F7) {
    constexpr uint32_t kSize = 0x50, kId = 0x24, kType = 0x30, kWorth = 0x34;
    constexpr uint8_t kOpportunity = 2;
    const uint32_t mission = ctx.ecx;
    __imp__sub_000D29F7(ctx, base);
    auto text = [](uint32_t string) {
        std::string s;
        for (uint32_t p = R32(string + 4) ? R32(string) : 0; p && G<uint16_t>(p); p += 2) s += char(G<uint16_t>(p) | 0x20);
        return s;
    };
    if (text(mission + 0x78).find("seoulthree") == std::string::npos) return;
    for (uint32_t i = 0; i < R32(mission + 0xAC); i++) {
        const uint32_t objective = R32(mission + 0xA8) + kSize * i;
        const std::string id = text(objective + kId);
        if ((id == "2" || id == "9") && G<uint8_t>(objective + kType) == kOpportunity && !R32(objective + kWorth)) W32(objective + kWorth, 5);
    }
}

// The mission's statistics get a line: (list, what, how much, the other player's), all but the first strings. this = the page.
// The difficulty goes under the first, the mission's name
static uint32_t g_longer = 0;  // the list with that line in it
constexpr uint32_t kPage = 0x15A29C, kPageEnd = 0x15B143;
X86_EXTERN_FUNC(__imp__sub_00159645);
X86_FUNC(sub_00159645) {
    constexpr uint32_t kItems = 0x58, kDifficulty = 0x454, kCoopMap = 0x5CC;
    const uint32_t from = R32(ctx.esp), page = ctx.ecx, list = R32(ctx.esp + 4), other = R32(ctx.esp + 0x10);
    const bool first = from > kPage && from < kPageEnd && list && !R32(list + kItems);
    __imp__sub_00159645(ctx, base);
    if (!first) return;
    g_longer = 0;
    const X86Context kept = ctx;
    const uint32_t client = R32(Engine() + 0x44), views = client && R32(client + 0x30) ? R32(client + 0x2C) : 0;
    const uint32_t player = views ? R32(R32(views) + 0x30) : 0, info = player ? R32(player + kInfo) : 0;
    if (!info || R32(info + kCoopMap) & 1) return;
    ctx.esp -= 24;
    const uint32_t name = ctx.esp, value = ctx.esp + 12, frame = ctx.esp;
    for (uint32_t i = 0; i < 6; i++) W32(frame + 4 * i, 0);
    CallGuest(ctx, 0x15D0F8, {value, G<uint8_t>(info + kDifficulty), 0});
    ctx.esp = frame;
    const uint32_t words = CallGuest(ctx, 0x47D6B, {0x4BC074, 0x4C1700, 0x4BBDC4, 0, 0});
    ctx.esp = frame;
    ctx.ecx = name;
    CallGuest(ctx, 0x129DF, {words});
    ctx.esp = frame - 20;
    W32(ctx.esp, from);
    W32(ctx.esp + 4, list);
    W32(ctx.esp + 8, name);
    W32(ctx.esp + 12, value);
    W32(ctx.esp + 16, other);
    ctx.ecx = page;
    __imp__sub_00159645(ctx, base);
    g_longer = list;
    for (const uint32_t string : {name, value}) {
        ctx.esp = frame;
        ctx.ecx = string;
        CallGuest(ctx, 0x11C21, {});
    }
    ctx = kept;
}

// how many there are in an array of a list's lines, its +50. The page goes by it for the name of the next line
X86_EXTERN_FUNC(__imp__sub_001313B6);
X86_FUNC(sub_001313B6) {
    const uint32_t from = R32(ctx.esp), array = ctx.ecx;
    __imp__sub_001313B6(ctx, base);
    if (g_longer && array == g_longer + 0x50 && from > kPage && from < kPageEnd && ctx.eax) ctx.eax--;
}
