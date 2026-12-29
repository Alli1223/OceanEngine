#pragma once

#include "TacklePanel.hpp"

#include <engine/foraging/FindType.hpp>

namespace game {

// The crew's basket, and their collection book: what they have gathered on every kind of island,
// and what they have caught.
class BookPanel {
public:
    static constexpr size_t kFishPage = 6; // after the basket and one for each of ocean::bookPages()
    void open() { m_open = true; } // where it was left
    void open(size_t page) { m_open = true, m_page = page; }
    void close() { m_open = false, m_shown.reset(); }
    bool isOpen() const { return m_open; }
    // Draws it. Returns an order for the server, if a button was pressed.
    std::optional<uint16_t> draw(Ui& ui, const ocean::GameClient& client);
    std::optional<TacklePanel::Shown> shown() const { return isOpen() ? m_shown : std::nullopt; }
    // What the merchant gives for what is in the basket: a page of TradePanel
    static std::optional<uint16_t> shop(Ui& ui, const ocean::GameClient& client, const Rect& where, const ocean::Island& island);

private:
    bool m_open = false;
    size_t m_page = 0;
    std::optional<TacklePanel::Shown> m_shown;
};

// A little drawing of it, `size` across; only its shape if it has not been found yet.
void findPicture(Canvas& draw, ocean::FindKind kind, glm::vec2 centre, float size, bool known = true, float alpha = 1.0f);
std::string findTitle(ocean::FindKind kind); // "Wild apple"

} // namespace game
