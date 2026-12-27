#pragma once

#include "Widgets.hpp"

#include <engine/multiplayer/GameClient.hpp>
#include <engine/world/Props.hpp>

#include <cstdint>
#include <optional>

namespace game {

// The rack of rods, the bobbers, the book of catches; and a chest full of fish.
class TacklePanel {
public:
    enum class View : uint8_t { Closed, Tackle, Chest };
    void open(size_t page) { m_view = View::Tackle, m_page = page; } // 0 rods, 1 bobbers, 2 the book
    void openChest(uint16_t chest) { m_view = View::Chest, m_chest = chest; } // Fitting::worth
    void close() { m_view = View::Closed, m_shown.reset(); }
    bool isOpen() const { return m_view != View::Closed; }
    // Draws it. Returns an order for the server, if a button was pressed.
    std::optional<uint16_t> draw(Ui& ui, const ocean::GameClient& client);
    // What to show in front of the camera, and how large it is
    struct Shown {
        ocean::PropKind kind;
        float reach;
    };
    std::optional<Shown> shown() const { return isOpen() ? m_shown : std::nullopt; }
    // The merchant's rods and bobbers: a page of TradePanel
    static std::optional<uint16_t> shop(Ui& ui, const ocean::GameClient& client, const Rect& where);

private:
    std::optional<uint16_t> chest(Ui& ui, const ocean::GameClient& client, Rect where);

    View m_view = View::Closed;
    size_t m_page = 0;
    uint16_t m_chest = 0;
    std::optional<Shown> m_shown;
};

} // namespace game
