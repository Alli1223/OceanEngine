#pragma once

#include "Widgets.hpp"

#include <engine/homestead/Recipe.hpp>
#include <engine/multiplayer/GameClient.hpp>

#include <string>
#include <cstdint>
#include <optional>

namespace game {

struct LandOrder;

// At a stove, a millstone, an anvil, a loom or a saw bench on an island of one's own: what to make there.
class CraftPanel {
public:
    void open(uint16_t piece, ocean::Bench bench) { m_open = true, m_piece = piece, m_bench = bench; }
    void openAt(const ocean::GameClient& client, uint8_t use, glm::vec3 stand); // the one they look at
    void close() { m_open = false; }
    bool isOpen() const { return m_open; }
    std::optional<LandOrder> draw(Ui& ui, const ocean::GameClient& client);

private:
    bool m_open = false;
    uint16_t m_piece = 0;
    ocean::Bench m_bench = ocean::Bench::Stove;
    std::string m_search; // in its lists
};

} // namespace game
