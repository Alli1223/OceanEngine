#pragma once

#include "Widgets.hpp"

#include <engine/multiplayer/GameClient.hpp>
#include <engine/render/Camera.hpp>

#include <string>
#include <vector>

namespace game {

// What the eyes do with a weapon: closer while they aim, and thrown up when it goes off.
class WeaponSight {
public:
    void update(const ocean::PlayerState* self, float dt); // nullptr: nobody is playing
    float fovY(float usual) const { return usual * m_zoom; }
    float slower() const { return m_zoom; } // the mouse
    void shake(ocean::FlyCamera& camera) const;

private:
    float m_zoom = 1.0f, m_up = 0.0f, m_side = 0.0f, m_rising = 0.0f, m_turning = 0.0f;
    int m_salvo = -1;
};

// The sights, how far the loading is, what is left to fire, and the keys.
void drawWeaponHud(Ui& ui, const ocean::GameClient& client, const ocean::FlyCamera& camera);
void weaponPrompts(const ocean::GameClient& client, std::vector<std::string>& lines);

} // namespace game
