#pragma once

// A line of text over each half of a split screen, drawn by the host: the campaign has no font for the console's own text.
namespace hints {
void Set(int half, const char* text);  // text that stays valid; null for none
void Draw();                           // in the ImGui frame
}  // namespace hints
