#pragma once

#include "Widgets.hpp"

#include <engine/multiplayer/GameClient.hpp>

#include <cstdint>
#include <optional>

namespace game {

struct LandOrder;

// At the trough of a pen on an island of one's own: who lives in it, how they are, and who else there is to buy.
class LivestockPanel {
public:
    void open(uint16_t pen) { m_open = true, m_pen = pen, m_sure = 0; }
    void close() { m_open = false; }
    bool isOpen() const { return m_open; }
    std::optional<LandOrder> draw(Ui& ui, const ocean::GameClient& client);

private:
    bool m_open = false;
    uint16_t m_pen = 0;
    uint16_t m_sure = 0; // the animal they have been asked about: do they really want to sell it?
};

} // namespace game
