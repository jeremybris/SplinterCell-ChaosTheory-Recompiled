#pragma once
#include <cstdint>

// 16:9. A program that shows a wide view of the world says so for each one it draws. For a moment after that the frame
// is shown 16:9, with the canvas's pictures squeezed towards the middle, which the wider picture undoes. Menus, briefings
// and movies have no such view and are shown 4:3, as they are drawn.
namespace wide {
constexpr float kWiden = (16.0f / 9.0f) / (4.0f / 3.0f);
void SawView();       // game thread
void Split(bool on);  // game thread: two views side by side, each with its own middle
bool Frame();         // any thread
float FrameAspect();  // GameInfo::frame_aspect, asked once for each frame shown
// The canvas's vertices on their way to be drawn, game thread: 24 bytes each with x first, count of them at a guest
// address.
void Tiles(uint32_t vertices, uint32_t count);
// x of the middle, -1 to 1 across the frame, and the width in pixels, of a picture given that way
void Sprite(float& x, float& width);
}  // namespace wide
