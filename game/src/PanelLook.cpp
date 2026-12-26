#include "PanelLook.hpp"

#include <imgui.h>

#include <array>
#include <cctype>
#include <utility>

namespace game {

namespace {
const std::array<std::pair<ImGuiCol, ImVec4>, 14> colors{{{ImGuiCol_TableHeaderBg, {0.10f, 0.045f, 0.015f, 1.0f}},
                                                              {ImGuiCol_TableRowBgAlt, {0.30f, 0.15f, 0.05f, 0.10f}},
                                                              {ImGuiCol_TextDisabled, {0.62f, 0.50f, 0.34f, 1.0f}},
                                                              {ImGuiCol_WindowBg, {0.030f, 0.014f, 0.006f, 0.93f}},
                                                              {ImGuiCol_Border, {0.35f, 0.17f, 0.05f, 0.9f}},
                                                              {ImGuiCol_Text, {0.95f, 0.85f, 0.66f, 1.0f}},
                                                              {ImGuiCol_Button, {0.16f, 0.070f, 0.022f, 1.0f}},
                                                              {ImGuiCol_ButtonHovered, {0.34f, 0.16f, 0.045f, 1.0f}},
                                                              {ImGuiCol_ButtonActive, {0.50f, 0.25f, 0.07f, 1.0f}},
                                                              {ImGuiCol_Tab, {0.08f, 0.035f, 0.012f, 1.0f}},
                                                              {ImGuiCol_TabHovered, {0.34f, 0.16f, 0.045f, 1.0f}},
                                                              {ImGuiCol_TabSelected, {0.24f, 0.11f, 0.032f, 1.0f}},
                                                              {ImGuiCol_HeaderHovered, {0.14f, 0.065f, 0.02f, 0.9f}},
                                                              {ImGuiCol_Separator, {0.35f, 0.17f, 0.05f, 0.6f}}}};
} // namespace

PanelLook::PanelLook() {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {18.0f, 14.0f});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 10.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {9.0f, 5.0f});
    for (const auto& [slot, color] : colors) ImGui::PushStyleColor(slot, color);
}
PanelLook::~PanelLook() {
    ImGui::PopStyleColor(static_cast<int>(colors.size()));
    ImGui::PopStyleVar(4);
}

std::string itemTitle(const ocean::ItemType& type) { // "a deep sofa" -> "Deep sofa"
    std::string s = type.name;
    for (const char* article : {"a ", "an ", "the ", "some "})
        if (s.starts_with(article)) {
            s.erase(0, std::char_traits<char>::length(article));
            break;
        }
    s[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(s[0])));
    return s;
}

} // namespace game
