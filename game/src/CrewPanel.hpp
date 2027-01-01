#pragma once

#include "Widgets.hpp"

#include <engine/multiplayer/GameClient.hpp>

#include <cstdint>
#include <optional>

namespace game {

// The hired hands: the board aboard, where everybody has a task and one sees how they are; a word
// with one of them; and the job board of a harbour, where they sign on and are paid off.
class CrewPanel {
public:
    void openBoard() { m_view = View::Board; }
    void openJobs(size_t page = 0) { m_view = View::Jobs, m_page = page; } // 0 who is looking for a ship, 1 the crew
    void talkTo(uint8_t hand) { m_view = View::One, m_who = hand; }
    void close() { m_view = View::Closed; }
    bool isOpen() const { return m_view != View::Closed; }
    // Draws it. Returns an order for the server, if a button was pressed.
    std::optional<uint16_t> draw(Ui& ui, const ocean::GameClient& client);

private:
    enum class View : uint8_t { Closed, Board, One, Jobs };
    std::optional<uint16_t> board(Ui& ui, const ocean::GameClient& client);
    std::optional<uint16_t> purse(Ui& ui, const ocean::GameClient& client, Rect row);
    std::optional<uint16_t> castaway(Ui& ui, const ocean::GameClient& client);
    std::optional<uint16_t> jobs(Ui& ui, const ocean::GameClient& client);
    std::optional<uint16_t> hand(Ui& ui, const ocean::GameClient& client, Rect row, const ocean::Hand& hand, bool atSea);

    View m_view = View::Closed;
    size_t m_page = 0;
    uint8_t m_who = 0;
};

} // namespace game
