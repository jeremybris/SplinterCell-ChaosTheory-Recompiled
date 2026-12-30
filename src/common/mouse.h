#pragma once
#include <cstdint>

// The mouse and what the keyboard means just now. Windows' raw input; on Linux the runtime's window gives
// the counts (app::MouseLook).
namespace mouse {

extern uint32_t sensitivity;  // settings.toml: mouse_sensitivity in percent, 100 = 0.04 degrees a count
extern uint32_t vertical;     // settings.toml: mouse_vertical, up and down in percent of that
extern bool invert_y;         // settings.toml: mouse_invert_y
// Versus: percent of the sensitivity as a mercenary, through a sight or the binoculars, and on cameras
inline uint32_t mercenary = 100, zoomed = 100, cameras = 100;

void Start(void* hwnd);                    // window thread, the game window is up
bool Message(uint32_t msg, intptr_t lp, intptr_t* result);  // window thread; true: taken
void Looked();                             // game thread, the player's look has run this frame: the game is in play
bool InPlay();                             // it ran within the last moments, so not a menu, a movie or a load
void Take(float& dx, float& dy);           // game thread: counts since the last call, right and down positive
void Add(float dx, float dy);              // counts from elsewhere (the input script)
void Wheel(int notches);                   // up positive
int TakeWheel();                           // whole notches since the last call
// The cursor in a menu, 0 to 1 across the window's inside and down it; false when it is not over it
bool Cursor(float& x, float& y, float& aspect);
uint32_t Clicks();                         // of the left button, let go over the window, so far
void Click();
void Point(float x, float y);              // the input script's cursor, in place of the real one

}  // namespace mouse
