#pragma once

#include "ShipDesigns.hpp"
#include "Widgets.hpp"

#include <engine/multiplayer/GameClient.hpp>
#include <engine/render/Camera.hpp>
#include <engine/world/WorldGenerator.hpp>

#include <cstdint>
#include <optional>

namespace game {

// Where the first player of a new world picks the ship. The one they look at lies at the pier
// already, for everybody to see: the server swaps her (GameServer, SessionConfig::chooseShip).
class ShipPanel {
public:
    void follow(const ocean::GameClient* client); // open for as long as the server waits for our choice
    bool isOpen() const { return m_open; }
    void step(int by); // to the next or the one before, with the keys
    void take() { m_taken = true; }
    // Draws it. What to tell the server, if there is something new.
    struct Wish {
        uint16_t type;
        bool final;
        const ocean::ShipDesign* design; // one of their own, once they have taken her
    };
    std::optional<Wish> draw(Ui& ui, uint16_t there); // there: the type that lies at the pier now
    // From out at sea, with her and the town behind her in what the panel leaves free
    void look(ocean::FlyCamera& camera, const ocean::BoatState& ship, const ocean::Island& home, glm::vec2 screen, float dt);

private:
    bool m_open = false, m_taken = false;
    uint16_t m_type = 0;  // or, after all of those, a design
    std::vector<SavedDesign> m_designs;
    float m_size = 0.0f; // of the ship, following slowly
};

} // namespace game
