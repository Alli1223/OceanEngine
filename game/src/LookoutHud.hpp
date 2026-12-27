#pragma once

#include "Widgets.hpp"

#include <engine/items/Lookout.hpp>
#include <engine/multiplayer/GameClient.hpp>
#include <engine/render/Camera.hpp>
#include <engine/world/WorldStreamer.hpp>

#include <optional>
#include <string>
#include <vector>

namespace game {

// The glass at one's own eye: how far it is up, and how much it magnifies.
class Spyglass {
public:
    void update(bool wanted, float scroll, float dt);
    void putAway() { m_raised = 0.0f; }
    bool atEye() const { return m_raised > 0.5f; }
    float raised() const { return m_raised; }
    float magnification() const { return 1.0f + (m_power - 1.0f) * m_raised * m_raised * (3.0f - 2.0f * m_raised); }
    float fovY(float ordinary) const;

    // What the world should be loaded for. It stays that way for a moment, in case they look again.
    ocean::WorldFocus focus(const ocean::FlyCamera& camera, float aspect, bool aloft, float dt);

private:
    float m_raised = 0.0f, m_power = 5.0f, m_reach = 1.0f, m_since = 1e9f;
    ocean::WorldFocus m_last;
};

const char* sightCall(ocean::SightKind kind);
// "off the port bow": angle clockwise from the bow, radians.
const char* relativeBearing(float angle);
// "Alli: "Land ho!" ..." for everybody on board.
std::string sightMessage(const ocean::GameClient& client, const ocean::Sighting& sighting, const std::string& who);
// A ship of the islanders: what she is, what she is doing, and what she carries.
std::vector<std::string> traderReport(const ocean::GameClient& client, const ocean::BoatState& boat);

// Marks what has been called out, and shows what the spyglass is pointed at.
class LookoutHud {
public:
    void draw(Ui& ui, const ocean::GameClient& client, const ocean::FlyCamera& camera, const Spyglass& glass);

private:
    void drawGlass(Ui& ui, const ocean::GameClient& client, const ocean::FlyCamera& camera, float raised);
    void drawSightings(Ui& ui, const ocean::GameClient& client, const ocean::FlyCamera& camera);
};

} // namespace game
