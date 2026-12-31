// The game writes a checkpoint to the console's scratch disk, where only a death or RESTART finds it again: once the game is
// closed nothing loads it. It makes one a mission, at the start; here each completed objective makes one as well, by the same
// command, and RETRY after a death finds the newest. Each one is also kept in the folder of the player's profile, over the one before, and the
// main menu's LAST CHECKPOINT (quit_menu.cpp) starts it.
#include "campaign/checkpoint.h"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "campaign/elite.h"
#include "campaign/script.h"
#include "common/enhanced.h"
#include "common/recomp_menu.h"
#include "core/log.h"
#include "kernel/kernel.h"
#include "kernel/memory.h"

using namespace kernel;
namespace fs = std::filesystem;

namespace {

constexpr char kScratch[] = "z:\\AutoSave.sav";  // the game's own checkpoint
constexpr uint32_t kSaveSize = 2500000;            // of every save
constexpr uint32_t kProfile = 0x19E4;              // of the menus: the profile's name

struct Head {  // of the kept file, the save follows
    char magic[8];
    char map[120];
};
constexpr char kMagic[8] = {'S', 'C', 'C', 'T', 'C', 'K', 'P', '1'};

std::u16string Wide(uint32_t text) {
    std::u16string s;
    for (uint32_t p = text; p && G<uint16_t>(p); p += 2) s += char16_t(G<uint16_t>(p));
    return s;
}
std::u16string String(uint32_t string) { return R32(string + 4) ? Wide(R32(string)) : std::u16string(); }  // the engine's: address, length
std::string Ascii(const std::u16string& wide) {
    std::string s;
    for (const char16_t c : wide) s += c < 128 ? char(c) : '?';
    return s;
}

fs::path Host(const std::string& xbox) {
    const std::string host = ResolvePath(xbox, 0);
    return host.empty() ? fs::path() : fs::path(reinterpret_cast<const char8_t*>(host.c_str()));
}

// the kept file of the menus' profile, empty without one
fs::path KeptFile(X86Context& ctx, uint32_t menus) {
    if (!menus || String(menus + kProfile).empty()) return {};
    static const uint32_t kind = [] {
        const uint32_t s = mem::AllocSystem(12);
        W32(s, recomp_menu::Text("single"));
        W32(s + 4, 7);
        W32(s + 8, 7);
        return s;
    }();
    static const uint32_t out = mem::AllocSystem(12);
    for (int i = 0; i < 3; i++) W32(out + 4 * i, 0);
    // the path of the profile's first saved game
    const bool found = CallGuest(ctx, 0x218AEA, {kind, menus + kProfile, 0, out});
    const std::string first = found ? Ascii(String(out)) : "";
    ctx.ecx = out;
    CallGuest(ctx, 0x11C21, {});  // frees the text
    const size_t cut = first.rfind('\\');
    return cut == std::string::npos ? fs::path() : Host(first.substr(0, cut + 1) + "checkpoint.sav");
}

bool ReadHead(std::ifstream& in, Head& head) {
    return in.read(reinterpret_cast<char*>(&head), sizeof head) && !std::memcmp(head.magic, kMagic, sizeof kMagic) && head.map[0] &&
           std::memchr(head.map, 0, sizeof head.map);
}

bool Read(const fs::path& path, Head& head, std::vector<char>* save) {
    std::error_code ec;
    if (path.empty() || fs::file_size(path, ec) != sizeof(Head) + kSaveSize || ec) return false;
    std::ifstream in(path, std::ios::binary);
    if (!ReadHead(in, head)) return false;
    if (!save) return true;
    save->resize(kSaveSize);
    return bool(in.read(save->data(), kSaveSize));
}

// all of it or nothing: the one before stays if the disk is full or the game is closed meanwhile
bool Write(const fs::path& path, const Head* head, const std::vector<char>& save) {
    fs::path part = path;
    part += ".new";
    std::error_code ec;
    {
        std::ofstream out(part, std::ios::binary | std::ios::trunc);
        if (head) out.write(reinterpret_cast<const char*>(head), sizeof *head);
        out.write(save.data(), std::streamsize(save.size()));
        out.close();
        if (!out) {
            fs::remove(part, ec);
            return false;
        }
    }
    fs::rename(part, path, ec);
    return !ec;
}

uint32_t FirstMenus(uint32_t engine) {  // of the first player, what draws them: it holds the profile
    const uint32_t client = R32(engine + 0x44), list = client && R32(client + 0x30) ? R32(client + 0x2C) : 0;
    const uint32_t menus = list ? R32(R32(list) + 0x6C) : 0;
    return menus ? R32(menus + 0x40) : 0;
}

// ---- a completed objective

// mission manager: +28 its player, +A8 the objectives, each with its status, 1 completed; +B4 the mission's, 0 under way
constexpr uint32_t kOwner = 0x28, kObjectives = 0xA8, kObjectiveSize = 0x50, kStatus = 0x3C, kMissionStatus = 0xB4;
constexpr uint32_t kInfoTime = 0x430, kInfoFlags = 0xA8C, kStarted = 4, kCoopMap = 0x5CC;             // level info
constexpr uint32_t kPlayerPawn = 0x2B4, kPlayerFlags = 0x398, kBusy = 0xF0, kMission = 0x584, kHealth = 0x420;  // player, pawn
constexpr float kSettle = 1, kUnhurt = 4;  // seconds since the objective, and since the last wound

struct Due {
    uint32_t info = 0;  // of the level it was completed in, 0 none
    float at = 0, hurt = 0;
    int health = 0;
} g_due;

int Completed(uint32_t mission) {
    int n = 0;
    for (uint32_t i = 0; i < R32(mission + kObjectives + 4); i++) n += G<uint8_t>(R32(mission + kObjectives) + i * kObjectiveSize + kStatus) == 1;
    return n;
}

void Make(X86Context& ctx, uint32_t engine) {
    ctx.ecx = engine + 0x28;
    CallGuest(ctx, R32(R32(engine + 0x28)), {0x4A195C, R32(0x527CD8)});  // SAVEGAME FILENAME=AUTO, as at the start
}

// The next moment the game itself would let the player save, unless they are being shot: nobody wants to come back to that.
void SaveWhenDue(X86Context& ctx, uint32_t info) {
    const float now = G<float>(info + kInfoTime);
    if (g_due.info != info || now < g_due.at) {  // another level, or an older moment of this one
        g_due = {};
        return;
    }
    const uint32_t engine = R32(R32(0x624F00) + 0x34), client = R32(engine + 0x44);
    const uint32_t views = client ? R32(client + 0x2C) : 0, player = views && R32(client + 0x30) ? R32(R32(views) + 0x30) : 0;
    const uint32_t pawn = player ? R32(player + kPlayerPawn) : 0, mission = player ? R32(player + kMission) : 0;
    if (!pawn || !mission) return;
    if (G<uint8_t>(mission + kMissionStatus)) {  // over: the next one makes its own
        g_due = {};
        return;
    }
    const int health = int(R32(pawn + kHealth));
    if (health < g_due.health) g_due.hurt = now;
    g_due.health = health;
    if (health <= 0 || now < g_due.at + kSettle || now < g_due.hurt + kUnhurt) return;
    if (!(R32(info + kInfoFlags) & kStarted) || (R32(player + kPlayerFlags) & kBusy)) return;
    for (uint32_t i = 0; i < R32(client + 0x30); i++)
        if (script::InState(R32(R32(views + 4 * i) + 0x30), "s_Dead")) return;
    if (elite::On()) {
        g_due = {};
        return;
    }
    if (!script::Call(ctx, player, "CanSaveGame").At<uint32_t>()) return;
    g_due = {};
    LOGR("checkpoint: an objective is completed");
    Make(ctx, engine);
}

// the first player of a solo mission under way, 0 for none
uint32_t Solo(uint32_t engine) {
    const uint32_t client = R32(engine + 0x44), views = client && R32(client + 0x30) ? R32(client + 0x2C) : 0;
    const uint32_t player = views ? R32(R32(views) + 0x30) : 0, info = player ? R32(player + 0x78) : 0;
    const bool solo = info && !(R32(info + kCoopMap) & 1) && (R32(info + kInfoFlags) & kStarted) && R32(player + kPlayerPawn);
    return solo ? player : 0;
}

}  // namespace

uint32_t checkpoint::Player() { return Solo(R32(R32(0x624F00) + 0x34)); }

bool checkpoint::Now(X86Context& ctx, void (*before)()) {
    const uint32_t engine = R32(R32(0x624F00) + 0x34), player = Solo(engine), pawn = player ? R32(player + kPlayerPawn) : 0;
    if (!player || int(R32(pawn + kHealth)) <= 0 || (R32(player + kPlayerFlags) & kBusy) || !script::Call(ctx, player, "CanSaveGame").At<uint32_t>())
        return false;
    g_due = {};
    if (before) before();
    Make(ctx, engine);
    return true;
}

void checkpoint::QuickSave(X86Context& ctx) {
    if (Now(ctx)) LOGR("checkpoint: quick save");
    else LOGR("checkpoint: no quick save, the game does not allow saving now");
}

// as RETRY after a death does
void checkpoint::QuickLoad(X86Context& ctx) {
    constexpr uint32_t kHasOne = 0x1F38;
    const uint32_t engine = R32(R32(0x624F00) + 0x34), menus = Solo(engine) ? FirstMenus(engine) : 0;
    if (!menus) return;
    LOGR("checkpoint: quick load, %s", R32(menus + kHasOne) ? "this game's" : "the kept one");
    if (R32(menus + kHasOne)) {
        ctx.ecx = menus;
        CallGuest(ctx, 0x12EBAF, {0});
    } else if (Kept(ctx, menus)) {
        Continue(ctx, menus);
    }
}

// ObjectiveRemove(ID, status): an objective is completed or canceled. this = the player's mission manager
X86_EXTERN_FUNC(__imp__sub_000D1CEB);
X86_FUNC(sub_000D1CEB) {
    const uint32_t mission = ctx.ecx;
    const int before = Completed(mission);
    __imp__sub_000D1CEB(ctx, base);
    const uint32_t player = R32(mission + kOwner), info = player ? R32(player + 0x78) : 0;
    if (!enhanced::objective_checkpoints || Completed(mission) <= before || !info || (R32(info + kCoopMap) & 1)) return;
    const uint32_t pawn = R32(player + kPlayerPawn);
    const float now = G<float>(info + kInfoTime);
    g_due = {info, now, now - kUnhurt, pawn ? int(R32(pawn + kHealth)) : 0};
}

void checkpoint::Saved(X86Context& ctx, uint32_t engine, uint32_t path) {
    std::string name = Ascii(Wide(path));
    if (!std::equal(name.begin(), name.end(), std::begin(kScratch), std::end(kScratch) - 1,
                    [](char a, char b) { return std::tolower(uint8_t(a)) == std::tolower(uint8_t(b)); }))
        return;
    const uint32_t level = R32(engine + 0x16C), info = level ? R32(R32(level + 0x28)) : 0;
    if (!info || R32(info + 0x5CC) & 1) return;  // a co-op mission takes two to start
    std::string map = Ascii(String(level + 0x58));
    map = map.substr(map.find_last_of("\\/") + 1);
    map = map.substr(0, map.find('.'));
    Head head{};
    std::memcpy(head.magic, kMagic, sizeof kMagic);
    if (map.empty() || map.size() >= sizeof head.map) return;
    std::memcpy(head.map, map.data(), map.size());
    const fs::path kept = KeptFile(ctx, FirstMenus(engine));
    std::vector<char> save(kSaveSize);
    std::ifstream in(Host(kScratch), std::ios::binary);
    if (kept.empty() || !in.read(save.data(), kSaveSize) || !Write(kept, &head, save))
        LOGE("checkpoint: could not keep the one in %s", map.c_str());
    else
        LOGR("checkpoint: kept the one in %s", map.c_str());
}

bool checkpoint::Kept(X86Context& ctx, uint32_t menus) {
    Head head;
    return Read(KeptFile(ctx, menus), head, nullptr);
}

// as the game starts a saved game from its list (219CD1), with the checkpoint back in its place for the next death
bool checkpoint::Continue(X86Context& ctx, uint32_t menus) {
    Head head;
    std::vector<char> save;
    if (!Read(KeptFile(ctx, menus), head, &save) || !Write(Host(kScratch), nullptr, save)) {
        LOGE("checkpoint: could not read the kept one");
        return false;
    }
    LOGR("checkpoint: starting the one in %s", head.map);
    return Travel(ctx, menus, head.map, " SAVEGAME=\"" + std::string(kScratch) + "\"");
}

// a mission by its map, from the menus; save: where in it, or nothing
bool checkpoint::Travel(X86Context& ctx, uint32_t menus, const std::string& map, const std::string& save) {
    ctx.ecx = R32(menus + 4);
    const uint32_t engine = ctx.ecx ? CallGuest(ctx, 0x1C394F, {}) : 0;
    if (!engine) return false;
    const uint32_t page = G<uint8_t>(R32(R32(R32(R32(engine + 0x44) + 0x2C)) + 0x6C) + 0x44);
    std::u16string command;
    for (const char c : "TRAVEL MAPNAME=" + map + "?MENUPAGE=" + std::to_string(page) + "?PLAYER1=") command += char16_t(c);
    command += String(menus + kProfile);
    for (const char c : save) command += char16_t(c);
    static const uint32_t text = mem::AllocSystem(2048);
    if (command.size() >= 1024) return false;
    std::memcpy(&G<uint16_t>(text), command.c_str(), command.size() * 2 + 2);
    ctx.ecx = engine + 0x28;
    CallGuest(ctx, R32(R32(engine + 0x28)), {text, R32(0x527CDC)});  // the engine's console
    return true;
}

// this = the level info, each tick. A mission starts with the player's input blocked, and lets go of it in the 20 ticks after
// it asked for its checkpoint. The checkpoint is of a moment within them, but the tick they count from is not saved: in a game
// started since then they seem long over, and the input would stay blocked. They begin again then.
X86_EXTERN_FUNC(__imp__sub_000C58DD);
X86_FUNC(sub_000C58DD) {
    constexpr uint32_t kFlags = 0xA8C, kAsked = 2, kOver = 4, kNow = 0x527F80, kAskedAt = 0x5CE108, kTicks = 20;
    const uint32_t flags = R32(ctx.ecx + kFlags);
    const uint64_t now = G<uint64_t>(kNow), at = G<uint64_t>(kAskedAt);
    if ((flags & kAsked) && !(flags & kOver) && (now < at || now > at + kTicks + 1)) G<uint64_t>(kAskedAt) = now;
    const uint32_t info = ctx.ecx;
    __imp__sub_000C58DD(ctx, base);
    if (!g_due.info) return;
    const X86Context kept = ctx;
    ctx.esp = (ctx.esp - 0x40) & ~0xFu;
    SaveWhenDue(ctx, info);
    ctx = kept;
}
