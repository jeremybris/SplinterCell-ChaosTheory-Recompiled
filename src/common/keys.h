#pragma once
#include <cstdint>
#include <string>

// What the keyboard and mouse do in play: the PC game's own layout, each key changed on the settings panel's CONTROLS tab.
// settings.toml keeps them as key_<id> = "Shift", two with a comma between.
namespace keys {

enum Action : uint32_t {
    kForward, kBack, kLeft, kRight, kJump, kCrouch, kFaster, kSlower, kWalk, kWall, kFire, kAltFire, kInteract, kScope, kReload,
    kWhistle, kInventory, kOpsat, kZoom, kNight, kThermal, kEmf, kCamera, kPause, kQuickSave, kQuickLoad, kHud, kActions
};
constexpr int kWheelUp = 0x0E, kWheelDown = 0x0F;  // the wheel's notches as keys, numbers Windows has for nothing

const char* Id(uint32_t action);             // its name in settings.toml after key_
std::string Text(uint32_t action);           // its keys' names
void SetText(uint32_t action, const std::string& names);
void Restore();
int Bound(uint32_t action, int slot);        // slot 0 or 1: a Windows key code, 0 for none

void AddTab();
bool Capturing();                            // the tab waits for the key to give an action
void Offer(int vk);                          // pad_input.cpp: a key went down meanwhile

// What the game's side says of the moment, and takes from the keys. Only the campaign does either
struct Moment {
    bool own_reload = false;   // it has reloading on its own: the key is not A
    bool steps = false;        // the walking speed counts, else moving is the whole stick
    bool scope = false;        // the wheel zooms, by an event, or by the left stick's button when own_reload is not set
    bool camera = false;       // the wheel zooms, by the left stick
    bool leaves = false;       // B leaves what the player is at: so does the pause key
    bool lock = false;         // the lock picks
    bool keypad = false;       // the fire button presses the chosen key
    bool list = false;         // the list of what can be done here is open: the wheel steps it
};
void SetMoment(const Moment& now);
Moment Now();
enum class Event : uint32_t { Reload, QuickSave, QuickLoad, ZoomIn, ZoomOut, Hud };
void Press(Event e);
bool Take(Event e);            // pressed since the last call
enum class Tap : uint32_t { None, A, Start, Up, Down, StickUp, StickDown };
void Do(Tap tap);              // the pad's, one after the other
Tap Playing(double seconds);   // pad_input.cpp: the one held at that time
void PressPad(int number);     // a number pad's key: 0-8 the digits 1-9, 9 *, 10 0, 11 #
int TakePad();                 // -1 for none
enum class Page : uint32_t { Other, Title, Pause };  // the title takes nothing but START, which also closes the pause menu
void SetPage(Page page);
Page Open();
uint32_t Moving();             // the move keys held: 1 forward, 2 back, 4 left, 8 right
void SetMoving(uint32_t held);

}  // namespace keys
