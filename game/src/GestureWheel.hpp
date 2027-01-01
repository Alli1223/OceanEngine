#pragma once

#include "Widgets.hpp"

#include <engine/multiplayer/GameClient.hpp>

#include <cstdint>
#include <optional>

namespace game {

// T: what to do with one's hands, from emotes(), in a ring. With an instrument in them: what to play, from tunes().
class GestureWheel {
public:
    static bool ready(const ocean::PlayerState& self); // standing about with nothing else to do
    void open() { m_open = true; }
    void close() { m_open = false; }
    bool isOpen() const { return m_open; }
    std::optional<uint16_t> draw(Ui& ui, const ocean::GameClient& client, double time); // PlayerInput::target

private:
    bool m_open = false;
};

} // namespace game
