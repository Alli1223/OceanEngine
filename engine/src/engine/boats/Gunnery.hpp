#pragma once

#include "engine/boats/Boat.hpp"
#include "engine/combat/Shots.hpp"
#include "engine/player/Player.hpp"

#include <optional>

// The cannons aboard (BoatType::guns). One person serves a gun: they hold the button to sponge it
// out, load it and run it out, train it with the movement keys, and fire it with a click.
// The server runs this; clients see BoatState::guns and the shots.
namespace ocean {

inline constexpr float kLoadSeconds = 7.0f;
inline constexpr float kBarrelLength = 1.12f; // from the trunnions to the muzzle

struct GunWork {
    bool held = false; // the button, during the last step
};
// What one person's hands do at a gun; the shot if it goes off. `fired` and `shooter` are for the caller.
std::optional<Shot> workGun(GunWork& work, const PlayerState& player, const PlayerInput& input, BoatState* boat, float dt);

// How far it stands back from the port.
float gunRecoil(float load);
const char* loadingStep(float load);

struct GunAim {
    glm::vec3 muzzle{0.0f}, direction{0.0f, 0.0f, 1.0f}; // world
};
GunAim gunAim(const BoatState& boat, size_t gun);
// Metres to where it would hit the water, the way she lies now.
float gunRange(const BoatState& boat, size_t gun);
// What a strike does to the hull: a size for springLeak(), or 0.
int holeFrom(const Strike& strike);

} // namespace ocean
