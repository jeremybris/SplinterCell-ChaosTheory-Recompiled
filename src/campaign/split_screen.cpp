// A second player in the campaign, in the game's own split screen: START on another controller joins or leaves.
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <deque>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "common/hints.h"
#include "common/pads.h"
#include "common/recomp_menu.h"
#include "common/wide.h"
#include "core/input.h"
#include "core/log.h"
#include "xdk/hle.h"

using namespace kernel;

bool g_menu_open = false;  // two play, and the first one's menu fills the screen (widescreen.cpp)

namespace {

// engine
constexpr uint32_t kClient = 0x44, kSplit = 0xA4, kLevel = 0x16C;
// client
constexpr uint32_t kViewports = 0x2C, kViewportCount = 0x30;
// viewport
constexpr uint32_t kPlayer = 0x30, kInput = 0x5C, kDevice = 0x60, kPlayers = 0x64, kMenus = 0x6C, kMenusKind = 0x70, kWidth = 0x8C, kHeight = 0x90, kLeft = 0x94,
                   kPad = 0x1DC;
constexpr uint32_t kPads = 0x557EF8, kPadSize = 0x2C;  // the controllers the game has open
// level info
constexpr uint32_t kCoopMap = 0x5CC, kStarts = 0x5D4;
constexpr uint32_t kSpot = 0x314, kInUse = 0x360;  // player start
constexpr uint32_t kPawn = 0x2B4, kFlags = 0x398, kPlayerViewport = 0x394, kInMenu = 0x70;  // controller
constexpr uint32_t kLocation = 0xE8, kRotation = 0xF4, kPhysics = 0x4C, kTimerRate = 0x58, kOwner = 0x6C, kHealth = 0x420, kEvent = 0x80;  // actor
constexpr uint8_t kWalking = 1;

uint32_t Virtual(X86Context& ctx, uint32_t object, uint32_t slot, std::initializer_list<uint32_t> args) {
    ctx.ecx = object;
    return CallGuest(ctx, R32(R32(object) + slot), args);
}

uint32_t LevelInfo(uint32_t engine) {
    const uint32_t level = R32(engine + kLevel), actors = level ? R32(level + 0x28) : 0;
    return actors ? R32(actors) : 0;
}

void Resize(X86Context& ctx, uint32_t viewport, uint32_t width, uint32_t height) {
    const uint32_t mode = Virtual(ctx, viewport, 0x8C, {});
    Virtual(ctx, R32(viewport + kDevice), 0x68, {viewport, width, height, mode});
}

bool g_spawning = false;
uint32_t g_players[2] = {};  // while there are two

std::string Ascii(uint32_t text) {  // of the engine's string: its address, its length
    std::string s;
    if (R32(text + 4))
        for (uint32_t p = R32(text); G<uint16_t>(p); p += 2) s += char(G<uint16_t>(p));
    return s;
}

// The HUD and menus of all viewports, made again: which layouts they take is settled when they are made. All go first, for
// they share what they load.
constexpr uint32_t kDrawn = 0x40, kGameKind = 0x18;  // the menus' part that draws, and in it: 1 a solo game, 5 a split-screen one

void RemakeMenus(X86Context& ctx, uint32_t client) {
    const uint32_t list = R32(client + kViewports), count = R32(client + kViewportCount), old = R32(R32(list) + kMenus);
    if (!old) return;
    const uint32_t kind = R32(R32(list) + kMenusKind), flags = R32(old + 0x28), byte = G<uint8_t>(old + 0x44);
    // The first player's profile and place among the saved games are in what draws its menus, and nowhere else. They move over:
    // a block of plain data, then four arrays or strings, whose memory the old one must not free.
    constexpr uint32_t kProfile = 0xC4, kProfileSize = 0x19E4 - 0xC4, kStrings[] = {0x19E4, 0x19F0, 0x1A1C, 0x1A28};
    std::vector<uint8_t> profile;
    uint32_t strings[4][3] = {};
    if (const uint32_t drawn = R32(old + kDrawn)) {
        profile.assign(&G<uint8_t>(drawn + kProfile), &G<uint8_t>(drawn + kProfile) + kProfileSize);
        for (int i = 0; i < 4; i++)
            for (int j = 0; j < 3; j++) {
                strings[i][j] = R32(drawn + kStrings[i] + 4 * j);
                W32(drawn + kStrings[i] + 4 * j, 0);
            }
    }
    for (uint32_t i = 0; i < count; i++)
        if (R32(R32(list + 4 * i) + kMenus)) Virtual(ctx, R32(list + 4 * i), 0xC8, {});
    constexpr uint32_t kFromSave = 0x55D914;  // set once a save is loaded: new menus then do not open the mission's briefing
    const uint32_t from_save = R32(kFromSave);
    W32(kFromSave, 1);
    for (uint32_t i = 0; i < count; i++) Virtual(ctx, R32(list + 4 * i), 0xC4, {kind, byte, flags >> 1 & 1, flags & 1});
    W32(kFromSave, from_save);
    const uint32_t menus = R32(R32(list) + kMenus), drawn = menus ? R32(menus + kDrawn) : 0;
    if (!drawn || profile.empty()) return;
    std::memcpy(&G<uint8_t>(drawn + kProfile), profile.data(), kProfileSize);
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 3; j++) W32(drawn + kStrings[i] + 4 * j, strings[i][j]);
}

struct Vector {
    float x, y, z;
};

// ---- the game's own functions, native or script, by name

uint32_t Name(const char* text) {  // its place in the engine's list of names, 0 if it has none
    static std::map<std::string, uint32_t> known;
    const uint32_t names = R32(0x5CD588), count = R32(0x5CD58C);
    auto is = [&](uint32_t i) { return i < count && R32(names + 4 * i) && !std::strcmp(&G<char>(R32(names + 4 * i) + 0xC), text); };
    uint32_t& i = known[text];
    if (!is(i)) {
        for (i = 0; i < count && !is(i);) i++;
        if (i == count) i = 0;
    }
    return i;
}

// arguments, as the script's compiler writes them
struct Parms {
    std::string code;
    Parms& Put(uint8_t op, const void* data, size_t n) {
        code += char(op);
        code.append(static_cast<const char*>(data), n);
        return *this;
    }
    Parms& Int(int32_t v) { return Put(0x1D, &v, 4); }
    Parms& Float(float v) { return Put(0x1E, &v, 4); }
    Parms& Byte(uint8_t v) { return Put(0x24, &v, 1); }
    Parms& Bool(bool v) { return Put(v ? 0x27 : 0x28, nullptr, 0); }
    Parms& Object(uint32_t v) { return Put(0x20, &v, 4); }
    Parms& Id(const char* v) { const uint32_t i = Name(v); return Put(0x21, &i, 4); }
    Parms& Vec(Vector v) { return Put(0x23, &v, 12); }
    Parms& Str(const char* v) { return Put(0x1F, v, std::strlen(v) + 1); }
    Parms& Skip() { return Put(0x0B, nullptr, 0); }  // an optional one
};

struct Result {
    uint8_t bytes[64];
    template <class T> T At(size_t offset = 0) const {
        T v;
        std::memcpy(&v, bytes + offset, sizeof(v));
        return v;
    }
};

Result Call(X86Context& ctx, uint32_t object, const char* function, const Parms& args = {}) {
    Result r{};
    const uint32_t id = Name(function);
    if (!object || !id) return r;
    const X86Context kept = ctx;
    ctx.ecx = object;
    const uint32_t f = CallGuest(ctx, 0x393E5, {id, 0});
    if (f) {
        ctx.esp = (kept.esp - 0x200) & ~0xFu;
        const uint32_t frame = ctx.esp + 0x20, result = ctx.esp + 0x40, code = ctx.esp + 0x80;
        std::memset(&G<uint8_t>(result), 0, 64);
        std::string c = args.code + '\x16';
        c.append(8, '\x0B');
        std::memcpy(&G<uint8_t>(code), c.data(), std::min<size_t>(c.size(), 0x170));
        const uint32_t fields[] = {0x486528, f, object, code, result};
        for (uint32_t i = 0; i < 5; i++) W32(frame + 4 * i, fields[i]);
        ctx.ecx = object;
        CallGuest(ctx, 0x454E8, {frame, result, f});
        std::memcpy(r.bytes, &G<uint8_t>(result), 64);
    } else {
        LOGR("split: no function %s", function);
    }
    ctx = kept;
    return r;
}

bool InState(uint32_t object, const char* state) {
    const uint32_t frame = R32(object + 0xC), node = frame ? R32(frame + 0x1C) : 0;
    return node && R32(node + 0x20) == Name(state);
}

void GotoState(X86Context& ctx, uint32_t object, const char* state) {
    const X86Context kept = ctx;
    Virtual(ctx, object, 0x30, {Name(state), 0});
    ctx = kept;
}

Vector Place(uint32_t actor) {
    return {G<float>(actor + kLocation), G<float>(actor + kLocation + 4), G<float>(actor + kLocation + 8)};
}
float Apart(Vector a, Vector b) { return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z); }

// where the first player has stood, the newest last
constexpr size_t kTrail = 32;
std::deque<Vector> g_trail;

void KeepTrail(uint32_t pawn) {
    if (G<uint8_t>(pawn + kPhysics) != kWalking) return;
    const Vector at = Place(pawn);
    if (!g_trail.empty() && Apart(g_trail.back(), at) < 40) return;
    if (!g_trail.empty() && Apart(g_trail.back(), at) > 400) g_trail.clear();  // another map, or moved there
    g_trail.push_back(at);
    if (g_trail.size() > kTrail) g_trail.pop_front();
}

// player and pawn at that place, by the level's own start, moved there for the while
uint32_t Spawn(X86Context& ctx, uint32_t engine, uint32_t viewport, uint32_t start, Vector at) {
    std::vector<std::pair<uint32_t, uint32_t>> kept;
    auto set = [&](uint32_t address, uint32_t value) {
        kept.push_back({address, R32(address)});
        W32(address, value);
    };
    const uint32_t first = R32(R32(R32(engine + kClient) + kViewports)), pawn = R32(R32(first + kPlayer) + kPawn);
    set(start + kLocation, std::bit_cast<uint32_t>(at.x));
    set(start + kLocation + 4, std::bit_cast<uint32_t>(at.y));
    set(start + kLocation + 8, std::bit_cast<uint32_t>(at.z));
    for (uint32_t i = 0; i < 12; i += 4) set(start + kRotation + i, R32(pawn + kRotation + i));
    set(start + kEvent, 0);
    set(start + kInUse, R32(start + kInUse) & ~1u);
    g_spawning = true;
    Virtual(ctx, engine, 0xF8, {viewport, R32(engine + kLevel), 0, R32(start + kSpot)});
    g_spawning = false;
    for (auto& [address, value] : kept) W32(address, value);
    const uint32_t player = R32(viewport + kPlayer);
    return player ? R32(player + kPawn) : 0;
}

void Join(X86Context& ctx, uint32_t engine, uint32_t pad) {
    const uint32_t client = R32(engine + kClient), info = LevelInfo(engine);
    const uint32_t first = R32(R32(client + kViewports)), player = R32(first + kPlayer), pawn = R32(player + kPawn);
    const uint32_t start = R32(info + kStarts);
    if (!pawn || !start) return;
    const Vector here = Place(pawn);
    Vector at = {here.x + 80, here.y, here.z};
    for (const Vector& t : g_trail)
        if (Apart(t, here) >= 70) at = t;
    LOGR("split: pad %u joins at %.0f %.0f %.0f, the first is at %.0f %.0f %.0f, start %08X", pad, at.x, at.y, at.z, here.x, here.y, here.z, start);
    if (!R32(kPads + pad * kPadSize)) {
        ctx.ecx = first;
        CallGuest(ctx, 0x24124, {pad, 1u << pad, 0});  // the game's own answer to a controller plugged in
    }
    uint8_t open[4 * kPadSize];  // a new viewport starts the list of them afresh
    std::memcpy(open, &G<uint8_t>(kPads), sizeof(open));
    const uint32_t second = Virtual(ctx, client, 0x80, {0});
    std::memcpy(&G<uint8_t>(kPads), open, sizeof(open));
    const uint32_t pawn2 = Spawn(ctx, engine, second, start, at);
    W32(engine + kSplit, 1);
    ctx.ecx = R32(second + kPlayers);  // the second player by number: the HUD keeps its things by that
    CallGuest(ctx, 0x16769D, {0, R32(second + kPlayer), 2});
    ctx.ecx = R32(second + kPlayers);
    CallGuest(ctx, 0x1677B4, {0});
    Virtual(ctx, R32(second + kInput), 0x64, {second, 0});
    W32(second + 0x34, 0);
    W32(second + kPad, pad);
    if (pawn2) W32(pawn2 + 0x30, R32(pawn2 + 0x30) | 2);  // bRenderViewport: the second view is its own
    W32(second + kDevice, R32(first + kDevice));
    const uint32_t width = R32(first + kWidth) / 2, height = R32(first + kHeight);
    W32(second + kLeft, width);
    Resize(ctx, first, width, height);
    Resize(ctx, second, width, height);
    pads::Claim(int(pad));
    g_players[0] = player;
    g_players[1] = R32(second + kPlayer);
    RemakeMenus(ctx, client);
    LOGR("split: joined, controller %08X", R32(kPads + pad * kPadSize));
}

std::vector<uint32_t> Carried(uint32_t level, uint32_t player, uint32_t pawn) {  // the actors that are the player's or the pawn's
    std::vector<uint32_t> carried;
    for (uint32_t i = 0; player && i < R32(level + 0x2C); i++) {
        const uint32_t actor = R32(R32(level + 0x28) + 4 * i);
        for (uint32_t a = actor, n = 0; a && n < 8; a = R32(a + kOwner), n++)
            if (a == player || a == pawn) {
                if (actor != player && actor != pawn) carried.push_back(actor);
                break;
            }
    }
    return carried;
}

int g_rejoin = 0;  // the controller whose player comes back once the next map is in play

void Leave(X86Context& ctx, uint32_t engine) {
    const uint32_t client = R32(engine + kClient), list = R32(client + kViewports), level = R32(engine + kLevel);
    if (R32(client + kViewportCount) != 2 || !g_players[1]) return;
    const uint32_t first = R32(list), second = R32(list + 4), player = R32(second + kPlayer), pawn = player ? R32(player + kPawn) : 0;
    LOGR("split: leaves, player %08X pawn %08X", player, pawn);
    const uint32_t width = R32(first + kWidth) * 2, height = R32(first + kHeight);
    if (R32(second + kMenus)) Virtual(ctx, second, 0xC8, {});
    const std::vector<uint32_t> carried = Carried(level, player, pawn);  // it goes, the last made first, then both
    if (player) W32(player + kPlayerViewport, 0);
    for (size_t i = carried.size(); i--;)
        if (!(R32(carried[i] + 0x28) & 4) && R32(carried[i] + kOwner)) Virtual(ctx, level, 0x8C, {carried[i], 1});
    if (player) Virtual(ctx, level, 0x8C, {player, 0});
    if (pawn) Virtual(ctx, level, 0x8C, {pawn, 0});
    const uint32_t game = R32(LevelInfo(engine) + 0x5D0);
    if (game) {  // the players in the game: those that are left
        const uint32_t players = R32(game + 0x2E0);
        uint32_t n = 0;
        for (uint32_t i = 0; i < R32(game + 0x2E4); i++)
            if (const uint32_t p = R32(players + 4 * i); p && p != player) W32(players + 4 * n++, p);
        W32(game + 0x2E4, n);
    }
    ctx.ecx = R32(second + kPlayers);
    CallGuest(ctx, 0x167678, {0, 0});
    W32(second + kDevice, 0);  // the first's too
    uint8_t open[4 * kPadSize];  // a viewport that goes closes all controllers
    std::memcpy(open, &G<uint8_t>(kPads), sizeof(open));
    std::memset(&G<uint8_t>(kPads), 0, sizeof(open));
    Virtual(ctx, second, 0xC, {1});
    std::memcpy(&G<uint8_t>(kPads), open, sizeof(open));
    W32(engine + kSplit, 0);
    pads::Claim(0);
    g_players[0] = g_players[1] = 0;
    Resize(ctx, first, width, height);
    RemakeMenus(ctx, client);
    LOGR("split: left, %u viewports, %u players in the list, %zu things", R32(client + kViewportCount), game ? R32(game + 0x2E4) : 0, carried.size());
}

// ---- one is down, the other helps

struct Fallen {
    float helped = 0;   // seconds the partner has held the button
    float waking = -1;  // seconds until the player is up, below 0 while down
    bool face_down = false;
    const char* text = nullptr;
};
Fallen g_fallen[2];
constexpr float kHelpTime = 1.5f, kReach = 170;

void Wake(X86Context& ctx, uint32_t player, uint32_t pawn, uint32_t helper, Fallen& f) {
    const uint32_t camera = R32(player + 0x784);
    f.face_down = Call(ctx, pawn, "GetBoneCoords", Parms().Id("B Pelvis")).At<float>(32) > 0;
    Call(ctx, camera, "StopFixeTarget");
    Call(ctx, camera, "StopFixeLocation");
    Call(ctx, pawn, "StopAnimating");
    Call(ctx, pawn, "FromHavokToAnim", Parms().Vec(Place(helper)));
    const char* anim = f.face_down ? "CoopWakeFtAlUp0S" : "CoopWakeBkAlUp0S";
    f.waking = 0.1f;
    if (Call(ctx, pawn, "HasAnim", Parms().Id(anim)).At<uint32_t>()) {
        Call(ctx, pawn, "PlayAnimOnly", Parms().Id(anim).Skip().Float(0.3f));
        f.waking = std::clamp(Call(ctx, pawn, "GetAnimTime", Parms().Id(anim)).At<float>(), 0.1f, 8.0f);
    }
    const uint8_t difficulty = G<uint8_t>(LevelInfo(R32(R32(0x624F00) + 0x34)) + 0x454);
    W32(pawn + kHealth, difficulty == 1 ? 225 : difficulty == 3 ? 75 : 150);  // the co-op missions' own
    G<float>(pawn + 0x24C) = 1;                   // HeatIntensity
    Call(ctx, pawn, "SetCollision", Parms().Bool(true));
    G<uint8_t>(pawn + 0x22D) = 3;  // ColFlagPlayer
    Call(ctx, pawn, "SetPhysics", Parms().Byte(1));
    Call(ctx, pawn, "SwitchAnims");
    W32(player + 0x8F0, uint32_t(-1));  // iGameOverMsg
    GotoState(ctx, pawn, "DefaultState");
    LOGR("split: %08X wakes, %s, %.2f s", player, anim, f.waking);
}

void Up(X86Context& ctx, uint32_t player, uint32_t pawn, Fallen& f) {
    if (f.face_down) {
        W32(pawn + kRotation + 4, (R32(pawn + kRotation + 4) + 0x8000) & 0xFFFF);
        Call(ctx, pawn, "ResetRootBone");
    }
    Call(ctx, pawn, "Crouch", Parms().Bool(false));
    Call(ctx, pawn, "ForceWaitingPose", Parms().Byte(1).Bool(true).Float(-1).Skip().Float(-1));
    W32(player + 0x520, R32(player + 0x520) & ~0x1003u);  // no gun, player or special move under way
    GotoState(ctx, player, "s_PlayerWalking");
    f = {};
    LOGR("split: %08X is up", player);
}

void Help(X86Context& ctx, float seconds) {
    uint32_t pawns[2];
    bool down[2];
    for (int i = 0; i < 2; i++) {
        pawns[i] = R32(g_players[i] + kPawn);
        down[i] = pawns[i] && InState(g_players[i], "s_Dead");
    }
    if (!pawns[0] || !pawns[1]) return;
    for (int i = 0; i < 2; i++) {
        Fallen& f = g_fallen[i];
        const uint32_t player = g_players[i];
        if (!down[i]) {
            f.helped = 0;
            f.waking = -1;  // the text is for the partner's sake
            continue;
        }
        if (f.waking >= 0) {
            if ((f.waking -= seconds) < 0) Up(ctx, player, pawns[i], f);
            continue;
        }
        if (down[!i] && g_fallen[!i].waking < 0) {  // both: the mission ends as it does for one alone
            if (G<float>(player + kTimerRate) == 0) Call(ctx, player, "SetTimer", Parms().Float(4).Bool(false));
            continue;
        }
        if (down[!i]) continue;
        G<float>(player + kTimerRate) = 0;  // which would end the mission
        f.text = "YOU ARE DOWN";
        const bool near_by = Apart(Place(pawns[0]), Place(pawns[1])) < kReach;
        g_fallen[!i].text = near_by ? "HOLD A TO REVIVE" : "PARTNER DOWN";
        const int port = i ? 0 : int(R32(R32(R32(R32(R32(R32(0x624F00) + 0x34) + kClient) + kViewports) + 4) + kPad));
        f.helped = near_by && input::Poll(port).analog[0] > 60 ? f.helped + seconds : 0;
        if (f.helped >= kHelpTime) Wake(ctx, player, pawns[i], pawns[!i], f);
    }
}

}  // namespace

// The second player isn't in what is left of the level: leaves now, and comes back in the next. this = the engine
static void LeaveFor(X86Context& ctx) {
    if (!g_players[1]) return;
    const X86Context kept = ctx;
    ctx.esp = (ctx.esp - 0x40) & ~0xFu;
    const int pad = int(R32(R32(R32(R32(ctx.ecx + kClient) + kViewports) + 4) + kPad));
    Leave(ctx, kept.ecx);
    g_rejoin = pad;
    ctx = kept;
}

// a map is loaded in place of this one
X86_EXTERN_FUNC(__imp__sub_0016C31D);
X86_FUNC(sub_0016C31D) {
    LeaveFor(ctx);
    __imp__sub_0016C31D(ctx, base);
}

// a saved game is loaded
X86_EXTERN_FUNC(__imp__sub_0016AB7B);
X86_FUNC(sub_0016AB7B) {
    LeaveFor(ctx);
    __imp__sub_0016AB7B(ctx, base);
}

// The game is saved. The second player is left out, by the engine's own mark for what isn't saved, so that it is a save of
// one player's as ever.
X86_EXTERN_FUNC(__imp__sub_0016EB34);
X86_FUNC(sub_0016EB34) {
    if (!g_players[1]) return __imp__sub_0016EB34(ctx, base);
    constexpr uint32_t kObjectFlags = 0x1C, kTransient = 0x4000;
    const uint32_t engine = ctx.ecx, pawn = R32(g_players[1] + kPawn), game = R32(LevelInfo(engine) + 0x5D0);
    std::vector<uint32_t> out = Carried(R32(engine + kLevel), g_players[1], pawn);
    out.push_back(g_players[1]);
    if (pawn) out.push_back(pawn);
    // and whatever lies within them, such as the player's mission manager
    constexpr uint32_t kObjects = 0x581ACC, kOuter = 0x18;
    std::sort(out.begin(), out.end());
    const auto mine = [out](uint32_t o) { return std::binary_search(out.begin(), out.end(), o); };
    for (uint32_t i = 0; i < R32(kObjects + 4); i++) {
        const uint32_t object = R32(R32(kObjects) + 4 * i);
        for (uint32_t o = object && !mine(object) ? R32(object + kOuter) : 0; o; o = R32(o + kOuter))
            if (mine(o)) {
                out.push_back(object);
                break;
            }
    }
    std::erase_if(out, [](uint32_t o) { return R32(o + kObjectFlags) & kTransient; });
    for (const uint32_t o : out) W32(o + kObjectFlags, R32(o + kObjectFlags) | kTransient);
    const uint32_t players = R32(game + 0x2E4);
    W32(game + 0x2E4, 1);
    W32(engine + kSplit, 0);
    __imp__sub_0016EB34(ctx, base);
    W32(engine + kSplit, 1);
    W32(game + 0x2E4, players);
    for (const uint32_t o : out) W32(o + kObjectFlags, R32(o + kObjectFlags) & ~kTransient);
    LOGR("split: saved without %zu of the second player's", out.size());
}

// The first player's menus are the solo game's: with the engine's split-screen flag they would list, save and load co-op games.
#define SOLO_MENU(address)                                                                          \
    X86_EXTERN_FUNC(__imp__sub_##address);                                                          \
    X86_FUNC(sub_##address) {                                                                       \
        const uint32_t flag = g_players[1] ? R32(R32(0x624F00) + 0x34) + kSplit : 0;                \
        const uint32_t was = flag ? R32(flag) : 0;                                                  \
        if (flag) W32(flag, 0);                                                                     \
        __imp__sub_##address(ctx, base);                                                            \
        if (flag && g_players[1]) W32(flag, was);                                                   \
    }
SOLO_MENU(0012E781)  // the profile's saving
SOLO_MENU(0012F779)
SOLO_MENU(00134E06)  // the pause menu's rows
SOLO_MENU(001354D2)  // the pause menu
SOLO_MENU(001377B2)
SOLO_MENU(001546AF)  // the list of saved games
SOLO_MENU(00154650)
SOLO_MENU(00156D1E)  // one of them chosen

// a frame of the engine, float seconds. ret 4
X86_EXTERN_FUNC(__imp__sub_0016E1C5);
X86_FUNC(sub_0016E1C5) {
    const uint32_t engine = ctx.ecx, client = R32(engine + kClient), info = LevelInfo(engine);
    if (client && info && R32(client + kViewportCount) && !(R32(info + kCoopMap) & 1)) {
        const uint32_t player = R32(R32(R32(client + kViewports)) + kPlayer), pawn = player ? R32(player + kPawn) : 0;
        if (pawn) KeepTrail(pawn);
    }
    const int start = pads::TakeStart();
    if (client && info && R32(client + kViewportCount) && !(R32(info + kCoopMap) & 1)) {
        const uint32_t list = R32(client + kViewports), player = R32(R32(list) + kPlayer);
        const bool two = g_players[1] && R32(client + kViewportCount) == 2;
        const X86Context kept = ctx;
        ctx.esp = (ctx.esp - 0x40) & ~0xFu;
        if (two) {
            const int pad = int(R32(R32(list + 4) + kPad));
            g_fallen[0].text = g_fallen[1].text = nullptr;
            if (const uint32_t menus = R32(R32(list) + kMenus), drawn = menus ? R32(menus + kDrawn) : 0; drawn)
                W32(drawn + kGameKind, R32(player + kFlags) & kInMenu ? 1 : 5);  // the first player's menus save and load solo games
            if (start == pad || !pads::Connected(pad)) {
                const bool down = InState(player, "s_Dead");
                Fallen f = g_fallen[0];
                Leave(ctx, engine);
                if (down && f.waking >= 0) Up(ctx, player, R32(player + kPawn), f);
                else if (down) Call(ctx, player, "SetTimer", Parms().Float(4).Bool(false));  // nobody is left to help: the mission ends
            } else {
                Help(ctx, std::bit_cast<float>(R32(kept.esp + 4)));
            }
        } else if (player && R32(player + kPawn) && !(R32(player + kFlags) & kInMenu) && !InState(player, "s_Dead")) {
            static int steady = 0;  // frames in play, before one comes back by itself
            steady = g_rejoin ? steady + 1 : 0;
            const int pad = start > 0 ? start : steady > 30 && pads::Connected(g_rejoin) ? g_rejoin : 0;
            if (pad) {
                g_rejoin = 0;
                Join(ctx, engine, uint32_t(pad));
            }
        }
        if (!g_players[1]) g_fallen[0] = g_fallen[1] = Fallen{};
        g_menu_open = two && g_players[1] && R32(player + kFlags) & kInMenu;
        const bool shown = two && g_players[1] && !(R32(player + kFlags) & kInMenu);
        for (int i = 0; i < 2; i++) hints::Set(i, shown ? g_fallen[i].text : nullptr);
        ctx = kept;
    } else {
        g_menu_open = false;
        hints::Set(0, nullptr);
        hints::Set(1, nullptr);
    }
    __imp__sub_0016E1C5(ctx, base);
}

// "Saving game" and the like, painted through the first viewport alone. A frame goes out with the last viewport, so there
// must be no other. this = the engine
X86_EXTERN_FUNC(__imp__sub_00169153);
X86_FUNC(sub_00169153) {
    const uint32_t engine = ctx.ecx, client = R32(engine + kClient), views = R32(client + kViewportCount);
    if (!g_players[1] || views != 2) return __imp__sub_00169153(ctx, base);
    W32(client + kViewportCount, 1);
    W32(engine + kSplit, 0);
    wide::Split(false);
    __imp__sub_00169153(ctx, base);
    W32(client + kViewportCount, views);
    W32(engine + kSplit, 1);
}

// a player logs in to the level. viewport, URL, error text, index, id. ret 14
X86_EXTERN_FUNC(__imp__sub_001F6F96);
X86_FUNC(sub_001F6F96) {
    // The half screen's HUD reads a co-op player's own fields from any player. A solo player gets room for them, which is zero.
    const uint32_t info = R32(ctx.ecx + 0x28) ? R32(R32(ctx.ecx + 0x28)) : 0, game = info ? R32(info + 0x5D0) : 0;
    const uint32_t players = game ? R32(game + 0x2EC) : 0;  // the class of player this game makes; +38 an object's size
    if (players && R32(players + 0x38) == 0x910) W32(players + 0x38, 0x978);
    __imp__sub_001F6F96(ctx, base);
}

// the sounds again for what is between them and each viewport's player, whom a new viewport doesn't have yet
X86_EXTERN_FUNC(__imp__sub_0025E703);
X86_FUNC(sub_0025E703) {
    if (g_spawning) return Return(ctx, 0, 0);
    __imp__sub_0025E703(ctx, base);
}

bool Ours(uint32_t player) { return player && (player == g_players[0] || player == g_players[1]); }

// a player's partner, by whom the level has. this = the player
X86_EXTERN_FUNC(__imp__sub_001BDC1F);
X86_FUNC(sub_001BDC1F) {
    if (Ours(ctx.ecx)) return Return(ctx, g_players[ctx.ecx == g_players[0]], 0);
    __imp__sub_001BDC1F(ctx, base);
}

// what a player could do together with the partner now: never anything that only co-op players know. ret 0
X86_EXTERN_FUNC(__imp__sub_0009E700);
X86_FUNC(sub_0009E700) {
    if (Ours(ctx.ecx)) return Return(ctx, 0, 0);
    __imp__sub_0009E700(ctx, base);
}

// whether one such action could be done. action, checks. ret 8
X86_EXTERN_FUNC(__imp__sub_0009DA49);
X86_FUNC(sub_0009DA49) {
    if (Ours(ctx.ecx)) return Return(ctx, 0, 2);
    __imp__sub_0009DA49(ctx, base);
}

// An actor's script function is run: function, parameters, result. In split screen the game asks both players what only a
// co-op player's script answers; the function isn't found then, and the answer stays the 0 it was set to. ret 0C
X86_EXTERN_FUNC(__imp__sub_00182CE1);
X86_FUNC(sub_00182CE1) {
    if (!R32(ctx.esp + 4) && Ours(ctx.ecx)) return Return(ctx, 0, 3);
    __imp__sub_00182CE1(ctx, base);
}

// this = a solo mission's menus, made: +34 the names of their files, +38 how many. The game itself has half the screen's HUD,
// OPSAT and so on only for co-op. ret 4
X86_EXTERN_FUNC(__imp__sub_0012C953);
X86_FUNC(sub_0012C953) {
    const uint32_t menus = ctx.ecx, engine = R32(ctx.esp + 4);
    if (R32(engine + kSplit) && !(R32(LevelInfo(engine) + kCoopMap) & 1)) {
        const X86Context kept = ctx;
        ctx.esp = (ctx.esp - 0x40) & ~0xFu;
        const bool second = R32(menus + 0x2C) != R32(R32(R32(engine + kClient) + kViewports));  // +2C the viewport
        for (const char* name : {"hud", "opsat", "mission_review", "computer"})
            for (uint32_t i = 0; i < R32(menus + 0x38); i++) {
                const uint32_t text = R32(menus + 0x34) + 12 * i;
                if (Ascii(text) != std::string(name) + ".mgb") continue;
                ctx.ecx = text;
                CallGuest(ctx, 0x126FF, {recomp_menu::Text((std::string(name) + (second ? "_split2.mgb" : "_split.mgb")).c_str())});
            }
        ctx = kept;
    }
    __imp__sub_0012C953(ctx, base);
}

// this = a player's menus: hands out a co-op mission's equipment, by whether the screen is split
X86_EXTERN_FUNC(__imp__sub_0012F259);
X86_FUNC(sub_0012F259) {
    if (g_players[0]) return Return(ctx, 0, 0);
    __imp__sub_0012F259(ctx, base);
}

// a player's menus and HUD are drawn on this canvas. ret 4
X86_EXTERN_FUNC(__imp__sub_0012C791);
X86_FUNC(sub_0012C791) {
    const uint32_t viewport = R32(ctx.ecx + 0x2C);
    const bool two = Ours(R32(viewport + kPlayer)) && g_players[1];
    const int which = two && R32(viewport + kPlayer) == g_players[1];
    const uint32_t own = R32(R32(viewport + kPlayer) + kFlags), other = two ? R32(g_players[!which] + kFlags) : 0;
    if (which && g_menu_open || other & kInMenu && (which || !(own & kInMenu))) return Return(ctx, 0, 1);  // the other's menu is over both halves
    __imp__sub_0012C791(ctx, base);
}
