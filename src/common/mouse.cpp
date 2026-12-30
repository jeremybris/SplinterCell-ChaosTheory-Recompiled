#include "common/mouse.h"

#ifdef _WIN32
#include <windows.h>
#else
#include "app/app.h"
#endif

#include <atomic>
#include <chrono>
#include <mutex>

#include "app/panel.h"

namespace mouse {

uint32_t sensitivity = 100;
uint32_t vertical = 100;
bool invert_y = false;

namespace {

constexpr int64_t kPlayMs = 250;  // a menu or a load has begun when the look has not run for this long
std::atomic<int64_t> g_looked{-10000};
std::mutex g_lock;
float g_dx = 0, g_dy = 0;
std::atomic<int> g_wheel{0};  // 120 a notch
std::atomic<uint32_t> g_clicks{0};
std::atomic<float> g_at_x{-1}, g_at_y{-1};  // the script's

int64_t NowMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

#ifdef _WIN32
HWND g_hwnd = nullptr;
bool g_held = false;  // window thread: the cursor is hidden and kept in the window

bool Wanted() { return g_hwnd && GetForegroundWindow() == g_hwnd && !app::panel::IsOpen() && InPlay(); }

void Hold(bool on) {
    if (on) {
        RECT r, cur;
        GetClientRect(g_hwnd, &r);
        MapWindowPoints(g_hwnd, nullptr, reinterpret_cast<POINT*>(&r), 2);
        if (!GetClipCursor(&cur) || !EqualRect(&r, &cur)) ClipCursor(&r);
    }
    if (on == g_held) return;
    g_held = on;
    if (!on) ClipCursor(nullptr);
}
#endif

}  // namespace

void Looked() { g_looked = NowMs(); }
bool InPlay() { return NowMs() - g_looked < kPlayMs; }

void Add(float dx, float dy) {
    std::lock_guard lock(g_lock);
    g_dx += dx;
    g_dy += dy;
}

void Take(float& dx, float& dy) {
    std::lock_guard lock(g_lock);
    dx = g_dx;
    dy = g_dy;
    g_dx = g_dy = 0;
}

void Wheel(int notches) { g_wheel += notches * 120; }
int TakeWheel() {
    const int whole = g_wheel / 120;
    g_wheel -= whole * 120;
    return whole;
}
uint32_t Clicks() { return g_clicks; }
void Click() { g_clicks++; }
void Point(float x, float y) {
    g_at_x = x;
    g_at_y = y;
}

bool Cursor(float& x, float& y, float& aspect) {
    aspect = 16.0f / 9;
#ifdef _WIN32
    RECT r;
    if (!g_hwnd || !GetClientRect(g_hwnd, &r) || r.right <= 0 || r.bottom <= 0) return false;
    aspect = float(r.right) / float(r.bottom);
#endif
    if (g_at_x >= 0) {
        x = g_at_x;
        y = g_at_y;
        return true;
    }
#ifdef _WIN32
    POINT p;
    if (GetForegroundWindow() != g_hwnd || !GetCursorPos(&p) || !ScreenToClient(g_hwnd, &p)) return false;
    x = float(p.x) / float(r.right);
    y = float(p.y) / float(r.bottom);
    return x >= 0 && x < 1 && y >= 0 && y < 1;
#else
    return false;
#endif
}

#ifdef _WIN32
void Start(void* hwnd) {
    g_hwnd = static_cast<HWND>(hwnd);
    RAWINPUTDEVICE d{1, 2, 0, g_hwnd};  // generic desktop page, mouse
    RegisterRawInputDevices(&d, 1, sizeof(d));
    SetTimer(g_hwnd, 0x6E5, 100, nullptr);  // the cursor goes free in a menu even when the mouse rests
}

bool Message(uint32_t msg, intptr_t lp, intptr_t* result) {
    if (!g_hwnd) return false;
    if (msg == WM_TIMER || msg == WM_KILLFOCUS) Hold(msg == WM_TIMER && Wanted());
    if (msg == WM_SETCURSOR && g_held && LOWORD(lp) == HTCLIENT) {
        SetCursor(nullptr);
        *result = TRUE;
        return true;
    }
    if (msg != WM_INPUT) return false;
    RAWINPUT ri;
    UINT size = sizeof(ri);
    if (GetRawInputData(reinterpret_cast<HRAWINPUT>(lp), RID_INPUT, &ri, &size, sizeof(RAWINPUTHEADER)) == UINT(-1)) return false;
    if (ri.header.dwType != RIM_TYPEMOUSE) return false;
    bool on = Wanted();
    Hold(on);
    const USHORT buttons = ri.data.mouse.usButtonFlags;
    if (GetForegroundWindow() == g_hwnd) {
        if (buttons & RI_MOUSE_WHEEL) g_wheel += int(SHORT(ri.data.mouse.usButtonData));
        static bool counts = false;  // a click that began in play or in the settings is none in a menu
        if (buttons & RI_MOUSE_LEFT_BUTTON_DOWN) counts = !on && !app::panel::IsOpen();
        float x, y, aspect;
        if ((buttons & RI_MOUSE_LEFT_BUTTON_UP) && counts && !on && !app::panel::IsOpen() && Cursor(x, y, aspect)) g_clicks++;
    }
    if (on && !(ri.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE)) Add(float(ri.data.mouse.lLastX), float(ri.data.mouse.lLastY));
    return false;
}
#else
void Start(void*) {
    app::SetMouseLook({.wanted = [] { return !app::panel::IsOpen() && InPlay(); }, .motion = Add});
}
bool Message(uint32_t, intptr_t, intptr_t*) { return false; }
#endif

}  // namespace mouse
