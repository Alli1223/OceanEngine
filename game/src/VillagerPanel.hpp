#pragma once

#include "Widgets.hpp"

#include <engine/homestead/Settler.hpp>
#include <engine/multiplayer/GameClient.hpp>

#include <cstdint>
#include <optional>

namespace game {

struct LandOrder;

inline constexpr float kVillagerRow = 78.0f;
// Somebody who lives there: who they are, how they do, and what they do for a living. Also for the board beside the yard.
std::optional<LandOrder> villagerRow(Ui& ui, const ocean::GameClient& client, const ocean::Settler& s, Rect row);

// A word with one of the villagers: what they think, and another trade for them.
class VillagerPanel {
public:
    void open(uint8_t who) { m_open = true, m_who = who, m_sure = false; }
    void close() { m_open = false; }
    bool isOpen() const { return m_open; }
    std::optional<LandOrder> draw(Ui& ui, const ocean::GameClient& client);

private:
    bool m_open = false, m_sure = false;
    uint8_t m_who = 0;
};

} // namespace game
