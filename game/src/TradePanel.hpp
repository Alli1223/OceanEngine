#pragma once

#include "PackPanel.hpp"
#include "Widgets.hpp"

#include <engine/multiplayer/GameClient.hpp>

#include <string>
#include <cstdint>
#include <optional>
#include <vector>

namespace game {

// What the merchant at the pier buys, sells and wants taken elsewhere.
class TradePanel {
public:
    void open(size_t page = 0) { m_open = true, m_page = page; }
    void close() { m_open = false; }
    bool isOpen() const { return m_open; }
    // Draws it. Returns an order for the server, if a button was pressed.
    std::optional<uint16_t> draw(Ui& ui, const ocean::GameClient& client);
    GearCounter gear; // a page of it

private:
    bool m_open = false;
    size_t m_page = 0;
    // Villages within reach of this one: they don't move
    uint64_t m_island = 0;
    uint32_t m_seed = 0;
    std::vector<ocean::Island> m_villages;
    std::string m_search; // in its lists
};

} // namespace game
