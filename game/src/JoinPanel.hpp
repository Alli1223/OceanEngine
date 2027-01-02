#pragma once

#include "BuildMode.hpp"
#include "ShipDesigns.hpp"
#include "Widgets.hpp"

#include <engine/multiplayer/GameClient.hpp>
#include <engine/render/Camera.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace game {

// With whom to sail: on somebody else's ship, or with one's own. Whoever joins a game in which there are others is asked
// (Snapshot::asked); later it is in the menu, to see who is on which ship and to change.
class JoinPanel {
public:
    void follow(const ocean::GameClient* client); // opens when the server asks, and closes when it has its answer
    void open() { m_open = m_fresh = true; }
    void close() { m_open = false; }
    bool isOpen() const { return m_open; }
    bool asked() const { return m_open && m_asked; } // they have to choose
    void step(int by); // to the next or the one before, with the keys
    void take() { m_take = true; }
    struct Wish {
        LandOrder order;
        const ocean::ShipDesign* design = nullptr; // instead: one of their own to be brought
    };
    std::optional<Wish> draw(Ui& ui, const ocean::GameClient& client);
    // The ship that is chosen, seen from out at sea, in what the panel leaves free; or the town
    void look(ocean::FlyCamera& camera, ocean::GameClient& client, glm::vec2 screen, float dt);

private:
    enum class Kind : uint8_t { Ship, Design, Stock, Home };
    struct Choice {
        Kind kind;
        uint16_t which; // BoatState::id, into m_designs, the type
        bool operator==(const Choice&) const = default;
    };
    std::vector<Choice> choices(const ocean::GameClient& client) const;
    bool m_open = false, m_asked = false, m_take = false, m_fresh = false;
    int m_step = 0;
    float m_waiting = 0.0f; // seconds until they may ask again
    std::optional<Choice> m_chosen;
    std::vector<SavedDesign> m_designs;
    std::string m_note;
    bool m_sent = false; // a design
    glm::vec3 m_middle{0.0f};
    float m_size = 0.0f;
    std::optional<Choice> m_seen;
};

} // namespace game
