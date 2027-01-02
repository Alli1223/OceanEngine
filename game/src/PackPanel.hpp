#pragma once

#include "BuildMode.hpp"
#include "Widgets.hpp"

#include <engine/multiplayer/GameClient.hpp>

#include <optional>
#include <utility>

namespace game {

// I: what one has with them. Things are dragged from one place to another, or out of the bag to drop them.
class PackPanel {
public:
    void open() { m_open = true, m_from.reset(); }
    void close() { m_open = false, m_from.reset(); }
    bool isOpen() const { return m_open; }
    std::optional<LandOrder> draw(Ui& ui, const ocean::GameClient& client, int& chosen); // chosen: the place on the belt that is in hand

private:
    bool m_open = false;
    std::optional<size_t> m_from; // being dragged
    size_t m_shown = 0;
};

// A counter where tools, rods, weapons, lanterns and instruments are sold, and bought back: in the offices all of
// them, at a merchant's the basics. A page in the panels there.
class GearCounter {
public:
    void draw(Ui& ui, const ocean::GameClient& client, Rect r, bool basics);
    std::optional<LandOrder> take() { return std::exchange(m_wish, std::nullopt); } // what was clicked
    void begin() { m_shown.reset(); }
    std::optional<uint8_t> shown() const { return m_shown; } // the item they look at

private:
    size_t m_page = 0;
    std::optional<LandOrder> m_wish;
    std::optional<uint8_t> m_shown;
};

} // namespace game
