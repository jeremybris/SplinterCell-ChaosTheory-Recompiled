// The PC mod EnhancedSCCT (github.com/Joshhhuaaa/EnhancedSCCT, MIT, its notice is in enhanced.cpp) adds Elite to the solo
// game by changing the scripts and adding a fifth difficulty. The console's own code knows three, and an Elite for co-op, which
// is its fifth kind of loadout. So here a solo mission is Elite when it is on Expert and its player has that kind: the game
// treats it as Expert everywhere, the guns come empty, and saved games keep it.
#include "campaign/elite.h"

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <string>
#include <vector>

#include "campaign/checkpoint.h"
#include "campaign/script.h"
#include "common/recomp_menu.h"
#include "core/log.h"
#include "kernel/memory.h"

using namespace kernel;

namespace {

// For the mission about to start; then whether the one under way is. The game starts itself again between its menus and a
// mission, so the choice goes along in the environment
constexpr const char* kKept = "CT_ELITE";
bool g_chosen = [] {
    const char* kept = std::getenv(kKept);
    return kept && *kept == '1';
}();

void SetChosen(bool on) {
    if (g_chosen == on) return;
    g_chosen = on;
#ifdef _WIN32
    _putenv_s(kKept, on ? "1" : "0");
#else
    setenv(kKept, on ? "1" : "0", 1);
#endif
}

// a player: +584 the mission manager, whose +84 is the kind of loadout and +28 the player; LevelInfo +5CC bit 0 a co-op map
constexpr uint32_t kMission = 0x584, kLoadout = 0x84, kOwner = 0x28, kInfo = 0x78, kCoopMap = 0x5CC;
constexpr uint8_t kAssault = 2, kElite = 5;  // 0 the recommended, 1 stealth

bool SoloMission(uint32_t mission) {
    const uint32_t player = mission ? R32(mission + kOwner) : 0, info = player ? R32(player + kInfo) : 0;
    return info && !(R32(info + kCoopMap) & 1);
}

bool Is(uint32_t object, const char* kind) {  // of that class, or of one made from it
    const uint32_t name = script::Name(kind);
    for (uint32_t c = object ? R32(object + 0x24) : 0; name && c; c = R32(c + 0x28))
        if (R32(c + 0x20) == name) return true;
    return false;
}

uint32_t Engine() { return R32(R32(0x624F00) + 0x34); }

std::string Text(uint32_t string) {  // letters small; an underscore goes with them, as it is no letter's
    std::string s;
    for (uint32_t p = string && R32(string + 4) ? R32(string) : 0; p && G<uint16_t>(p); p += 2)
        if (const char c = char(G<uint16_t>(p) | 0x20); c != '\x7F') s += c;
    return s;
}

std::string Map() {
    const uint32_t level = R32(Engine() + 0x16C);
    return level ? Text(level + 0x58) : "";
}

// ammunition a level has lying about: the game itself takes it away in co-op's Elite
void TakeAmmunition(X86Context& ctx) {
    const uint32_t level = R32(Engine() + 0x16C);
    std::vector<uint32_t> found;
    for (uint32_t i = 0; level && i < R32(level + 0x2C); i++)
        if (const uint32_t actor = R32(R32(level + 0x28) + 4 * i); Is(actor, "EAmmo")) found.push_back(actor);
    const X86Context kept = ctx;
    for (const uint32_t actor : found) {
        ctx.ecx = level;
        CallGuest(ctx, R32(R32(level) + 0x8C), {actor, 0});
        ctx = kept;
    }
    LOGR("elite: %zu of ammunition taken away", found.size());
}

// CanSaveGame() is one return, of what allows it: with the byte after it 28 it returns no
class SavingRule {
public:
    void Set(X86Context& ctx, uint32_t player, bool allowed) {
        const X86Context kept = ctx;
        ctx.ecx = player;
        const uint32_t name = script::Name("CanSaveGame"), function = name ? CallGuest(ctx, 0x393E5, {name, 0}) : 0;
        ctx = kept;
        const uint32_t code = function && R32(function + 0x40) > 2 ? R32(function + 0x3C) : 0;
        if (!code || G<uint8_t>(code) != kReturn) return;
        uint8_t& what = G<uint8_t>(code + 1);
        if (what != kNo) own_ = what;
        if (own_) what = allowed ? own_ : kNo;
    }

private:
    static constexpr uint8_t kReturn = 0x04, kNo = 0x28;
    uint8_t own_ = 0;
} g_saving;

// ---- the list of difficulties, on the pages for a new game and for a mission. page: +18 the menus, +30 the list

constexpr uint32_t kList = 0x30, kChosen = 0x90, kShown = 0x8E, kFilled = 0x1C, kExpert = 3;
int g_row = -1;

uint32_t Caption() {
    static const uint32_t caption = recomp_menu::Text("ELITE");
    return caption;
}

void Choose(uint32_t page) {
    const uint32_t list = R32(page + kList);
    SetChosen(list && g_row >= 0 && G<int16_t>(list + kChosen) == g_row);
    if (g_chosen) LOGR("elite: chosen");
}

// ---- medical kits

// interaction: +2C8 its kit, +6C the owner; kit: +3FC the doses left, +74 the group it had in the level editor, which the game
// has no use for and saves: a name there says the kit has had its save
constexpr uint32_t kKit = 0x2C8, kDoses = 0x3FC, kGroup = 0x74;
constexpr const char* kUsed = "AutoSave";
constexpr uint8_t kSaveAction = 0x7F;  // of its actions, by number
uint32_t g_kit = 0;                    // to save at, as soon as the game lets go of the player
int g_wait = 0;

uint32_t UsedName() {
    static const uint32_t name = [] {
        const uint32_t n = script::Name(kUsed);
        return n ? n : script::Name("s_MedKit");
    }();
    return name;
}

bool Offers(uint32_t interaction) {
    const uint32_t kit = R32(interaction + kKit);
    return elite::On() && kit && R32(kit + kGroup) != UsedName();
}

// a kit without a dose left would be gone: it counts as one while it still has its save
class Counted {
public:
    explicit Counted(uint32_t interaction) : kit_(R32(interaction + kKit)) {
        if (kit_ && !R32(kit_ + kDoses) && Offers(interaction)) W32(kit_ + kDoses, 1);
        else kit_ = 0;
    }
    ~Counted() {
        if (kit_) W32(kit_ + kDoses, 0);
    }

private:
    uint32_t kit_;
};

}  // namespace

bool elite::On() { return g_chosen && Engine() && [] {
    const uint32_t client = R32(Engine() + 0x44), views = client && R32(client + 0x30) ? R32(client + 0x2C) : 0;
    const uint32_t player = views ? R32(R32(views) + 0x30) : 0, mission = player ? R32(player + kMission) : 0;
    return mission && SoloMission(mission) && G<uint8_t>(mission + kLoadout) == kElite;
}(); }

void elite::Tick(X86Context& ctx, uint32_t player) {
    static uint32_t level = 0;
    const uint32_t mission = player ? R32(player + kMission) : 0;
    if (!mission) {
        level = 0;
        return;
    }
    const uint32_t info = R32(player + kInfo);
    // The solo mission in Seoul goes on in a second map, with a new manager and no pages before it
    constexpr uint32_t kTime = 0x430;
    if (g_chosen && !G<uint8_t>(mission + kLoadout) && G<float>(info + kTime) < 10 && Map() == "09seoultwo") {
        G<uint8_t>(mission + kLoadout) = kElite;
        LOGR("elite: goes on in the next map");
    }
    const bool on = G<uint8_t>(mission + kLoadout) == kElite;
    // A saved game says which it is; a mission that starts does once its loadout is picked, in the pages before it
    constexpr uint32_t kFlags = 0x398, kMenus = 0xF0;
    static int played = 0;
    played = R32(player + kFlags) & kMenus ? 0 : played + 1;
    if (on || played > 180) SetChosen(on);
    if (on && info != level) {
        TakeAmmunition(ctx);
        level = info;
    }
    g_saving.Set(ctx, player, !on);
    if (!g_kit) return;
    g_saving.Set(ctx, player, true);
    if (checkpoint::Now(ctx, [] { W32(g_kit + kGroup, UsedName()); })) {
        LOGR("elite: saved at a medical kit");
        g_kit = 0;
    } else if (!--g_wait) {
        LOGR("elite: no save at the medical kit, the game does not allow it");
        g_kit = 0;
    }
    g_saving.Set(ctx, player, !on);
}

// the page is set up, its lists filled the first time. this = the page
X86_EXTERN_FUNC(__imp__sub_001556DD);
X86_FUNC(sub_001556DD) {
    const uint32_t page = ctx.ecx;
    const bool filled = G<uint8_t>(page + kFilled);
    __imp__sub_001556DD(ctx, base);
    const uint32_t result = ctx.eax, list = R32(page + kList);
    if (!filled && G<uint8_t>(page + kFilled) && list) {
        ctx.ecx = list;
        g_row = int(CallGuest(ctx, 0x248B9E, {Caption(), kExpert}));
        G<uint8_t>(list + kShown) = uint8_t(g_row + 1);
        ctx.ecx = list;
        CallGuest(ctx, 0x246533, {});  // lays the list out
    }
    ctx.eax = result;
}

// a new game starts, and a mission from the list. this = the page
X86_EXTERN_FUNC(__imp__sub_001553BB);
X86_FUNC(sub_001553BB) {
    Choose(ctx.ecx);
    __imp__sub_001553BB(ctx, base);
}
X86_EXTERN_FUNC(__imp__sub_00155161);
X86_FUNC(sub_00155161) {
    Choose(ctx.ecx);
    __imp__sub_00155161(ctx, base);
}

// a difficulty's name: (string to make, which, short). The pages about the mission under way say Elite; those of lists don't
X86_EXTERN_FUNC(__imp__sub_0015D0F8);
X86_FUNC(sub_0015D0F8) {
    const uint32_t from = R32(ctx.esp), out = R32(ctx.esp + 4);
    static constexpr uint32_t kLists[] = {0x1559BD, 0x1559F1, 0x155A20, 0x156049};
    if (std::find(std::begin(kLists), std::end(kLists), from) != std::end(kLists) || R32(ctx.esp + 8) != kExpert || !elite::On())
        return __imp__sub_0015D0F8(ctx, base);
    const X86Context kept = ctx;
    ctx.ecx = out;
    CallGuest(ctx, 0x129DF, {Caption()});
    ctx = kept;
    Return(ctx, out, 0);
}

// The kind of loadout is picked: (the map's name, the kind, 3 and on co-op's). this = the mission manager: +34 the
// foregrip, +38 the launcher and the other attachments, +44 clips, +54 gadgets, +78 the map's name
X86_EXTERN_FUNC(__imp__sub_000D274A);
X86_FUNC(sub_000D274A) {
    constexpr uint32_t kFirst = 0x34, kLast = 0x70, kLauncher = 0x38, kAtStart = 0x30, kCameras = 0x54, kSmoke = 0x6C;
    const uint32_t mission = ctx.ecx, kind = R32(ctx.esp + 8) & 0xFF, map = R32(ctx.esp + 4);
    const std::string name = Text(map);
    __imp__sub_000D274A(ctx, base);
    if (!(g_chosen && kind <= kAssault) && kind != kElite || !SoloMission(mission)) return;
    for (uint32_t at = kFirst; at <= kLast; at += 4) W32(mission + at, 0);
    G<uint8_t>(mission + kLoadout) = kElite;
    G<uint8_t>(mission + kAtStart) = 2;  // the launcher
    W32(mission + kLauncher, 1);
    // missions that can't be done without some
    auto in = [&](const char* m) { return name.find(m) != std::string::npos; };
    if (in("cargoship") || in("battery")) W32(mission + kCameras, 1);
    if (in("bathhouse")) W32(mission + kCameras, 5), W32(mission + kSmoke, 3);
    LOGR("elite: the loadout of %s", name.c_str());
}

// The pawn gets its gadgets: (pawn, loading). this = the mission manager. With a launcher the game adds a sticky camera of its
// own to those of the loadout
X86_EXTERN_FUNC(__imp__sub_000D1908);
X86_FUNC(sub_000D1908) {
    constexpr uint32_t kLauncher = 0x38, kCameras = 0x54;
    const uint32_t mission = ctx.ecx;
    if (G<uint8_t>(mission + kLoadout) != kElite || !SoloMission(mission)) return __imp__sub_000D1908(ctx, base);
    const uint32_t launcher = R32(mission + kLauncher), cameras = R32(mission + kCameras);
    if (cameras) W32(mission + kCameras, cameras - 1);
    else W32(mission + kLauncher, 0);
    __imp__sub_000D1908(ctx, base);
    W32(mission + kLauncher, launcher);
    W32(mission + kCameras, cameras);
}

// ---- a medical kit's interaction, this: whether it is there for the player, what can be done, (list, player), one of them
// begins, (player, its number), and it ends, (player)
X86_EXTERN_FUNC(__imp__sub_00118363);
X86_FUNC(sub_00118363) {
    if (!R32(ctx.ecx + kKit)) return __imp__sub_00118363(ctx, base);  // it looks for its kit first
    const Counted counted(ctx.ecx);
    __imp__sub_00118363(ctx, base);
}
X86_EXTERN_FUNC(__imp__sub_001185BE);
X86_FUNC(sub_001185BE) {
    const uint32_t self = ctx.ecx, list = R32(ctx.esp + 4), kit = R32(self + kKit);
    if (kit && !R32(kit + kDoses)) Return(ctx, 0, 2);
    else __imp__sub_001185BE(ctx, base);
    if (!Offers(self)) return;
    static const uint32_t text = [] {
        const uint32_t s = mem::AllocSystem(16), words = recomp_menu::Text("SAVE CHECKPOINT");
        uint32_t n = 1;
        while (G<uint16_t>(words + 2 * (n - 1))) n++;
        W32(s, words);
        W32(s + 4, n);
        W32(s + 8, n);
        W32(s + 12, kSaveAction);
        return s;
    }();
    const X86Context kept = ctx;
    ctx.ecx = self;
    CallGuest(ctx, 0x189C56, {list, text, text + 12});
    ctx = kept;
}
X86_EXTERN_FUNC(__imp__sub_00118479);
X86_FUNC(sub_00118479) {
    if ((R32(ctx.esp + 8) & 0xFF) != kSaveAction || !Offers(ctx.ecx)) return __imp__sub_00118479(ctx, base);
    g_kit = R32(ctx.ecx + kKit);
    g_wait = 180;
    Return(ctx, 0, 2);
}
X86_EXTERN_FUNC(__imp__sub_0011829A);
X86_FUNC(sub_0011829A) {
    const Counted counted(ctx.ecx);
    __imp__sub_0011829A(ctx, base);
}
