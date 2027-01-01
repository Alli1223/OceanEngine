#pragma once

#include "Widgets.hpp"

#include <engine/multiplayer/GameClient.hpp>

#include <cstdint>
#include <optional>

namespace game {

// The manifest on its board: how much food and wood the ship has, and everything else that is stowed
// aboard. Opened at the shelves in the stockpile room as well.
class ManifestPanel {
public:
    void open() { m_open = true; }
    void close() { m_open = false; }
    bool isOpen() const { return m_open; }
    // Draws it. Returns an order for the server, if a button was pressed.
    std::optional<uint16_t> draw(Ui& ui, const ocean::GameClient& client);

    // At the merchant's: a line for each of the two, with a button to buy more
    static constexpr float kShopHeight = 52.0f;
    static std::optional<uint16_t> shop(Ui& ui, const ocean::GameClient& client, Rect row);

private:
    bool m_open = false;
};

} // namespace game
