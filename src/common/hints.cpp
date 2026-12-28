#include "common/hints.h"

#include <imgui.h>

#include <algorithm>
#include <atomic>

#include "common/wide.h"

static std::atomic<const char*> g_text[2];

void hints::Set(int half, const char* text) { g_text[half] = text; }

void hints::Draw() {
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    const float aspect = std::max(4.0f / 3, wide::FrameAspect());
    const float width = std::min(screen.x, screen.y * aspect), height = std::min(screen.y, screen.x / aspect);
    ImFont* font = ImGui::GetFont();
    const float size = height / 26;
    for (int half = 0; half < 2; half++) {
        const char* text = g_text[half];
        if (!text) continue;
        const ImVec2 extent = font->CalcTextSizeA(size, FLT_MAX, 0, text);
        const ImVec2 at = {screen.x / 2 + (half ? 1 : -1) * width / 4 - extent.x / 2, screen.y / 2 + height * 0.18f};
        ImDrawList* list = ImGui::GetBackgroundDrawList();
        const float pad = size * 0.4f;
        list->AddRectFilled({at.x - pad, at.y - pad / 2}, {at.x + extent.x + pad, at.y + extent.y + pad / 2}, IM_COL32(0, 0, 0, 150));
        list->AddText(font, size, at, IM_COL32(190, 235, 170, 255), text);
    }
}
