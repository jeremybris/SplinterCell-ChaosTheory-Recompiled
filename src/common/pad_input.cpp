// Keyboard as the controller in port 0, and a scripted pad for unattended testing.
//
// Keyboard (only while the game window has the focus; merged with a real controller if one is plugged in): in play the keys
// of keys.h, mouse look (mouse.cpp) and I J K L as the right stick. In a menu arrows or W A S D (D-pad), Enter or Space A,
// Esc or Backspace B, Q X, R Y, Tab BACK, P START; the campaign's also take the mouse (menu_mouse.cpp).
// A key keeps the meaning it was pressed with until it is let go, so the Esc that pauses does not also back out.
//
// Script: set CT_INPUT_SCRIPT to a text file of lines "<from seconds> <to seconds> <NAME>", times counted from the
// first poll, or from CT_INPUT_T0 (Unix time in milliseconds) when that is set: so a
// script carries on across a restart of the process. Names: UP DOWN LEFT RIGHT START BACK LTHUMB RTHUMB A B X Y BLACK WHITE LT RT LS_UP LS_DOWN LS_LEFT
// LS_RIGHT RS_UP RS_DOWN RS_LEFT RS_RIGHT, MOUSE:<x>:<y>, counts spread over the step, KEY:<name in decimal>, a key by its Windows
// code, WHEEL:<notches>, and POINT:<x>:<y> and CLICK, the cursor in a menu, in thousandths of the picture. A 2 in front, as in 2START,
// is a second controller, in port 1: plugged in from the first such step, 2PLUG does only that, 2UNPLUG takes it out. Lines starting with # are skipped. The script works without the window focus.
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "app/app.h"
#include "app/panel.h"
#include "common/keys.h"
#include "common/mouse.h"
#include "common/pads.h"
#include "core/input.h"
#include "core/log.h"

namespace {

enum : uint16_t { kUp = 1, kDown = 2, kLeft = 4, kRight = 8, kStart = 16, kBack = 32, kLThumb = 64, kRThumb = 128 };
enum { kA, kB, kX, kY, kBlack, kWhite, kLT, kRT };

struct Step {
    double from, to;
    uint16_t buttons;
    int analog;  // index, -1 none
    int lx, ly;  // -1, 0, 1
    int rx = 0, ry = 0;
    float mx = 0, my = 0;  // mouse counts still to give
    int port = 0;
    int key = 0;
};
bool g_scripted[256] = {};  // keys the script holds
bool g_focused = false;      // the window has the keyboard; asked once a poll

std::vector<Step> g_script;
bool g_script_loaded = false;
std::vector<std::pair<double, bool>> g_second;  // from when the script has a controller in port 1, or has none again
std::chrono::steady_clock::time_point g_start;

void AddSteps(double from, double to, const char* name) {
    const int port = name[0] == '2' ? 1 : 0;
    if (port) {
        name++;
        g_second.push_back({from, std::strcmp(name, "UNPLUG") != 0});
    }
    const size_t first = g_script.size();
    static const struct {
        const char* name;
        uint16_t buttons;
        int analog, lx, ly;
    } kNames[] = {{"UP", kUp, -1, 0, 0},        {"DOWN", kDown, -1, 0, 0},     {"LEFT", kLeft, -1, 0, 0},
                  {"RIGHT", kRight, -1, 0, 0},  {"START", kStart, -1, 0, 0},   {"BACK", kBack, -1, 0, 0},
                  {"LTHUMB", kLThumb, -1, 0, 0}, {"RTHUMB", kRThumb, -1, 0, 0}, {"A", 0, kA, 0, 0},
                  {"B", 0, kB, 0, 0},           {"X", 0, kX, 0, 0},            {"Y", 0, kY, 0, 0},
                  {"BLACK", 0, kBlack, 0, 0},   {"WHITE", 0, kWhite, 0, 0},    {"LT", 0, kLT, 0, 0},
                  {"RT", 0, kRT, 0, 0},         {"LS_UP", 0, -1, 0, 1},        {"LS_DOWN", 0, -1, 0, -1},
                  {"LS_LEFT", 0, -1, -1, 0},    {"LS_RIGHT", 0, -1, 1, 0}};
    static const struct {
        const char* name;
        int rx, ry;
    } kRight[] = {{"RS_UP", 0, 1}, {"RS_DOWN", 0, -1}, {"RS_LEFT", -1, 0}, {"RS_RIGHT", 1, 0}};
    if (float mx, my; std::sscanf(name, "MOUSE:%f:%f", &mx, &my) == 2) g_script.push_back({from, to, 0, -1, 0, 0, 0, 0, mx, my});
    if (int key; std::sscanf(name, "KEY:%d", &key) == 1 && key > 0 && key < 256) g_script.push_back({.from = from, .to = to, .buttons = 0, .analog = -1, .lx = 0, .ly = 0, .key = key});
    if (int n; std::sscanf(name, "WHEEL:%d", &n) == 1) mouse::Wheel(n);
    if (int x, y; std::sscanf(name, "POINT:%d:%d", &x, &y) == 2) mouse::Point(float(x) / 1000, float(y) / 1000);
    if (!std::strcmp(name, "CLICK")) mouse::Click();
    for (auto& n : kNames)
        if (!std::strcmp(n.name, name)) g_script.push_back({from, to, n.buttons, n.analog, n.lx, n.ly});
    for (auto& n : kRight)
        if (!std::strcmp(n.name, name)) g_script.push_back({from, to, 0, -1, 0, 0, n.rx, n.ry});
    for (size_t i = first; i < g_script.size(); i++) g_script[i].port = port;
}

// CT_INPUT_LIVE names a file that a test adds lines to while the game runs: "<milliseconds> <NAME>[+<NAME>...]", played one
// after the other from when they are read; WAIT is a pause, SET:<option>:<value> sets one of kGame's options when it is read. "@<milliseconds> <milliseconds> <NAME>" starts that long after it is
// read, beside the others: A pressed while the stick is held.
void PollLive(double now) {
    static const std::string kept = [] { const char* e = std::getenv("CT_INPUT_LIVE"); return std::string(e ? e : ""); }();
    const char* path = kept.c_str();
    static long at = -1;
    static double free_from = 0, next = 0;
    if (!*path) return;
    if (now < next) return;
    next = now + 0.03;
    FILE* f = std::fopen(path, "rb");
    if (!f) {
        LOGW("live input: cannot open %s, errno %d", path, errno);
        return;
    }
    std::fseek(f, 0, SEEK_END);
    const long size = std::ftell(f);
    if (at < 0) {  // what an earlier program of this run played is not played again, but a second controller stays in
        std::fseek(f, 0, SEEK_SET);
        for (char line[128]; std::fgets(line, sizeof(line), f);)
            if (const char* two = std::strstr(line, " 2")) g_second = {{0, std::strncmp(two, " 2UNPLUG", 8) != 0}};
        at = size;
    }
    if (size > at) {
        std::fseek(f, at, SEEK_SET);
        char line[128];
        while (std::fgets(line, sizeof(line), f)) {
            if (!std::strchr(line, '\n')) break;  // still being written
            at = std::ftell(f);
            double ms;
            char names[96];
            double delay = -1;
            if (std::sscanf(line, "@%lf %lf %95s", &delay, &ms, names) != 3 && (delay = -1, std::sscanf(line, "%lf %95s", &ms, names) != 2)) continue;
            if (char* value = std::strncmp(names, "SET:", 4) ? nullptr : std::strrchr(names, ':')) {
                *value++ = 0;
                for (const app::Option& o : app::kGame.options) {
                    if (std::strcmp(o.key, names + 4)) continue;
                    if (o.flag) *o.flag = std::atoi(value) != 0;
                    else *o.value = uint32_t(std::atoi(value));
                }
                LOGW("live input: %s = %s", names + 4, value);
                continue;
            }
            const double from = delay >= 0 ? now + delay / 1000 : free_from > now ? free_from : now;
            LOGW("live input: %.0f ms %s at %.2f s", ms, names, from);
            for (char* n = std::strtok(names, "+"); n; n = std::strtok(nullptr, "+")) AddSteps(from, from + ms / 1000, n);
            if (delay < 0) free_from = from + ms / 1000 + 0.05;
        }
    }
    std::fclose(f);
}

void LoadScript() {
    g_script_loaded = true;
    g_start = std::chrono::steady_clock::now();
    if (const char* t0 = std::getenv("CT_INPUT_T0"); t0 && *t0) {
        using namespace std::chrono;
        auto since = system_clock::now().time_since_epoch() - milliseconds(std::atoll(t0));
        g_start -= duration_cast<steady_clock::duration>(since);
    }
    const char* path = std::getenv("CT_INPUT_SCRIPT");
    if (!path || !*path) return;
    FILE* f = std::fopen(path, "r");
    if (!f) {
        LOGE("input script: cannot open %s", path);
        return;
    }
    char line[128], name[32];
    while (std::fgets(line, sizeof(line), f)) {
        double from, to;
        if (line[0] == '#' || std::sscanf(line, "%lf %lf %31s", &from, &to, name) != 3) continue;
        AddSteps(from, to, name);
    }
    std::fclose(f);
    LOGR("input script: %zu steps from %s", g_script.size(), path);
}

#ifdef _WIN32
bool Key(int vk) { return g_scripted[vk] || (g_focused && (GetAsyncKeyState(vk) & 0x8000)); }

bool Focused() {
    DWORD pid = 0;
    HWND fg = GetForegroundWindow();
    return fg && GetWindowThreadProcessId(fg, &pid) && pid == GetCurrentProcessId();
}
#else
// Linux: the runtime's window keeps the keys by their Windows codes, and holds none without the keyboard focus
enum { VK_LBUTTON = 0x01, VK_RBUTTON = 0x02, VK_MBUTTON = 0x04, VK_BACK = 0x08, VK_TAB = 0x09, VK_RETURN = 0x0D,
       VK_ESCAPE = 0x1B, VK_LSHIFT = 0xA0, VK_LCONTROL = 0xA2, VK_LMENU = 0xA4, VK_SPACE = 0x20, VK_LEFT = 0x25, VK_UP = 0x26, VK_RIGHT = 0x27, VK_DOWN = 0x28, VK_NUMPAD0 = 0x60, VK_NUMPAD1 = 0x61, VK_MULTIPLY = 0x6A, VK_DECIMAL = 0x6E };

bool Key(int vk) {  // Shift, Ctrl and Alt are kept as a left and a right one
    if (vk >= 0x10 && vk <= 0x12) return Key(0xA0 + 2 * (vk - 0x10)) || Key(0xA1 + 2 * (vk - 0x10));
    return g_scripted[vk] || app::KeyHeld(vk);
}

bool Focused() { return true; }
#endif

int16_t Axis(int dir, int16_t current) { return dir > 0 ? 32767 : dir < 0 ? -32768 : current; }

void Play(int port, double t, input::Pad& p) {
    for (Step& s : g_script) {
        if (s.port != port) continue;
        if ((s.mx != 0 || s.my != 0) && t >= s.from) {  // the share due by now
            float part = t >= s.to ? 1.0f : float((t - s.from) / (s.to - s.from));
            mouse::Add(s.mx * part, s.my * part);
            s.mx -= s.mx * part;
            s.my -= s.my * part;
            s.from = t;
        }
        if (t < s.from || t >= s.to) continue;
        p.buttons |= s.buttons;
        if (s.key) g_scripted[s.key] = true;
        if (s.analog >= 0) p.analog[s.analog] = 0xFF;
        p.lx = Axis(s.lx, p.lx);
        p.ly = Axis(s.ly, p.ly);
        p.rx = Axis(s.rx, p.rx);
        p.ry = Axis(s.ry, p.ry);
    }
}

// the wheel as two keys, each notch held long enough for the game to see it
struct Wheel {
    int left = 0;  // notches to come, up positive
    int now = 0;
    double until = 0;
    bool Turning() const { return left || now; }
    void Turn(double t, bool wanted) {
        if (wanted) left = std::clamp(left + mouse::TakeWheel(), -5, 5);
        else left = 0;
        if (now && t >= until) {
            if (t < until + 0.03) return;  // let go in between
            now = 0;
        }
        if (now || !left) return;
        now = left > 0 ? 1 : -1;
        left -= now;
        until = t + 0.05;
    }
    bool Holds(int vk) const {
        const double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - g_start).count();
        return now && t < until && vk == (now > 0 ? keys::kWheelUp : keys::kWheelDown);
    }
};

bool Taken(int vk) {  // by an action
    for (uint32_t i = 0; i < keys::kActions; i++)
        if (keys::Bound(i, 0) == vk || keys::Bound(i, 1) == vk) return true;
    return false;
}

// the settings are open: nothing held here is the game's, and the CONTROLS tab may wait for a key
void Capture(uint8_t* held) {
    static bool waiting = false;
    const bool capturing = keys::Capturing();
    int fresh = 0;
    const int notch = capturing ? mouse::TakeWheel() : 0;
    for (int vk = 1; vk < 256; vk++) {
        const bool down = Key(vk);
        if (capturing && waiting && down && !held[vk] && (vk < 0xA0 || vk > 0xA5)) fresh = vk;
        held[vk] = down ? 3 : 0;
    }
    if (notch) fresh = notch > 0 ? keys::kWheelUp : keys::kWheelDown;
    waiting = capturing;
    if (fresh) keys::Offer(fresh);
}

// The lock picks go by which quarter the stick is in, a tilt each. As in the PC game W, A, S and D are the four, and let go
// the stick rests in the same one, short of full
void PickLock(const int* dir, input::Pad& p) {
    static constexpr float kQuarter[4][2] = {{-1, 1}, {1, -1}, {-1, -1}, {1, 1}};  // for forward, back, left, right
    static int last = -1;
    int held = -1;
    for (int i = 0; i < 4; i++)
        if (dir[i] && (held < 0 || i == last)) held = i;
    if (held >= 0) last = held;
    if (last < 0 || p.lx || p.ly) return;
    const float push = held >= 0 ? 32767.0f : 0.6f * 32767;
    p.lx = int16_t(kQuarter[last][0] * push);
    p.ly = int16_t(kQuarter[last][1] * push);
}

}  // namespace

static void ReadPad(int port, input::Pad& p) {
    static std::mutex lock;  // the game's thread and the runtime's port watcher both read
    if (port != 0) {
        if (std::lock_guard<std::mutex> hold(lock); port == 1 && !g_second.empty()) {
            const double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - g_start).count();
            for (auto& [from, in] : g_second)
                if (t >= from) p.connected = in;
            Play(port, t, p);
        }
        if (app::panel::Steer(port, p)) p = input::Pad{.connected = p.connected};
        return;
    }
    std::lock_guard<std::mutex> hold(lock);
    if (!g_script_loaded) LoadScript();

    const double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - g_start).count();
    std::memset(g_scripted, 0, sizeof(g_scripted));
    g_focused = Focused();
    PollLive(t);
    if (!g_script.empty()) {
        p.connected = true;
        Play(port, t, p);
    }
    const bool scripted = std::find(std::begin(g_scripted), std::end(g_scripted), true) != std::end(g_scripted);

    // the keyboard is always a controller in port 0, so the game finds a pad on a PC without one
    p.connected = true;
    static uint8_t held[256] = {};  // 0 up, 1 pressed in play, 2 pressed in a menu, 3 in the settings: not the game's
    static Wheel wheel;
    // the settings have the controller and the keyboard: the game sees an idle pad
    if (app::panel::Steer(port, p)) p = input::Pad{.connected = true};
    keys::SetMoving(0);
    if (app::panel::IsOpen()) {
        Capture(held);
        return;
    }
    switch (keys::Playing(t)) {
        case keys::Tap::A: p.analog[kA] = 0xFF; break;
        case keys::Tap::Start: p.buttons |= kStart; break;
        case keys::Tap::Up: p.buttons |= kUp; break;
        case keys::Tap::Down: p.buttons |= kDown; break;
        case keys::Tap::StickUp: p.ly = 32767; break;
        case keys::Tap::StickDown: p.ly = -32767; break;
        case keys::Tap::None: break;
    }
    if (!g_focused && !scripted && !wheel.Turning()) return;
    enum { kLSUp = 8, kLSDown, kLSLeft, kLSRight, kRSUp, kRSDown, kRSLeft, kRSRight };  // after the analog buttons
    struct Bind {
        int vk;
        uint16_t button;
        int analog;  // -1 for a button
    };
    static const Bind kMenu[] = {
        {'W', kUp, -1},        {'S', kDown, -1},       {'A', kLeft, -1},        {'D', kRight, -1},
        {VK_UP, kUp, -1},      {VK_DOWN, kDown, -1},   {VK_LEFT, kLeft, -1},    {VK_RIGHT, kRight, -1},
        {VK_RETURN, 0, kA},    {VK_SPACE, 0, kA},      {VK_ESCAPE, 0, kB},      {VK_BACK, 0, kB},
        {'Q', 0, kX},          {'R', 0, kY},           {'P', kStart, -1},       {VK_TAB, kBack, -1}};
    static const Bind kLook[] = {{'I', 0, kRSUp}, {'K', 0, kRSDown}, {'J', 0, kRSLeft}, {'L', 0, kRSRight}};
    // what each of keys.h's actions presses; -2 is for the ones below
    static const Bind kPlay[keys::kActions] = {
        {0, 0, kLSUp}, {0, 0, kLSDown}, {0, 0, kLSLeft}, {0, 0, kLSRight}, {0, 0, kY},     {0, 0, kB},      {0, 0, -2},
        {0, 0, -2},    {0, 0, -2},      {0, kLThumb, -1}, {0, 0, kRT},     {0, 0, kLT},    {0, 0, kA},      {0, 0, kX},
        {0, 0, -2},    {0, 0, kBlack},  {0, 0, kWhite},  {0, kBack, -1},   {0, kRThumb, -1}, {0, kLeft, -1}, {0, kRight, -1},
        {0, kUp, -1},  {0, kDown, -1},  {0, 0, -2},      {0, 0, -2},       {0, 0, -2},   {0, 0, -2}};
    const bool in_play = mouse::InPlay();
    const uint8_t now = in_play ? 1 : 2;
    const keys::Moment moment = in_play ? keys::Now() : keys::Moment{};
    uint8_t before[256];
    std::memcpy(before, held, sizeof(held));
    wheel.Turn(t, in_play && !moment.list);
    for (int vk = 1; vk < 256; ++vk) held[vk] = !Key(vk) && !wheel.Holds(vk) ? 0 : held[vk] ? held[vk] : now;
    int dir[8] = {};
    auto apply = [&](const Bind& k) {
        p.buttons |= k.button;
        if (k.analog >= kLSUp) dir[k.analog - kLSUp] = 1;
        else if (k.analog >= 0) p.analog[k.analog] = 0xFF;
    };
    bool down[keys::kActions] = {}, pressed[keys::kActions] = {};
    for (uint32_t i = 0; i < keys::kActions; i++)
        for (int slot = 0; slot < 2; slot++)
            if (const int vk = keys::Bound(i, slot); vk && held[vk] == 1) down[i] = true, pressed[i] |= !before[vk];
    for (uint32_t i = 0; i < keys::kActions; i++)
        if (down[i]) apply(kPlay[i]);
    for (const Bind& k : kLook)
        if (held[k.vk] == 1 && !Taken(k.vk)) apply(k);
    const keys::Page page = keys::Open();
    for (const Bind& k : kMenu) {
        if (held[k.vk] != 2) continue;
        const bool start = page == keys::Page::Title ? k.analog == kA : page == keys::Page::Pause && k.vk == VK_ESCAPE;
        apply(start ? Bind{0, kStart, -1} : k);
    }

    static bool leaves = false;  // what the key was pressed for, until it is let go
    if (pressed[keys::kPause] || !down[keys::kPause]) leaves = moment.leaves;
    if (down[keys::kPause]) apply(leaves ? Bind{0, 0, kB} : Bind{0, kStart, -1});
    if (pressed[keys::kReload] && moment.own_reload) keys::Press(keys::Event::Reload);
    if (down[keys::kReload] && !moment.own_reload) p.analog[kA] = 0xFF;
    if (pressed[keys::kQuickSave]) keys::Press(keys::Event::QuickSave);
    if (pressed[keys::kQuickLoad]) keys::Press(keys::Event::QuickLoad);
    if (pressed[keys::kHud]) keys::Press(keys::Event::Hud);
    if (moment.keypad) {
        if (down[keys::kFire]) p.analog[kRT] = 0, p.analog[kA] = 0xFF;
        static const int kPad[] = {VK_NUMPAD1, VK_NUMPAD1 + 1, VK_NUMPAD1 + 2, VK_NUMPAD1 + 3, VK_NUMPAD1 + 4, VK_NUMPAD1 + 5, VK_NUMPAD1 + 6,
                                   VK_NUMPAD1 + 7, VK_NUMPAD1 + 8, VK_MULTIPLY, VK_NUMPAD0, VK_DECIMAL, VK_BACK};
        for (int i = 0; i < int(std::size(kPad)); i++)
            if (held[kPad[i]] && !before[kPad[i]]) keys::PressPad(i == 12 ? 9 : i);
    }

    // The wheel's five walking speeds, past the game's dead zone of 0.3: the PC game's, 0.2 to 1 of a run
    static constexpr float kSpeeds[] = {0.44f, 0.638f, 0.759f, 0.879f, 1.0f};
    static int speed = 4;
    static double zoom_until = 0;
    static int zoom = 0;
    if (const int turn = int(pressed[keys::kFaster]) - int(pressed[keys::kSlower]); turn && in_play) {
        if (moment.scope && moment.own_reload) keys::Press(turn > 0 ? keys::Event::ZoomIn : keys::Event::ZoomOut);
        else if (moment.scope || moment.camera) zoom = turn, zoom_until = t + 0.08;
        else speed = std::clamp(speed + turn, 0, int(std::size(kSpeeds)) - 1);
    }
    if (t < zoom_until && moment.scope) p.buttons |= kLThumb;
    keys::SetMoving(uint32_t(dir[0]) | uint32_t(dir[1]) << 1 | uint32_t(dir[2]) << 2 | uint32_t(dir[3]) << 3);
    const int y = dir[0] - dir[1], x = dir[3] - dir[2];
    if (moment.lock) {
        PickLock(dir, p);
    } else if (x || y) {
        // each axis has the dead zone to itself: two keys at once go no faster than one
        float push = !moment.steps ? 1 : down[keys::kWalk] ? std::min(0.55f, kSpeeds[speed]) : kSpeeds[speed];
        if (x && y && push < 1) push = 0.3f + (push - 0.3f) * 0.7071f;
        p.ly = y ? int16_t(32767 * push * float(y)) : p.ly;
        p.lx = x ? int16_t(32767 * push * float(x)) : p.lx;
    }
    if (t < zoom_until && moment.camera && !y) p.ly = Axis(zoom, p.ly);
    p.ry = Axis(dir[4] - dir[5], p.ry);
    p.rx = Axis(dir[7] - dir[6], p.rx);
}

static std::atomic<int> g_started, g_claimed;

int pads::TakeStart() {
    for (int port = 1; port < 4; port++) input::Poll(port);
    return g_started.exchange(0);
}

void pads::Claim(int port) { g_claimed = port; }

bool pads::Connected(int port) { return input::Poll(port).connected; }

void CtPadInput(int port, input::Pad& p) {
    ReadPad(port, p);
    if (port <= 0 || port > 3) return;
    static std::atomic<bool> held[4];
    const bool start = p.connected && (p.buttons & kStart);
    if (!held[port].exchange(start) && start) g_started = port;
    if (port == g_claimed) p.buttons &= uint16_t(~kStart);
}
