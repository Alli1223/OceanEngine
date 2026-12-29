#pragma once

#include "Widgets.hpp"

#include <engine/multiplayer/GameClient.hpp>

#include <cstdint>
#include <optional>

namespace game {

// The weaponsmith's counter: weapons, what makes them better, and what to fire. Everything listed
// comes from the tables in combat/Weapons.cpp.
class WeaponPanel {
public:
    void open(size_t page = 0) { m_open = true, m_page = page; } // 0 weapons, 1 upgrades, 2 ammunition
    void close() { m_open = false, m_shown.reset(), m_tried.reset(); }
    bool isOpen() const { return m_open; }
    // Draws it. Returns an order for the server, if a button was pressed.
    std::optional<uint16_t> draw(Ui& ui, const ocean::GameClient& client);
    // The weapon to show in front of the camera
    std::optional<uint8_t> shown() const { return isOpen() ? m_shown : std::nullopt; }

private:
    void compare(Ui& ui, const ocean::Arsenal& own, Rect where) const; // what it can do

    bool m_open = false;
    size_t m_page = 0;
    std::optional<uint8_t> m_shown;
    std::optional<size_t> m_tried; // an upgrade the mouse is on
};

} // namespace game
