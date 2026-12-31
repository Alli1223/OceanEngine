#include "engine/world/SeaLifeView.hpp"

#include "engine/core/Hash.hpp"
#include "engine/physics/SeaSurface.hpp"
#include "engine/world/Scatter.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

namespace {
constexpr float kFar = 900.0f; // metres

PropKind meshOf(SeaCreature kind) { return kind == SeaCreature::Humpback ? PropKind::Humpback : kind == SeaCreature::Orca ? PropKind::Orca : PropKind::Dolphin; }

// How near the side of a ship is
float besideShip(glm::vec3 p, std::span<const BoatState> boats) {
    float near = 1e9f;
    for (const BoatState& b : boats) {
        const HullShape& hull = b.spec().hull;
        const glm::vec3 local = glm::conjugate(b.rotation) * (p - b.position);
        const float z = std::max({hull.zMin() - local.z, local.z - hull.zMax(), 0.0f}), x = std::max(std::abs(local.x) - hull.at(std::clamp(local.z, hull.zMin(), hull.zMax())).halfBeam, 0.0f);
        near = std::min(near, std::hypot(x, z));
    }
    return near;
}
} // namespace

void SeaLifeView::clear() {
    for (auto& list : m_instances) list.clear();
    m_splashes.clear(), m_spouts.clear(), m_heard.clear(), m_singers.clear();
}

void SeaLifeView::add(PropKind kind, glm::vec3 position, glm::vec3 forward, float roll, float scale, glm::vec4 params) {
    const float yaw = std::atan2(forward.x, forward.z), pitch = -std::asin(std::clamp(forward.y, -1.0f, 1.0f));
    const glm::vec4 tilt{std::sin(0.5f * pitch), 0.0f, 0.0f, std::cos(0.5f * pitch)}, turn{0.0f, 0.0f, std::sin(0.5f * roll), std::cos(0.5f * roll)};
    m_instances[static_cast<size_t>(kind)].push_back({glm::vec4(position, scale), multiplyQuaternions(yawQuaternion(yaw), multiplyQuaternions(tilt, turn)), params});
}

void SeaLifeView::show(SeaCreature kind, SwimPose pose, uint32_t seed, std::span<const BoatState> boats, const SeaSurface* sea, double time, float dt) {
    const float length = creatureLength(kind), size = length / 13.0f, water = sea ? sea->height({pose.position.x, pose.position.z}) : 0.0f;
    const bool small = kind == SeaCreature::Dolphin;
    // A whale never comes up beneath a ship: it stays down until she has passed
    const float wary = small ? 0.0f : 1.0f - glm::smoothstep(0.55f * length, 0.55f * length + 14.0f, besideShip(pose.position, boats));
    pose.position.y = glm::mix(pose.position.y, std::min(pose.position.y, -11.0f), wary) + water;
    add(meshOf(kind), pose.position, pose.forward, pose.roll, small ? 0.92f + 0.16f * static_cast<float>(seed % 100u) * 0.01f : 1.0f, {static_cast<float>(seed % 97u) / 97.0f, creatureBeat(kind), pose.arch, pose.stroke});
    if (wary > 0.4f) return;

    if (pose.blow >= 0.0f && pose.blow < 3.6f) {
        const glm::vec3 flat = glm::normalize(glm::vec3(pose.forward.x, 0.0f, pose.forward.z));
        const float speed = kind == SeaCreature::Humpback ? 2.6f : kind == SeaCreature::Orca ? 4.0f : 5.5f;
        const glm::vec3 hole = pose.position + flat * (0.27f * length - speed * pose.blow); // it hangs where it was breathed out
        m_spouts.push_back({hole.x, hole.z, pose.blow, small ? 0.16f : kind == SeaCreature::Orca ? 0.62f : 1.0f});
        if (pose.blow < dt) m_heard.push_back({Deed::Blow, {hole.x, water, hole.z}, size});
    }
    if (pose.splash >= 0.0f && pose.splash < (small ? 1.2f : 3.2f)) {
        m_spouts.push_back({pose.position.x, pose.position.z, pose.splash, small ? -0.05f : -size});
        if (!small) m_spouts.push_back({pose.position.x + 0.17f * length * pose.forward.x, pose.position.z + 0.17f * length * pose.forward.z, pose.splash - 0.12f, -0.8f * size}); // its fall stays where it began, near enough
        if (pose.splash < dt) {
            m_heard.push_back({small ? Deed::Leap : Deed::Breach, {pose.position.x, water, pose.position.z}, size});
            if (!small) m_splashes.push_back({{pose.position.x, pose.position.z}, time, 1.6f * size});
        }
    }
}

// Whether there are any goes by the clock, so that the whole crew sees them; they come and go smoothly.
void SeaLifeView::escort(const WorldGenerator& world, const BoatState& boat, const SeaSurface* sea, double time, float dt, float night) {
    constexpr double kWindow = 160.0;
    const auto window = static_cast<uint32_t>(static_cast<int64_t>(std::floor(time / kWindow)));
    const auto into = static_cast<float>(time - std::floor(time / kWindow) * kWindow);
    const uint32_t seed = hashCombine(hashCombine(world.params().seed, 0xd01f1u + boat.id), window);
    const float speed = glm::length(glm::vec2(boat.velocity.x, boat.velocity.z));
    const bool wanted = seed % 100u < 45u && into > 8.0f && into < 125.0f && speed > 3.0f && night < 0.5f && world.height({boat.position.x, boat.position.z}) < -9.0f;
    float& there = m_company[boat.id];
    there = std::clamp(there + (wanted ? dt : -dt) / 11.0f, 0.0f, 1.0f);
    if (there <= 0.0f) return;
    const HullShape& hull = boat.spec().hull;
    const float heading = boat.heading(), near = there * there * (3.0f - 2.0f * there);
    const glm::vec3 ahead{std::sin(heading), 0.0f, std::cos(heading)}, right{std::cos(heading), 0.0f, -std::sin(heading)};
    const int members = 3 + static_cast<int>(seed / 100u % 4u);
    for (int i = 0; i < members; ++i) {
        const uint32_t own = hashCombine(seed, static_cast<uint32_t>(i));
        const float side = i % 2 ? 1.0f : -1.0f, wave = static_cast<float>(std::fmod(time * 0.35 + static_cast<double>(own % 628u) * 0.01, 6.283185307));
        const float z = hull.zMax() + 1.5f - 2.6f * static_cast<float>(i) + 1.6f * std::sin(wave) - 30.0f * (1.0f - near);
        const float beam = hull.at(std::clamp(z, hull.zMin(), hull.zMax())).halfBeam;
        const float x = side * (beam + 1.7f + 0.5f * static_cast<float>(own % 3u) + 0.6f * std::sin(1.7f * wave) + 55.0f * (1.0f - near));
        SwimPose pose = porpoise(own, time, std::max(speed, 4.0f));
        const float away = there < 1.0f ? (wanted ? -0.5f : 0.7f) * side * std::sin(3.14159f * near) : 0.0f; // comes in slantwise, leaves the same way
        const glm::vec3 way = glm::normalize(ahead + away * right);
        pose.forward = {way.x * pose.forward.z, pose.forward.y, way.z * pose.forward.z};
        const glm::vec3 at = boat.position + ahead * z + right * x;
        pose.position = {at.x, pose.position.y - 2.5f * (1.0f - glm::smoothstep(0.0f, 0.25f, there)), at.z};
        show(SeaCreature::Dolphin, pose, own, {}, sea, time, dt);
        if (i == 0) m_singers.push_back({SeaCreature::Dolphin, pose.position});
    }
}

void SeaLifeView::update(const WorldGenerator& world, const SeaSurface* sea, std::span<const BoatState> boats, glm::vec3 camera, double time, float dt, float night) {
    clear();
    const glm::vec2 here{camera.x, camera.z};
    m_pods.clear();
    podsNear(world, here, kFar, m_pods);
    for (const Pod& pod : m_pods) {
        if (glm::length(podPosition(pod, time) - here) > kFar) continue;
        for (int i = 0; i < pod.members; ++i) {
            const SwimPose pose = swim(pod, i, time);
            show(pod.kind, pose, hashCombine(pod.seed, static_cast<uint32_t>(i)), boats, sea, time, dt);
            if (i == 0) m_singers.push_back({pod.kind, pose.position});
        }
    }
    for (const BoatState& boat : boats)
        if (!boat.spec().tender && !boat.awash() && glm::length(glm::vec2(boat.position.x, boat.position.z) - here) < 350.0f) escort(world, boat, sea, time, dt, night);
    // There is room for a few: the nearest, and whales before dolphins
    const auto far = [&](const glm::vec4& s) { return glm::length(glm::vec2(s) - here) * (std::abs(s.w) < 0.3f ? 3.0f : 1.0f); };
    std::ranges::sort(m_spouts, {}, far);
}

} // namespace ocean
