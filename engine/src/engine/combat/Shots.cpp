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
// Her hull, or her masts, cabins and what stands on deck. Those aboard are inside the hull: they hit its planks.
bool hits(const BoatState& boat, glm::vec3 local, bool fromOutside) {
    const HullShape& hull = boat.spec().hull;
    if (fromOutside && local.z > hull.zMin() && local.z < hull.zMax() && std::abs(local.x) < hull.halfWidth(local.z, local.y)) return true;
    return std::ranges::any_of(boat.solids(), [&](const Solid& s) { return inside(s, local); });
}
} // namespace

const ShotType& shotType(ShotKind kind) {
    using P = PropKind;
    static const std::array<ShotType, static_cast<size_t>(ShotKind::Count)> kTypes{{
        {.name = "round shot", .speed = 70.0f, .hole = 2, .kick = 0.03f, .clear = true, .mesh = P::RoundShot, .smoke = 1.0f, .flash = 1.0f, .splash = 1.0f, .chips = 1.0f, .report = Sound::CannonFire},
        {.name = "musket ball", .drop = 0.4f, .lasts = 4.0f, .girth = 0.36f, .trace = 5.0f, .mesh = P::MusketBall, .smoke = 0.34f, .flash = 0.42f, .ahead = 0.25f, .trail = 2.6f, .splash = 0.10f, .chips = 0.30f, .sparks = 0.35f, .report = Sound::MusketFire, .hit = Sound::BallHit, .land = Sound::BallHit, .loudness = 0.8f},
        {.name = "pellet", .drop = 0.6f, .lasts = 1.5f, .girth = 0.34f, .trace = 5.0f, .mesh = P::MusketBall, .smoke = 0.42f, .flash = 0.55f, .trail = 1.2f, .splash = 0.04f, .chips = 0.18f, .sparks = 0.2f, .report = Sound::BlunderbussFire, .hit = Sound::BallHit, .land = Sound::BallHit, .loudness = 0.4f},
        {.name = "arrow", .drop = 1.0f, .lasts = 9.0f, .girth = 0.36f, .sticks = true, .trace = 45.0f, .mesh = P::Arrow, .trail = 3.4f, .splash = 0.03f, .chips = 0.12f, .report = Sound::BowLoose, .hit = Sound::ArrowHit, .land = Sound::ArrowHit},
        {.name = "cut", .drop = 0.0f, .lasts = kCutSeconds, .girth = 0.75f, .trace = 1.2f, .mesh = P::Count, .chips = 0.12f, .sparks = 0.6f, .report = Sound::Count, .hit = Sound::BladeHit, .land = Sound::BladeHit, .loudness = 0.8f},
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

std::vector<Strike> Shots::step(double time, std::span<BoatState> boats, SimulationWorld& sim, std::span<const Mark> people) {
    std::vector<Strike> strikes;
    std::vector<Solid> solids;
    for (Shot& shot : m_shots) {
        if (shot.end != ShotEnd::Flying || time < shot.fired) continue;
        const ShotType& type = shotType(shot.kind);
        const float t0 = std::max(static_cast<float>(std::exchange(shot.looked, time) - shot.fired), 0.0f), t1 = static_cast<float>(time - shot.fired);
        const float length = glm::length(shot.at(t1) - shot.at(t0));
        const int looks = std::clamp(static_cast<int>(std::ceil(length / kStride)), 1, 400); // the first step may have some time to make up for
        const glm::vec3 middle = shot.at(0.5f * (t0 + t1));
        sim.prefetch(middle);
        solids.clear();
        sim.colliders->gather({middle.x, middle.z}, 0.5f * length + 0.1f, solids);
        for (int i = 1; i <= looks && shot.end == ShotEnd::Flying; ++i) {
            const float t = glm::mix(t0, t1, static_cast<float>(i) / static_cast<float>(looks));
            const glm::vec3 p = shot.at(t), way = shot.velocityAt(t);
            auto stop = [&](ShotEnd how) { shot.end = how, shot.flight = t, shot.lodged = p, shot.along = glm::normalize(way); };
            if (type.girth > 0.0f)
                for (const Mark& mark : people) {
                    const glm::vec3 d = p - mark.feet;
                    if (mark.player == shot.shooter || d.y < -0.1f || d.y > 1.9f || glm::length(glm::vec2(d.x, d.z)) > type.girth) continue;
                    stop(ShotEnd::Person);
                    shot.struck = mark.player;
                    break;
                }
            for (BoatState& boat : boats) {
                if (shot.end != ShotEnd::Flying || (type.clear && boat.id == shot.boat) || glm::length(boat.position - p) > boatModel(boat.type).halfLength + 12.0f) continue;
                const glm::vec3 local = boat.toLocal(p);
                if (!hits(boat, local, boat.id != shot.boat)) continue;
                stop(ShotEnd::Ship);
                shot.struck = boat.id;
                shot.lodged = local, shot.along = glm::conjugate(boat.rotation) * shot.along;
                strikes.push_back({shot, &boat, local, glm::conjugate(boat.rotation) * way});
            }
            if (shot.end == ShotEnd::Ship) break;
            if (shot.end != ShotEnd::Flying) {
                strikes.push_back({.shot = shot});
                break;
            }
            if (std::ranges::any_of(solids, [&](const Solid& s) { return inside(s, p); })) stop(ShotEnd::Ground);
            else if (sim.world->height({p.x, p.z}) > p.y) stop(ShotEnd::Ground);
            else if (p.y < 12.0f && sim.sea->height({p.x, p.z}) > p.y) stop(ShotEnd::Water);
            else if (t > type.lasts) stop(ShotEnd::Spent);
            if (shot.end != ShotEnd::Flying) strikes.push_back({.shot = shot});
        }
    }
    std::erase_if(m_shots, [&](const Shot& s) { return s.end != ShotEnd::Flying && time > s.over() + (s.end == ShotEnd::Spent && s.kind == ShotKind::Cut ? 0.3 : static_cast<double>(shotType(s.kind).trace)); });
    return strikes;
}

} // namespace ocean
