#pragma once

#include "Widgets.hpp"

#include <engine/multiplayer/GameClient.hpp>

#include <string>
#include <cstdint>
#include <optional>

namespace game {

// The furniture seller's wares, and the ship's store: two views of the same list.
class FurniturePanel {
public:
    enum class View : uint8_t { Closed, Shop, Store };
    void open(View view) { m_view = view; }
    bool isOpen() const { return m_view != View::Closed; }
    View view() const { return m_view; }
    // Draws it. Returns an order for the server, if a button was pressed.
    std::optional<uint16_t> draw(Ui& ui, const ocean::GameClient& client);
    // The piece to show in front of the camera
    std::optional<uint8_t> shown() const { return isOpen() ? m_shown : std::nullopt; }

private:
    View m_view = View::Closed;
    size_t m_area = 0; // of the ship, in the shop
    std::optional<uint8_t> m_shown;
    std::string m_search; // in its lists
};

} // namespace game
