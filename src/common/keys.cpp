#include "common/keys.h"

#include <atomic>
#include <deque>
#include <iterator>
#include <mutex>

#include "app/app.h"
#include "app/panel.h"

namespace keys {

namespace {

struct Name {
    int vk;
    const char* name;
};
constexpr Name kNames[] = {
    {0x01, "LMB"}, {0x02, "RMB"}, {0x04, "MMB"}, {0x05, "Mouse4"}, {0x06, "Mouse5"}, {kWheelUp, "WheelUp"}, {kWheelDown, "WheelDown"},
    {0x08, "Backspace"}, {0x09, "Tab"}, {0x0D, "Enter"}, {0x10, "Shift"}, {0x11, "Ctrl"}, {0x12, "Alt"}, {0x14, "CapsLock"},
    {0x1B, "Escape"}, {0x20, "Space"}, {0x21, "PageUp"}, {0x22, "PageDown"}, {0x23, "End"}, {0x24, "Home"}, {0x25, "Left"},
    {0x26, "Up"}, {0x27, "Right"}, {0x28, "Down"}, {0x2D, "Insert"}, {0x2E, "Delete"}, {0x70, "F1"}, {0x71, "F2"}, {0x74, "F5"},
    {0x75, "F6"}, {0x76, "F7"}, {0x77, "F8"}, {0x78, "F9"}, {0xBA, "Semicolon"}, {0xBB, "Equals"}, {0xBC, "Comma"}, {0xBD, "Minus"},
    {0xBE, "Period"}, {0xBF, "Slash"}, {0xC0, "Backtick"}, {0xDB, "LBracket"}, {0xDC, "Backslash"}, {0xDD, "RBracket"}, {0xDE, "Quote"}};

struct What {
    const char* id;
    const char* label;
    const char* own;
};
constexpr What kWhat[kActions] = {
    {"forward", "MOVE FORWARD", "W"},
    {"back", "MOVE BACK", "S"},
    {"left", "MOVE LEFT", "A"},
    {"right", "MOVE RIGHT", "D"},
    {"jump", "JUMP", "Shift"},
    {"crouch", "CROUCH", "C"},
    {"faster", "WALK FASTER / ZOOM IN", "WheelUp"},
    {"slower", "WALK SLOWER / ZOOM OUT", "WheelDown"},
    {"walk", "WALK SLOWLY WHILE HELD", "Alt"},
    {"wall", "BACK TO WALL / SWITCH HAND", "Q"},
    {"fire", "FIRE", "LMB"},
    {"alt_fire", "ALTERNATE FIRE", "RMB"},
    {"interact", "INTERACT", "Space,Enter"},
    {"scope", "DRAW / AIM", "E,MMB"},
    {"reload", "RELOAD", "R"},
    {"whistle", "WHISTLE", "V"},
    {"inventory", "QUICK INVENTORY", "Ctrl"},
    {"opsat", "OPSAT", "Tab,F1"},
    {"zoom", "ZOOM / SNIPER", "1"},
    {"night", "NIGHT VISION", "2"},
    {"thermal", "THERMAL VISION", "3"},
    {"emf", "EMF VISION", "4"},
    {"camera", "STICKY CAMERA", "5"},
    {"pause", "PAUSE", "Escape,P"},
    {"quick_save", "QUICK SAVE", "F5"},
    {"quick_load", "QUICK LOAD", "F8"},
    {"hud", "SHOW / HIDE HUD", "F9"},
};

std::atomic<int> g_bound[kActions][2];
std::atomic<int> g_capture{-1};
std::atomic<uint32_t> g_moment{0}, g_events{0}, g_moving{0};
std::atomic<int> g_pad{-1};
std::atomic<Page> g_page{Page::Other};
std::mutex g_taps_lock;
std::deque<Tap> g_taps;

int Code(std::string name) {
    while (!name.empty() && name.back() == ' ') name.pop_back();
    while (!name.empty() && name.front() == ' ') name.erase(0, 1);
    if (name.size() == 1) {
        const char c = name[0] >= 'a' && name[0] <= 'z' ? char(name[0] - 32) : name[0];
        return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ? c : 0;
    }
    for (const Name& n : kNames)
        if (name == n.name) return n.vk;
    return 0;
}

std::string NameOf(int vk) {
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) return std::string(1, char(vk));
    for (const Name& n : kNames)
        if (n.vk == vk) return n.name;
    return {};
}

const bool g_first = [] {
    Restore();
    return true;
}();

void Draw() {
    app::panel::Section("KEYBOARD AND MOUSE");
    const int waiting = g_capture;
    for (uint32_t i = 0; i < kActions; i++) {
        std::string value = int(i) == waiting ? "PRESS A KEY" : Text(i);
        for (size_t at; (at = value.find(',')) != std::string::npos;) value.replace(at, 1, " / ");
        const int step = app::panel::OptionRow(kWhat[i].label, value.empty() ? "NONE" : value.c_str());
        if (!step || waiting >= 0) continue;
        if (step > 0) {
            g_capture = int(i);
        } else {
            SetText(i, kWhat[i].own);
            app::Save();
        }
    }
    app::panel::SetHint(waiting >= 0 ? "Escape keeps the old key" : "Right: another key. Left: its own again");
    if (!app::panel::IsOpen()) g_capture = -1;
}

}  // namespace

const char* Id(uint32_t action) { return kWhat[action].id; }

std::string Text(uint32_t action) {
    std::string text = NameOf(g_bound[action][0]);
    if (const int second = g_bound[action][1]) text += (text.empty() ? "" : ",") + NameOf(second);
    return text;
}

void SetText(uint32_t action, const std::string& names) {
    const size_t comma = names.find(',');
    g_bound[action][0] = Code(names.substr(0, comma));
    g_bound[action][1] = comma == std::string::npos ? 0 : Code(names.substr(comma + 1));
}

void Restore() {
    for (uint32_t i = 0; i < kActions; i++) SetText(i, kWhat[i].own);
}

int Bound(uint32_t action, int slot) { return g_bound[action][slot]; }

void AddTab() { app::panel::AddTab({"CONTROLS", Draw, [] { Restore(); }}); }

bool Capturing() {
    if (g_capture >= 0 && !app::panel::IsOpen()) g_capture = -1;
    return g_capture >= 0;
}

void Offer(int vk) {
    const int action = g_capture;
    if (action < 0) return;
    if (vk != 0x1B) {
        if (NameOf(vk).empty()) return;
        for (auto& bound : g_bound)  // a key does one thing
            for (auto& slot : bound)
                if (slot == vk) slot = 0;
        g_bound[action][0] = vk;
        g_bound[action][1] = 0;
        if (!g_bound[kPause][0] && !g_bound[kPause][1]) g_bound[kPause][0] = 0x1B;  // there is always a way to the menu
        app::Save();
    }
    g_capture = -1;
}

void SetMoment(const Moment& m) {
    const bool all[] = {m.own_reload, m.steps, m.scope, m.camera, m.leaves, m.lock, m.keypad, m.list};
    uint32_t bits = 0;
    for (uint32_t i = 0; i < std::size(all); i++) bits |= uint32_t(all[i]) << i;
    g_moment = bits;
}

Moment Now() {
    const uint32_t b = g_moment;
    auto bit = [&](int i) { return (b >> i & 1) != 0; };
    return {bit(0), bit(1), bit(2), bit(3), bit(4), bit(5), bit(6), bit(7)};
}

void Press(Event e) { g_events |= 1u << uint32_t(e); }
bool Take(Event e) { return g_events.fetch_and(~(1u << uint32_t(e))) >> uint32_t(e) & 1; }
void Do(Tap tap) {
    std::lock_guard lock(g_taps_lock);
    if (g_taps.size() < 8) g_taps.push_back(tap);
}
Tap Playing(double seconds) {
    constexpr double kHeld = 0.06, kGap = 0.05;
    static double from = -1;
    std::lock_guard lock(g_taps_lock);
    if (g_taps.empty()) return Tap::None;
    if (from < 0) from = seconds;
    if (seconds < from + kHeld) return g_taps.front();
    if (seconds < from + kHeld + kGap) return Tap::None;
    from = -1;
    g_taps.pop_front();
    return Tap::None;
}
void PressPad(int number) { g_pad = number; }
int TakePad() { return g_pad.exchange(-1); }
void SetPage(Page page) { g_page = page; }
Page Open() { return g_page; }
uint32_t Moving() { return g_moving; }
void SetMoving(uint32_t held) { g_moving = held; }

}  // namespace keys
