#include "engine/combat/Shots.hpp"

#include "engine/multiplayer/Protocol.hpp"
#include "engine/physics/SeaSurface.hpp"
#include "engine/world/WorldColliders.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace ocean {

namespace {
constexpr float kGravity = 9.81f;
constexpr float kStride = 0.25f; // metres between two looks

bool inside(const Solid& s, glm::vec3 p) {
    const glm::vec2 q = glm::abs(s.toLocal({p.x, p.z}));
    return q.x < s.half.x && q.y < s.half.z && p.y < s.top() && p.y > s.bottom();
}
// Her hull, or her masts, cabins and what stands on deck
bool hits(const BoatState& boat, glm::vec3 local) {
    const HullShape& hull = boat.spec().hull;
    if (local.z > hull.zMin() && local.z < hull.zMax() && std::abs(local.x) < hull.halfWidth(local.z, local.y)) return true;
    return std::ranges::any_of(boat.solids(), [&](const Solid& s) { return inside(s, local); });
}
} // namespace

const ShotType& shotType(ShotKind kind) {
    static const std::array<ShotType, static_cast<size_t>(ShotKind::Count)> kTypes{{
        {.name = "round shot", .speed = 70.0f, .hole = 2, .kick = 0.03f, .mesh = PropKind::RoundShot, .smoke = 1.0f, .flash = 1.0f, .splash = 1.0f, .chips = 1.0f, .report = Sound::CannonFire},
    }};
    return kTypes[std::min(static_cast<size_t>(kind), kTypes.size() - 1)];
}

glm::vec3 Shot::at(float t) const { return from + velocity * t - glm::vec3(0.0f, 0.5f * kGravity * shotType(kind).drop * t * t, 0.0f); }
glm::vec3 Shot::velocityAt(float t) const { return velocity - glm::vec3(0.0f, kGravity * shotType(kind).drop * t, 0.0f); }

void Shots::fire(Shot shot) {
    if (m_shots.size() >= kMaxShots) { // forget the one that ended first, or the oldest
        const auto over = std::ranges::find_if(m_shots, [](const Shot& s) { return s.end != ShotEnd::Flying; });
        m_shots.erase(over != m_shots.end() ? over : m_shots.begin());
    }
    shot.id = m_next++;
    m_shots.push_back(shot);
}

std::vector<Strike> Shots::step(double time, std::span<BoatState> boats, SimulationWorld& sim) {
    std::vector<Strike> strikes;
    const double before = std::exchange(m_time, time);
    std::vector<Solid> solids;
    for (Shot& shot : m_shots) {
        if (shot.end != ShotEnd::Flying) continue;
        const float t0 = std::max(static_cast<float>(before - shot.fired), 0.0f), t1 = static_cast<float>(time - shot.fired);
        const float length = glm::length(shot.at(t1) - shot.at(t0));
        const int looks = std::clamp(static_cast<int>(std::ceil(length / kStride)), 1, 64);
        const glm::vec3 middle = shot.at(0.5f * (t0 + t1));
        sim.prefetch(middle);
        solids.clear();
        sim.colliders->gather({middle.x, middle.z}, 0.5f * length + 0.1f, solids);
        for (int i = 1; i <= looks && shot.end == ShotEnd::Flying; ++i) {
            const float t = glm::mix(t0, t1, static_cast<float>(i) / static_cast<float>(looks));
            const glm::vec3 p = shot.at(t);
            auto stop = [&](ShotEnd how) { shot.end = how, shot.flight = t; };
            for (BoatState& boat : boats) {
                if (boat.id == shot.boat || glm::length(boat.position - p) > boatModel(boat.type).halfLength + 12.0f) continue;
                const glm::vec3 local = boat.toLocal(p);
                if (!hits(boat, local)) continue;
                stop(ShotEnd::Ship);
                shot.struck = boat.id;
                strikes.push_back({shot, &boat, local, glm::conjugate(boat.rotation) * shot.velocityAt(t)});
                break;
            }
            if (shot.end != ShotEnd::Flying) break;
            if (std::ranges::any_of(solids, [&](const Solid& s) { return inside(s, p); })) stop(ShotEnd::Ground);
            else if (sim.world->height({p.x, p.z}) > p.y) stop(ShotEnd::Ground);
            else if (p.y < 12.0f && sim.sea->height({p.x, p.z}) > p.y) stop(ShotEnd::Water);
            else if (t > kLongestFlight) stop(ShotEnd::Spent);
            if (shot.end != ShotEnd::Flying) strikes.push_back({.shot = shot});
        }
    }
    std::erase_if(m_shots, [&](const Shot& s) { return s.end != ShotEnd::Flying && time > s.fired + static_cast<double>(s.flight + kShotTrace); });
    return strikes;
}

} // namespace ocean
