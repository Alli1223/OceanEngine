#pragma once

#include "Widgets.hpp"

#include <engine/multiplayer/GameClient.hpp>
#include <engine/platform/Input.hpp>
#include <engine/render/Camera.hpp>
#include <engine/world/WorldGenerator.hpp>

namespace game {

enum class ViewMode { FirstPerson, ThirdPerson };

// Keyboard and mouse -> what the player does.
ocean::PlayerControls readControls(const ocean::Input& input, bool captured, float sensitivity);
// Puts the camera behind the player's eyes, or behind their back.
// How far one can go from a point in the open before something is in the way
float roomBeyond(const ocean::GameClient& client, glm::vec3 from, glm::vec3 direction, float wanted, bool pastFurniture = false);
// Somebody sits down, lies down, or gets up again: the view swings round to show them, to where there is room for it.
class UseView {
public:
    // Changes what they look at, and from where
    void update(const ocean::GameClient& client, ViewMode& mode, ocean::PlayerControls& controls, float dt);
    void switched(ViewMode mode) { if (m_use) m_liked = mode, m_left = kTurn; } // with the key

private:
    static constexpr float kTurn = 0.7f;
    uint8_t m_use = 0;
    int8_t m_station = -1;
    float m_left = 0.0f, m_yaw = 0.0f; // seconds the view still turns by itself; where they face
    bool m_performs = false;
    ViewMode m_inside = ViewMode::FirstPerson;
    ViewMode m_before = ViewMode::FirstPerson, m_liked = ViewMode::ThirdPerson;
};
struct Following { // kept between frames
    glm::vec3 eyes{0.0f, 1.6f, 0.0f}; // over their feet, following how they sit or lie
    float aside = 0.0f, nearer = 0.0f; // from outside: over the right shoulder with a weapon in hand, closer while aiming, 0..1
};
void followPlayer(ocean::FlyCamera& camera, const ocean::GameClient& client, const ocean::WorldGenerator& world, ViewMode mode, Following& following, float dt);
// Are they at her helm, with somebody aboard who sees to the sails when told to?
bool crewMinds(const ocean::GameClient& client);
// Prompts, station help and name tags, drawn over the scene.
void drawHud(Ui& ui, const ocean::GameClient& client, const ocean::FlyCamera& camera, bool captured, bool panelOpen);
// The same while flying about in no-clip.
void drawFlightHud(Ui& ui, const ocean::FlyCamera& camera, bool captured);

} // namespace game
