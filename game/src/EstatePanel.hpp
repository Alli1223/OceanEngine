#pragma once

#include "Widgets.hpp"

#include <engine/multiplayer/GameClient.hpp>

#include <string>
#include <cstdint>
#include <optional>
#include <utility>

namespace game {

struct LandOrder;

// The board beside the yard: what is in it, what traders may do with it, and how the island is doing.
class EstatePanel {
public:
    void open(size_t page = 0) { m_open = true, m_page = page; }
    void close() { m_open = false; }
    bool isOpen() const { return m_open; }
    std::optional<LandOrder> draw(Ui& ui, const ocean::GameClient& client);
    std::optional<std::pair<uint16_t, ocean::Bench>> wantsBench() { return std::exchange(m_bench, std::nullopt); } // which of the workshops they would like to see to

private:
    std::optional<LandOrder> yard(Ui& ui, const ocean::GameClient& client, const ocean::Homestead& land, Rect r);
    std::optional<LandOrder> trade(Ui& ui, const ocean::GameClient& client, const ocean::Homestead& land, Rect r);
    void workshops(Ui& ui, const ocean::GameClient& client, const ocean::Homestead& land, Rect r);
    std::optional<LandOrder> villagers(Ui& ui, const ocean::GameClient& client, const ocean::Homestead& land, Rect r);
    std::optional<LandOrder> town(Ui& ui, const ocean::GameClient& client, const ocean::Homestead& land, Rect r, Rect foot);
    std::optional<LandOrder> residents(Ui& ui, const ocean::GameClient& client, const ocean::Homestead& land, Rect r, Rect foot);
    void island(Ui& ui, const ocean::GameClient& client, const ocean::Homestead& land, Rect r);
    bool m_open = false;
    size_t m_page = 0;
    std::optional<std::pair<uint16_t, ocean::Bench>> m_bench;
    std::string m_search; // in its lists
};

} // namespace game
