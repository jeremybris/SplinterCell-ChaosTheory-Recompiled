// Keyboard as the controller in port 0, and a scripted pad for unattended testing.
//
// Keyboard (only while the game window has the focus; merged with a real controller if one is plugged in), for the
// game's default layout:
//   in play     W A S D move, left Alt with them walks slowly, mouse look (mouse.cpp), left button fires (right trigger),
//               right button the attachment (left trigger), F or middle button draws and aims (X), E or R interact and
//               reload (A), Space jumps (Y), C or left Ctrl crouch (B), left Shift the quick inventory (white),
//               Q whistles (black), V back to the wall and switch hand (left stick), Z zoom (right stick),
//               1 2 3 4 the D-pad left, up, right, down (night, electromagnetic and heat vision), Tab the OPSAT (BACK),
//               Esc pause (START), I J K L the right stick
//   in a menu   arrows or W A S D (D-pad), Enter or Space A, Esc or Backspace B, Q X, R Y, Tab BACK, P START
// A key keeps the meaning it was pressed with until it is let go, so the Esc that pauses does not also back out.
//
// Script: set CT_INPUT_SCRIPT to a text file of lines "<from seconds> <to seconds> <NAME>", times counted from the
// first poll, or from CT_INPUT_T0 (Unix time in milliseconds) when that is set: so a
// script carries on across a restart of the process. Names: UP DOWN LEFT RIGHT START BACK LTHUMB RTHUMB A B X Y BLACK WHITE LT RT LS_UP LS_DOWN LS_LEFT
// LS_RIGHT RS_UP RS_DOWN RS_LEFT RS_RIGHT, and MOUSE:<x>:<y>, counts spread over the step. A 2 in front, as in 2START,
// is a second controller, in port 1: plugged in from the first such step, 2PLUG does only that, 2UNPLUG takes it out. Lines starting with # are skipped. The script works without the window focus.
#ifdef _WIN32
#include <windows.h>
#endif

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "app/panel.h"
#include "common/mouse.h"
#include "common/pads.h"
#include "core/input.h"
#include "core/log.h"

#ifndef _WIN32
#include "app/app.h"
#endif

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
};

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
    for (auto& n : kNames)
        if (!std::strcmp(n.name, name)) g_script.push_back({from, to, n.buttons, n.analog, n.lx, n.ly});
    for (auto& n : kRight)
        if (!std::strcmp(n.name, name)) g_script.push_back({from, to, 0, -1, 0, 0, n.rx, n.ry});
    for (size_t i = first; i < g_script.size(); i++) g_script[i].port = port;
}

// CT_INPUT_LIVE names a file that a test adds lines to while the game runs: "<milliseconds> <NAME>[+<NAME>...]", played one
// after the other from when they are read; WAIT is a pause. "@<milliseconds> <milliseconds> <NAME>" starts that long after it is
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
bool Key(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }

bool Focused() {
    DWORD pid = 0;
    HWND fg = GetForegroundWindow();
    return fg && GetWindowThreadProcessId(fg, &pid) && pid == GetCurrentProcessId();
}
#else
// Linux: the runtime's window keeps the keys by their Windows codes, and holds none without the keyboard focus
enum { VK_LBUTTON = 0x01, VK_RBUTTON = 0x02, VK_MBUTTON = 0x04, VK_BACK = 0x08, VK_TAB = 0x09, VK_RETURN = 0x0D,
       VK_ESCAPE = 0x1B, VK_LSHIFT = 0xA0, VK_LCONTROL = 0xA2, VK_LMENU = 0xA4, VK_SPACE = 0x20, VK_LEFT = 0x25, VK_UP = 0x26, VK_RIGHT = 0x27, VK_DOWN = 0x28 };

bool Key(int vk) { return app::KeyHeld(vk); }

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
        if (s.analog >= 0) p.analog[s.analog] = 0xFF;
        p.lx = Axis(s.lx, p.lx);
        p.ly = Axis(s.ly, p.ly);
        p.rx = Axis(s.rx, p.rx);
        p.ry = Axis(s.ry, p.ry);
    }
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
    PollLive(t);
    if (!g_script.empty()) {
        p.connected = true;
        Play(port, t, p);
    }

    // the keyboard is always a controller in port 0, so the game finds a pad on a PC without one
    p.connected = true;
    static uint8_t held[256] = {};  // 0 up, 1 pressed in play, 2 pressed in a menu, 3 in the settings: not the game's
    // the settings have the controller and the keyboard: the game sees an idle pad
    if (app::panel::Steer(port, p)) p = input::Pad{.connected = true};
    if (app::panel::IsOpen()) {
        std::memset(held, 3, sizeof(held));
        return;
    }
    if (!Focused()) return;
    enum { kLSUp = 8, kLSDown, kLSLeft, kLSRight, kRSUp, kRSDown, kRSLeft, kRSRight };  // after the analog buttons
    struct Bind {
        int vk;
        uint16_t button;
        int analog;  // -1 for a button
    };
    static const Bind kPlay[] = {
        {'W', 0, kLSUp},       {'S', 0, kLSDown},      {'A', 0, kLSLeft},       {'D', 0, kLSRight},
        {'I', 0, kRSUp},       {'K', 0, kRSDown},      {'J', 0, kRSLeft},       {'L', 0, kRSRight},
        {VK_LBUTTON, 0, kRT},  {VK_RBUTTON, 0, kLT},   {'F', 0, kX},            {VK_MBUTTON, 0, kX},
        {'E', 0, kA},          {'R', 0, kA},           {VK_SPACE, 0, kY},       {'C', 0, kB},
        {VK_LCONTROL, 0, kB},  {VK_LSHIFT, 0, kWhite}, {'Q', 0, kBlack},        {'V', kLThumb, -1},
        {'Z', kRThumb, -1},    {'1', kLeft, -1},       {'2', kUp, -1},          {'3', kRight, -1},
        {'4', kDown, -1},      {VK_LEFT, kLeft, -1},   {VK_UP, kUp, -1},        {VK_DOWN, kDown, -1},
        {VK_RIGHT, kRight, -1}, {VK_ESCAPE, kStart, -1}, {'P', kStart, -1},     {VK_TAB, kBack, -1}};
    static const Bind kMenu[] = {
        {'W', kUp, -1},        {'S', kDown, -1},       {'A', kLeft, -1},        {'D', kRight, -1},
        {VK_UP, kUp, -1},      {VK_DOWN, kDown, -1},   {VK_LEFT, kLeft, -1},    {VK_RIGHT, kRight, -1},
        {VK_RETURN, 0, kA},    {VK_SPACE, 0, kA},      {VK_ESCAPE, 0, kB},      {VK_BACK, 0, kB},
        {'Q', 0, kX},          {'R', 0, kY},           {'P', kStart, -1},       {VK_TAB, kBack, -1}};
    const uint8_t now = mouse::InPlay() ? 1 : 2;
    for (int vk = 1; vk < 256; ++vk) held[vk] = !Key(vk) ? 0 : held[vk] ? held[vk] : now;
    int dir[8] = {};
    auto apply = [&](const Bind& k, uint8_t mode) {
        if (held[k.vk] != mode) return;
        p.buttons |= k.button;
        if (k.analog >= kLSUp) dir[k.analog - kLSUp] = 1;
        else if (k.analog >= 0) p.analog[k.analog] = 0xFF;
    };
    for (const Bind& k : kPlay) apply(k, 1);
    for (const Bind& k : kMenu) apply(k, 2);
    const bool move = dir[0] != dir[1] || dir[2] != dir[3];
    p.ly = Axis(dir[0] - dir[1], p.ly);
    p.lx = Axis(dir[3] - dir[2], p.lx);
    if (move && held[VK_LMENU] == 1) {  // past the game's dead zone of 0.3, well under a run
        p.ly = int16_t(p.ly * 0.55);
        p.lx = int16_t(p.lx * 0.55);
    }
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
