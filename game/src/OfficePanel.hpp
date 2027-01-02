#pragma once

#include "PackPanel.hpp"
#include "Widgets.hpp"

#include <engine/multiplayer/GameClient.hpp>

#include <cstdint>
#include <optional>

namespace game {

struct LandOrder;

// The book in the main building of one's island: wagons to order, tools and the like to buy and sell, and the building itself, to be made larger or
// given another style.
class OfficePanel {
public:
    void open(size_t page = 0) { m_open = true, m_page = page, m_size.reset(); }
    void close() { m_open = false; }
    bool isOpen() const { return m_open; }
    std::optional<LandOrder> draw(Ui& ui, const ocean::GameClient& client);
    GearCounter gear; // a page of it

private:
    std::optional<LandOrder> wagons(Ui& ui, const ocean::GameClient& client, Rect r);
    std::optional<LandOrder> building(Ui& ui, const ocean::GameClient& client, const ocean::Homestead& land, Rect r);
    bool m_open = false;
    size_t m_page = 0;
    std::optional<size_t> m_size; // looked at; that of the building there to begin with
};

} // namespace game
