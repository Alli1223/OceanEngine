#include "engine/boats/Gunnery.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

namespace {
constexpr float kRecoil = 0.75f, kRecoilRoll = 0.012f; // metres; rad/s of roll one gun gives her
constexpr float kNearWaterline = 1.2f;                 // hits below this are the bad ones
} // namespace

float gunRecoil(float load) { return kRecoil * (1.0f - glm::smoothstep(0.82f, 1.0f, load)); }

const char* loadingStep(float load) { return load < 0.2f ? "Sponging out" : load < 0.4f ? "Powder" : load < 0.55f ? "Shot" : load < 0.8f ? "Ramming home" : load < 1.0f ? "Running out" : "Ready"; }

GunAim gunAim(const BoatState& boat, size_t gun) {
    const GunSpec& spec = boat.spec().guns[gun];
    const GunState& state = boat.guns[gun];
    const float level = std::cos(state.elevation);
    const glm::vec3 local{spec.side * std::cos(state.traverse) * level, std::sin(state.elevation), std::sin(state.traverse) * level};
    return {boat.toWorld(spec.trunnion + kBarrelLength * local), boat.rotation * local};
}

float gunRange(const BoatState& boat, size_t gun) {
    const GunAim aim = gunAim(boat, gun);
    const float speed = shotType(ShotKind::RoundShot).speed, up = speed * aim.direction.y;
    const float seconds = (up + std::sqrt(up * up + 2.0f * 9.81f * std::max(aim.muzzle.y, 0.0f))) / 9.81f;
    return seconds * speed * glm::length(glm::vec2(aim.direction.x, aim.direction.z));
}

std::optional<Shot> workGun(GunWork& work, const PlayerState& p, const PlayerInput& in, BoatState* boat, float dt) {
    const bool act = (in.buttons & buttons::Act) != 0, pressed = act && !work.held;
    work.held = act;
    if (!act || !boat || p.station < 0 || boat->water >= 1.0f) return std::nullopt;
    const StationSpec& station = boat->spec().stations[static_cast<size_t>(p.station)];
    if (station.kind != StationKind::Cannon) return std::nullopt;
    GunState& gun = boat->guns[station.index];
    if (gun.load < 1.0f) {
        gun.load = std::min(gun.load + dt / kLoadSeconds, 1.0f);
        return std::nullopt;
    }
    if (!pressed) return std::nullopt; // they still hold it from loading
    gun.load = 0.0f;
    const GunAim aim = gunAim(*boat, station.index);
    boat->spin += boat->rotation * glm::vec3(0.0f, 0.0f, boat->spec().guns[station.index].side * kRecoilRoll);
    return Shot{.kind = ShotKind::RoundShot, .boat = boat->id, .from = aim.muzzle, .velocity = shotType(ShotKind::RoundShot).speed * aim.direction + boat->velocityAt(aim.muzzle)};
}

int holeFrom(const Strike& strike) {
    if (!strike.boat || strike.local.y > strike.boat->spec().hull.at(strike.local.z).rim) return 0; // through the rigging
    const int hole = shotType(strike.shot.kind).hole;
    if (hole == 0) return 0;
    const bool iron = strike.boat->spec().toughness >= 2.0f; // much of it bounces off
    return std::max(hole - (strike.local.y > kNearWaterline ? 1 : 0) - (iron ? 1 : 0), iron ? 0 : 1);
}

} // namespace ocean
