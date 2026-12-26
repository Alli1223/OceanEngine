#pragma once

#include <imgui.h>

#include <string>

namespace game {

inline constexpr float kTextScale = 1.45f;

// align: 0 = to the right of `at`, 0.5 = centred on it, 1 = to the left
inline void hudText(ImDrawList& draw, ImVec2 at, ImU32 color, const std::string& text, float scale = 1.0f, float align = 0.5f, bool shadow = true) {
    ImFont* font = ImGui::GetFont();
    const float size = ImGui::GetFontSize() * kTextScale * scale;
    const ImVec2 extent = font->CalcTextSizeA(size, 1e6f, 0.0f, text.c_str());
    const ImVec2 p{at.x - extent.x * align, at.y - extent.y * 0.5f};
    if (shadow) draw.AddText(font, size, {p.x + 1.5f, p.y + 1.5f}, IM_COL32(0, 0, 0, (color >> IM_COL32_A_SHIFT) * 3 / 4), text.c_str());
    draw.AddText(font, size, p, color, text.c_str());
}

} // namespace game
