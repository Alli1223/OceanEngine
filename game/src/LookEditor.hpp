#pragma once

#include "Widgets.hpp"

#include <engine/characters/Actor.hpp>
#include <engine/characters/Appearance.hpp>

#include <cstdint>
#include <string>

namespace ocean {
class CharacterRenderer;
class FlyCamera;
} // namespace ocean

namespace game {

// Where one chooses what to look like: before joining, and in front of a barber's mirror. The
// panel lists whatever there is in featureInfo(); the person stands next to it, turning as they
// are dragged. Knows nothing of where the look goes: see Menu and OceanGame.
class LookEditor {
public:
    enum class Result : uint8_t { Open, Done, Cancelled };

    void open(const ocean::Appearance& look);
    void close() { m_open = false; }
    bool isOpen() const { return m_open; }
    const ocean::Appearance& look() const { return m_look; }
    void showTab(ocean::LookTab tab) { m_tab = static_cast<size_t>(tab); }

    Result draw(Ui& ui, const char* title);

    // The person, and the camera in front of them. facing: from them to the camera; room: how far away it may go.
    struct Spot {
        glm::vec3 feet{0.0f};
        float facing = 0.0f, room = 6.0f;
    };
    void show(ocean::FlyCamera& camera, ocean::CharacterRenderer& out, const Spot& spot, glm::vec2 screen, float dt);

private:
    void row(Ui& ui, Rect& rows, ocean::Feature f);

    bool m_open = false;
    ocean::Appearance m_look, m_before;
    size_t m_tab = 0;
    float m_turn = 0.0f, m_close = 0.0f, m_wheel = 0.0f; // m_close: 0 = all of them, 1 = the face
    uint32_t m_draws = 0;                                // of random looks
    ocean::Actor m_actor;
    ocean::Dressed m_dressed;
};

} // namespace game
