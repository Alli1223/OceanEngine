#include "engine/boats/RopeView.hpp"

#include "engine/boats/Tender.hpp"
#include "engine/physics/SeaSurface.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

namespace {
constexpr float kThrowTime = 0.7f, kHaulSpeed = 7.0f; // s, m/s
constexpr int kSteps = 4, kIterations = 20;
} // namespace

void RopeView::update(std::span<const BoatState> boats, float dt, glm::vec2 wind, const SeaSurface* sea) {
    dt = std::min(dt, 0.05f);
    for (auto& [key, rope] : m_ropes) rope.seen = false;
    for (const BoatState& boat : boats) {
        for (size_t i = 0; i < boat.spec().cleats.size(); ++i) {
            const glm::vec3 onRail = boat.spec().cleats[i];
            follow({boat.id, i}, boat.lines[i].tied, boat.toWorld(onRail + glm::vec3(0.0f, 0.1f, 0.0f)), boat.toWorld(onRail + glm::vec3(onRail.x < 0.0f ? -0.2f : 0.2f, 0.08f, 0.0f)), boat.lines[i].post, boat.lines[i].length, dt, wind, sea);
        }
        if (!boat.spec().tender) continue;
        // From the ship, so that it lies over her rail
        const auto ship = std::ranges::find(boats, boat.tow.ship, &BoatState::id);
        if (boat.tow.ship == 0 || ship == boats.end() || boat.tow.point >= tiePoints(ship->type).size()) continue;
        const TiePoint& tie = tiePoints(ship->type)[boat.tow.point];
        const glm::vec3 out = tie.stern() ? glm::vec3(0.0f, 0.05f, -0.2f) : glm::vec3(tie.at.x < 0.0f ? -0.2f : 0.2f, 0.05f, 0.0f);
        follow({boat.id, kTow}, true, ship->toWorld(tie.at + glm::vec3(0.0f, 0.06f, 0.0f)), ship->toWorld(tie.at + out), boat.toWorld(boat.spec().ring), boat.tow.length, dt, wind, sea);
    }
    std::erase_if(m_ropes, [](const auto& r) { return !r.second.seen || (!r.second.tied && r.second.length < 0.3f); });
}

void RopeView::follow(std::pair<uint16_t, size_t> key, bool tied, glm::vec3 inboard, glm::vec3 cleat, glm::vec3 post, float length, float dt, glm::vec2 wind, const SeaSurface* sea) {
    auto it = m_ropes.find(key);
    if (it == m_ropes.end() && !tied) return;
    const bool fresh = it == m_ropes.end() || glm::length(it->second.from - cleat) > 5.0f || (tied && !it->second.tied);
    if (fresh && !tied) {
        m_ropes.erase(it); // she was moved: forget the loose end
        return;
    }
    Rope& rope = m_ropes[key];
    if (fresh) {
        rope = {};
        rope.at.fill(cleat);
        rope.before = rope.at;
        rope.from = cleat;
    }
    rope.seen = true;
    rope.cleat = inboard;
    rope.tied = tied;
    if (tied) rope.post = post, rope.length = length;
    else rope.length = std::max(rope.length - kHaulSpeed * dt, 0.0f);

    const glm::vec3 last = rope.from;
    const float h = dt / kSteps;
    std::array<float, kPoints> water;
    water.fill(-1e9f);
    if (sea)
        for (size_t k = 1; k < kPoints; ++k)
            if (rope.at[k].y < 2.0f) water[k] = sea->height({rope.at[k].x, rope.at[k].z});
    for (int step = 1; h > 0.0f && step <= kSteps; ++step) {
        rope.from = glm::mix(last, cleat, static_cast<float>(step) / kSteps);
        if (rope.tied) rope.thrown = std::min(rope.thrown + h / kThrowTime, 1.0f);
        const float reach = glm::length(rope.post - rope.from);
        const glm::vec3 end = glm::mix(rope.from, rope.post, rope.thrown) + glm::vec3(0.0f, 0.22f * reach * 4.0f * rope.thrown * (1.0f - rope.thrown), 0.0f);
        for (size_t k = 1; k < kPoints; ++k) {
            glm::vec3& p = rope.at[k];
            const bool wet = p.y < water[k];
            const glm::vec3 moved = (p - rope.before[k]) * std::exp(-(wet ? 5.0f : 0.9f) * h);
            rope.before[k] = p;
            const glm::vec3 pull{0.5f * wind.x, wet ? std::min(12.0f * (water[k] - p.y), 6.0f) : -9.81f, 0.5f * wind.y}; // rope floats
            p += moved + pull * (h * h);
        }
        // While it flies the rope runs out behind the hand's end.
        const float out = rope.tied ? glm::mix(1.15f * glm::length(end - rope.from), std::max(rope.length, reach), rope.thrown * rope.thrown) : rope.length;
        const float link = out / (kPoints - 1);
        for (int n = 0; n < kIterations; ++n) {
            rope.at.front() = rope.from;
            if (rope.tied) rope.at.back() = end;
            for (size_t k = 0; k + 2 < kPoints; ++k) { // thick rope doesn't fold
                const glm::vec3 d = rope.at[k + 2] - rope.at[k];
                const float l = glm::length(d), least = 1.75f * link;
                if (l >= least || l < 1e-5f) continue;
                const glm::vec3 fix = d * (0.25f * (least - l) / l);
                rope.at[k] -= fix;
                rope.at[k + 2] += fix;
            }
            rope.at.front() = rope.from;
            if (rope.tied) rope.at.back() = end;
            for (size_t k = 0; k + 1 < kPoints; ++k) {
                const glm::vec3 d = rope.at[k + 1] - rope.at[k];
                const float l = glm::length(d);
                if (l <= link || l < 1e-5f) continue; // rope pulls, it never pushes
                const float a = k == 0 ? 0.0f : 1.0f, b = rope.tied && k + 2 == kPoints ? 0.0f : 1.0f;
                if (a + b <= 0.0f) continue;
                const glm::vec3 fix = d * ((l - link) / l / (a + b));
                rope.at[k] += fix * a;
                rope.at[k + 1] -= fix * b;
            }
        }
        rope.at.front() = rope.from;
        if (rope.tied) rope.at.back() = end;
    }
}

} // namespace ocean
