#pragma once

#include "Widgets.hpp"

#include <engine/multiplayer/GameClient.hpp>

#include <cstdint>
#include <optional>

namespace game {

struct LandOrder;

// At an empty field: what to sow there, from crops().
class SeedPanel {
public:
    void open(uint16_t field) { m_open = true, m_field = field; }
    void close() { m_open = false; }
    bool isOpen() const { return m_open; }
    std::optional<LandOrder> draw(Ui& ui, const ocean::GameClient& client);

private:
    bool m_open = false, m_all = false;
    uint16_t m_field = 0;
};

} // namespace game
