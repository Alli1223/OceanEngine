#pragma once

#include "PackPanel.hpp"
#include "Widgets.hpp"

#include <engine/multiplayer/GameClient.hpp>

#include <cstdint>
#include <optional>

namespace game {

// The harbour master's counter: rowing boats, what makes them better, and another look for the
// ship. Everything listed comes from the tables in boats/Shipyard.cpp.
class HarbourPanel {
public:
    void open(size_t page = 0) { m_open = true, m_page = page; } // 0 rowing boats, 1 sails, 2 the rest of the ship
    void close() { m_open = false, m_wheel.reset(), gear.begin(); }
    bool isOpen() const { return m_open; }
    // Draws it. Returns an order for the server, if a button was pressed.
    std::optional<uint16_t> draw(Ui& ui, const ocean::GameClient& client);
    // The steering wheel to show in front of the camera
    std::optional<ocean::PropKind> shown() const { return isOpen() ? m_wheel : std::nullopt; }
    GearCounter gear; // a page of it

private:
    bool m_open = false;
    size_t m_page = 0;
    std::optional<ocean::PropKind> m_wheel;
};

} // namespace game
