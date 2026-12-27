#pragma once

#include "Paper.hpp"

#include <engine/multiplayer/GameClient.hpp>

#include <optional>

namespace game {

// Bent over the chart table: the whole chart to look around on, and to draw a course on for all to see.
class ChartPanel {
public:
    void open() { m_open = m_fresh = true; }
    void close() { m_open = false; }
    bool isOpen() const { return m_open; }
    struct Order {
        uint16_t order = 0;
        glm::vec2 mark{0.0f};
    };
    // Draws it. Returns an order for the server, if something was drawn or rubbed out.
    std::optional<Order> draw(Ui& ui, const ocean::GameClient& client);

private:
    bool m_open = false, m_fresh = false;
    glm::vec2 m_middle{0.0f};
    float m_reach = 3000.0f; // metres from the middle to the edge
    ChartIslands m_islands;
};

} // namespace game
