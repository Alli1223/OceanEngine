#include "FurniturePanel.hpp"

#include <engine/world/Furniture.hpp>

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <format>
#include <string>

namespace game {

using namespace ocean;

namespace {
constexpr std::array<const char*, static_cast<size_t>(Area::Count)> kAreas{"Kitchen", "Head", "Living", "Bedroom", "Decoration", "Cargo"};

std::string title(const ItemType& type) { // "a deep sofa" -> "Deep sofa"
    std::string s = type.name;
    for (const char* article : {"a ", "an ", "the ", "some "})
        if (s.starts_with(article)) {
            s.erase(0, std::char_traits<char>::length(article));
            break;
        }
    s[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(s[0])));
    return s;
}
} // namespace

std::optional<uint16_t> FurniturePanel::draw(const GameClient& client) {
    if (!isOpen()) return std::nullopt;
    const AdventureState& a = client.adventure();
    const bool shop = m_view == View::Shop;
    const PlayerState& self = client.predicted();
    if (shop ? !nearTownsperson(self, TownRole::FurnitureSeller, client.boats(), *client.simulation()) : !self.boat) { // walked away
        m_view = View::Closed;
        return std::nullopt;
    }
    std::optional<uint16_t> order;
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    const float scale = 1.35f;
    ImGui::SetNextWindowPos({screen.x * 0.05f, screen.y * 0.5f}, ImGuiCond_Always, {0.0f, 0.5f});
    ImGui::SetNextWindowSize({std::min(560.0f, screen.x * 0.5f), screen.y * 0.72f});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {18.0f, 14.0f});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 10.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {9.0f, 5.0f});
    const std::array<std::pair<ImGuiCol, ImVec4>, 11> colors{{{ImGuiCol_WindowBg, {0.030f, 0.014f, 0.006f, 0.93f}},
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
    for (const auto& [slot, color] : colors) ImGui::PushStyleColor(slot, color);
    if (ImGui::Begin("Furniture", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * scale);
        ImGui::TextUnformatted(shop ? "Furniture for ships and houses" : "The ship's store");
        const std::string gold = std::format("{} gold", a.gold);
        ImGui::SameLine(ImGui::GetWindowWidth() - ImGui::CalcTextSize(gold.c_str()).x - 24.0f);
        ImGui::TextColored({1.0f, 0.62f, 0.15f, 1.0f}, "%s", gold.c_str());
        ImGui::TextDisabled("%s", shop ? "What you buy goes to the ship's store (x: owned)." : "Take something out, then choose a place for it.");
        ImGui::Separator();
        const size_t kinds = static_cast<size_t>(std::ranges::count_if(a.store, [](const Stored& s) { return s.count > 0; }));
        if (!shop && kinds == 0) ImGui::TextWrapped("%s", "\nIt is empty. Buy furniture from the seller in a village square, or put away something from the ship: take the hammer (4), pick it up and press X.");
        const float foot = 2.2f * ImGui::GetFrameHeight();
        auto rows = [&](std::optional<size_t> area) {
            ImGui::BeginChild("list", {0.0f, -foot});
            for (size_t t = 0; t < itemTypes().size(); ++t) {
                const ItemType& type = itemTypes()[t];
                if (!type.furniture()) continue;
                const auto id = static_cast<uint8_t>(t);
                const FurniturePiece& piece = kPieces[static_cast<size_t>(type.piece)];
                const auto stored = std::ranges::find(a.store, id, &Stored::type);
                const int owned = stored != a.store.end() ? stored->count : 0;
                if (shop ? piece.price == 0 && owned == 0 : owned == 0) continue;
                if (area && static_cast<size_t>(piece.area) != *area) continue;
                if (!m_shown) m_shown = id;
                ImGui::PushID(static_cast<int>(t));
                const ImVec2 row = ImGui::GetCursorScreenPos();
                const float width = ImGui::GetContentRegionAvail().x, height = ImGui::GetFrameHeight();
                if (ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) && ImGui::IsMouseHoveringRect(row, {row.x + width, row.y + height + 3.0f})) m_shown = id;
                if (m_shown == id) ImGui::GetWindowDrawList()->AddRectFilled({row.x - 4.0f, row.y - 1.0f}, {row.x + width, row.y + height + 1.0f}, ImGui::GetColorU32(ImGuiCol_HeaderHovered), 4.0f);
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(title(type).c_str());
                if (owned > 0) {
                    ImGui::SameLine();
                    ImGui::TextDisabled("x%d", owned);
                }
                if (shop) {
                    if (owned > 0 && furnitureReturn(id) > 0) {
                        const std::string sell = std::format("Sell {}", furnitureReturn(id));
                        ImGui::SameLine(width - 205.0f);
                        if (ImGui::Button(sell.c_str(), {92.0f, 0.0f})) order = orderFor(Order::SellBack, id);
                    }
                    if (piece.price > 0) {
                        ImGui::SameLine(width - 106.0f);
                        ImGui::BeginDisabled(a.gold < piece.price);
                        if (ImGui::Button(std::format("Buy {}", piece.price).c_str(), {100.0f, 0.0f})) order = orderFor(Order::Buy, id);
                        ImGui::EndDisabled();
                    }
                } else {
                    ImGui::SameLine(width - 106.0f);
                    ImGui::BeginDisabled(self.carrying != 0);
                    if (ImGui::Button("Take out", {100.0f, 0.0f})) {
                        order = orderFor(Order::TakeOut, id);
                        m_view = View::Closed;
                    }
                    ImGui::EndDisabled();
                }
                ImGui::PopID();
            }
            ImGui::EndChild();
        };
        if (shop) {
            if (ImGui::BeginTabBar("areas")) {
                for (size_t i = 0; i < kAreas.size(); ++i)
                    if (ImGui::BeginTabItem(kAreas[i])) {
                        rows(i);
                        ImGui::EndTabItem();
                    }
                ImGui::EndTabBar();
            }
        } else {
            rows(std::nullopt);
        }
        ImGui::Separator();
        if (ImGui::Button("Close", {110.0f, 0.0f})) m_view = View::Closed;
        ImGui::SameLine();
        ImGui::TextDisabled("B");
        ImGui::PopFont();
    }
    ImGui::End();
    ImGui::PopStyleColor(static_cast<int>(colors.size()));
    ImGui::PopStyleVar(4);
    if (!isOpen()) m_shown.reset();
    return order;
}

} // namespace game
