#include "TradePanel.hpp"

#include "PanelLook.hpp"
#include "Wayfinding.hpp"

#include <engine/items/Trade.hpp>
#include <engine/world/IslandName.hpp>

#include <glm/geometric.hpp>
#include <imgui.h>

#include <algorithm>
#include <format>
#include <string>

namespace game {

using namespace ocean;

std::optional<uint16_t> TradePanel::draw(const GameClient& client) {
    if (!m_open) return std::nullopt;
    const AdventureState& a = client.adventure();
    const PlayerState& self = client.predicted();
    const WorldGenerator& world = *client.world();
    const glm::vec3 p = worldPose(self, client.boats()).position;
    const auto island = world.nearestIsland({p.x, p.z}, 100.0f);
    if (!island || !nearTownsperson(self, TownRole::Merchant, client.boats(), *client.simulation())) { // walked away
        m_open = false;
        return std::nullopt;
    }
    if (m_villages.empty() || m_island != island->id() || m_seed != client.config().world.seed) {
        m_island = island->id();
        m_seed = client.config().world.seed;
        m_villages = villagesAround(world, island->square);
    }
    std::optional<uint16_t> order;
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    const PanelLook look;
    const ImVec4 gilt{1.0f, 0.62f, 0.15f, 1.0f};
    ImGui::SetNextWindowPos({screen.x * 0.5f, screen.y * 0.5f}, ImGuiCond_Always, {0.5f, 0.5f});
    ImGui::SetNextWindowSize({std::min(1000.0f, screen.x * 0.9f), std::min(620.0f, screen.y * 0.85f)});
    if (ImGui::Begin("Trade", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.35f);
        ImGui::Text("The merchant at %s", islandName(world, *island).c_str());
        const std::string gold = std::format("{} gold", a.gold);
        ImGui::SameLine(ImGui::GetWindowWidth() - ImGui::CalcTextSize(gold.c_str()).x - 24.0f);
        ImGui::TextColored(gilt, "%s", gold.c_str());
        const double left = (marketPeriod(a.time) + 1) * kMarketSeconds - a.time;
        ImGui::TextDisabled("New prices and jobs in %s", clockText(left).c_str());
        const float foot = 1.6f * ImGui::GetFrameHeight();
        if (ImGui::BeginTabBar("trade")) {
            if (ImGui::BeginTabItem("Goods")) {
                ImGui::BeginChild("goods", {0.0f, -foot});
                if (ImGui::BeginTable("list", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_PadOuterX)) {
                    ImGui::TableSetupColumn("Goods", ImGuiTableColumnFlags_WidthStretch, 1.1f);
                    ImGui::TableSetupColumn("They pay", ImGuiTableColumnFlags_WidthFixed, 105.0f);
                    ImGui::TableSetupColumn("Best price elsewhere", ImGuiTableColumnFlags_WidthStretch, 1.6f);
                    ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 118.0f);
                    ImGui::TableHeadersRow();
                    for (const bool sold : {true, false}) // what they have first
                        for (size_t t = 0; t < itemTypes().size(); ++t) {
                            const auto id = static_cast<uint8_t>(t);
                            const Quote q = quote(world, *island, id, a.time, a.gluts);
                            if (q.sell == 0 || (q.buy > 0) != sold) continue;
                            const Island* best = nullptr;
                            uint16_t most = 0;
                            for (const Island& v : m_villages) {
                                if (v.id() == m_island) continue;
                                if (const uint16_t pays = quote(world, v, id, a.time, a.gluts).sell; pays > most) most = pays, best = &v;
                            }
                            ImGui::TableNextRow();
                            ImGui::TableNextColumn();
                            ImGui::AlignTextToFramePadding();
                            ImGui::TextUnformatted(itemTitle(itemTypes()[t]).c_str());
                            ImGui::TableNextColumn();
                            ImGui::Text("%d", q.sell);
                            ImGui::TableNextColumn();
                            if (best) {
                                const glm::vec2 way = best->square - island->square;
                                const std::string where = std::format("{}  {}, {} {}", most, islandName(world, *best), distanceText(glm::length(way)), compassPoint(bearing(way)));
                                if (sold && most > q.buy) ImGui::TextColored(gilt, "%s", where.c_str());
                                else ImGui::TextDisabled("%s", where.c_str());
                            }
                            ImGui::TableNextColumn();
                            if (!sold) continue;
                            ImGui::PushID(static_cast<int>(t));
                            ImGui::BeginDisabled(a.gold < q.buy);
                            if (ImGui::Button(std::format("Buy {}", q.buy).c_str(), {110.0f, 0.0f})) order = orderFor(Order::BuyGoods, id);
                            ImGui::EndDisabled();
                            ImGui::PopID();
                        }
                    ImGui::EndTable();
                }
                ImGui::EndChild();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Deliveries")) {
                ImGui::BeginChild("jobs", {0.0f, -foot});
                const auto describe = [&](uint8_t type, int16_t x, int16_t z) {
                    const Island to = world.islandInCell(x, z).value_or(Island{});
                    const glm::vec2 way = to.square - island->square;
                    ImGui::AlignTextToFramePadding();
                    ImGui::Text("%s to %s", itemTitle(itemTypes()[type]).c_str(), islandName(world, to).c_str());
                    return to.id() == m_island ? std::string("Here!") : std::format("{} to the {}", distanceText(glm::length(way)), compassPoint(bearing(way)));
                };
                const float edge = ImGui::GetContentRegionAvail().x;
                const auto offers = offersAt(world, *island, a.time, a.taken);
                ImGui::TextColored(gilt, "Wanted: a ship to take");
                if (offers.empty()) ImGui::TextDisabled("Nothing at the moment. Come back later.");
                for (const Offer& o : offers) {
                    ImGui::PushID(o.index);
                    const std::string way = describe(o.type, o.cellX, o.cellZ);
                    ImGui::SameLine(edge - 118.0f);
                    ImGui::BeginDisabled(a.deliveries.size() >= kMaxDeliveries);
                    if (ImGui::Button("Take it", {110.0f, 0.0f})) order = orderFor(Order::TakeJob, jobNumber(marketPeriod(a.time), o.index));
                    ImGui::EndDisabled();
                    ImGui::TextDisabled("    %s.  %d gold if it is there in %s%s", way.c_str(), o.reward, clockText(static_cast<double>(o.seconds)).c_str(), itemTypes()[o.type].fragile ? ".  Fragile!" : "");
                    ImGui::PopID();
                }
                if (!a.deliveries.empty()) {
                    ImGui::Separator();
                    ImGui::TextColored(gilt, "What the crew has taken on");
                    for (size_t i = 0; i < a.deliveries.size(); ++i) {
                        const Delivery& job = a.deliveries[i];
                        ImGui::PushID(100 + static_cast<int>(i));
                        const std::string way = describe(job.type, job.cellX, job.cellZ);
                        ImGui::SameLine(edge - 118.0f);
                        if (ImGui::Button("Give up", {110.0f, 0.0f})) order = orderFor(Order::GiveUpJob, static_cast<uint8_t>(i));
                        ImGui::TextDisabled("    %s.  %s", way.c_str(), jobText(job, a.time).c_str());
                        ImGui::PopID();
                    }
                }
                ImGui::EndChild();
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
        ImGui::Separator();
        if (ImGui::Button("Close", {110.0f, 0.0f})) m_open = false;
        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("Carry goods here to sell them. What you buy is yours to carry aboard.");
        ImGui::PopFont();
    }
    ImGui::End();
    return order;
}

} // namespace game
