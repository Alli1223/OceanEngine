#include "engine/combat/ShotView.hpp"

#include "engine/core/Hash.hpp"
#include "engine/physics/SeaSurface.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/quaternion.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

namespace {
constexpr glm::vec3 kZ{0, 0, 1};
constexpr float kSmokeSeconds = 5.5f, kFlashSeconds = 0.09f;
glm::quat towards(glm::vec3 d) {
    const float l = glm::length(d);
    return l > 1e-4f ? glm::rotation(kZ, d / l) : glm::quat(1, 0, 0, 0);
}
glm::vec3 anyWay(Rng& rng) { return {rng.range(-1.0f, 1.0f), rng.range(-1.0f, 1.0f), rng.range(-1.0f, 1.0f)}; }
glm::vec3 thrown(glm::vec3 from, glm::vec3 velocity, float age, float gravity = 9.0f) { return from + velocity * age - glm::vec3(0.0f, 0.5f * gravity * age * age, 0.0f); }
} // namespace

void ShotView::add(PropKind kind, glm::vec3 position, const glm::quat& q, float scale, float shade) {
    m_instances[static_cast<size_t>(kind)].push_back({glm::vec4(position, scale), {q.x, q.y, q.z, q.w}, {shade, 0.0f, 1.0f, 0.0f}});
}

void ShotView::update(std::span<const Shot> shots, double time, glm::vec2 wind, const SeaSurface* sea) {
    for (auto& list : m_instances) list.clear();
    m_lights.clear();
    m_splashes.clear();
    for (const Shot& shot : shots) {
        const ShotType& type = shotType(shot.kind);
        const auto age = static_cast<float>(time - shot.fired);
        if (age < 0.0f) continue; // not yet, as we see it
        const uint32_t seed = shot.id * 7919u;
        smoke(shot, type, shot.from, age, wind);
        if (shot.flying(time)) {
            add(type.mesh, shot.at(age), towards(shot.velocityAt(age)), 1.0f);
            continue;
        }
        const float since = age - shot.flight;
        const glm::vec3 at = shot.at(shot.flight), velocity = shot.velocityAt(shot.flight);
        if (shot.end == ShotEnd::Water && type.splash > 0.0f) {
            const double when = shot.fired + static_cast<double>(shot.flight);
            if (when > m_last && when > time - 0.5) m_splashes.push_back({{at.x, at.z}, when, type.splash});
            column({at.x, sea ? sea->height({at.x, at.z}) : 0.0f, at.z}, type.splash, seed, since);
        } else if ((shot.end == ShotEnd::Ship || shot.end == ShotEnd::Ground) && type.chips > 0.0f) {
            chips(at, -glm::normalize(velocity), type.chips, seed, since, sea && shot.end == ShotEnd::Ship ? -0.5f : at.y - 0.6f);
            if (since < 2.5f) { // dust, or the smoke of splintered oak
                Rng rng(seed + 5u);
                for (int i = 0; i < 6; ++i) {
                    const glm::vec3 way = -glm::normalize(velocity) + 0.8f * anyWay(rng);
                    const float grown = 1.0f - std::exp(-3.0f * since), life = since / rng.range(1.4f, 2.5f);
                    if (life < 1.0f) add(PropKind::GunSmoke, at + way * (1.4f * type.chips * grown) + glm::vec3(wind.x, 0.4f, wind.y) * since, glm::angleAxis(rng.range(0.0f, 6.0f), glm::normalize(anyWay(rng) + glm::vec3(0, 0.01f, 0))), type.chips * (0.35f + 0.9f * grown) * (1.0f - life * life), 0.2f);
                }
            }
        }
    }
    m_last = time;
}

void ShotView::smoke(const Shot& shot, const ShotType& type, glm::vec3 muzzle, float age, glm::vec2 wind) {
    const glm::vec3 way = glm::normalize(shot.velocity);
    if (type.flash > 0.0f && age < kFlashSeconds) {
        const float left = 1.0f - age / kFlashSeconds;
        add(PropKind::GunFlash, muzzle, towards(way) * glm::angleAxis(static_cast<float>(shot.id), kZ), type.flash * (1.0f + 1.1f * left));
        m_lights.push_back({.position = muzzle + way * (0.8f * type.flash), .radius = 16.0f * type.flash, .color = {1.0f, 0.62f, 0.28f}, .intensity = 14.0f * left * type.flash, .dayFactor = 0.8f});
    }
    if (type.smoke <= 0.0f || age > kSmokeSeconds) return;
    Rng rng(shot.id * 104729u + 3u);
    const float size = type.smoke;
    // Rolls out ahead of the muzzle, stops, hangs there and goes with the wind
    for (int i = 0; i < 22; ++i) {
        const float reach = rng.range(0.2f, 4.6f), life = rng.range(0.5f, 1.0f) * kSmokeSeconds, shade = rng.range(0.25f, 0.75f);
        const glm::vec3 spread = anyWay(rng) * (0.10f + 0.17f * reach), axis = glm::normalize(anyWay(rng) + glm::vec3(0, 0.01f, 0));
        const float big = rng.range(0.7f, 1.25f) * (0.75f + 0.16f * reach), turn = rng.range(0.0f, 6.3f), lift = rng.range(0.1f, 0.45f);
        if (age > life) continue;
        const float out = 1.0f - std::exp(-5.0f * age), grown = 0.30f + 0.70f * (1.0f - std::exp(-2.2f * age)), t = age / life, thin = 1.0f - glm::smoothstep(0.35f, 1.0f, t);
        add(PropKind::GunSmoke, muzzle + size * (way * (reach * out) + spread * out) + glm::vec3(wind.x * 1.7f, lift, wind.y * 1.7f) * (age * age / (age + 1.0f)), glm::angleAxis(turn + 0.25f * age, axis), size * big * grown * thin * std::min(age / 0.03f, 1.0f), shade);
    }
    for (int i = 0; i < 16; ++i) { // burning bits of wad
        const glm::vec3 v = (way * rng.range(5.0f, 19.0f) + anyWay(rng) * 3.0f) * std::sqrt(size);
        const float life = rng.range(0.25f, 0.9f);
        if (age < life) add(PropKind::Spark, thrown(muzzle, v * (1.0f - 0.35f * age), age), towards(v - glm::vec3(0, 9.0f * age, 0)), 1.2f * std::sqrt(size) * (1.0f - age / life));
    }
}

void ShotView::chips(glm::vec3 at, glm::vec3 out, float size, uint32_t seed, float age, float floor) {
    if (age > 2.5f) return;
    Rng rng(seed + 1u);
    for (int i = 0; i < 26; ++i) {
        const glm::vec3 v = (out * rng.range(1.5f, 7.5f) + anyWay(rng) * 3.2f + glm::vec3(0, 2.6f, 0)) * std::sqrt(size), axis = glm::normalize(anyWay(rng) + glm::vec3(0, 0.01f, 0));
        const float scale = rng.range(0.6f, 1.9f) * size, spin = rng.range(4.0f, 14.0f);
        const glm::vec3 p = thrown(at, v, age);
        if (p.y > floor) add(PropKind::Splinter, p, glm::angleAxis(spin * age, axis), scale, rng.range(0.0f, 0.99f));
    }
}

void ShotView::column(glm::vec3 at, float size, uint32_t seed, float age) {
    if (age > 2.4f) return;
    Rng rng(seed + 2u);
    for (int i = 0; i < 90; ++i) {
        const float a = rng.range(0.0f, 6.2832f), wide = rng.range(0.0f, 1.0f), high = rng.range(0.35f, 1.0f) * (1.15f - 0.7f * wide);
        const glm::vec3 v = std::sqrt(size) * glm::vec3(1.9f * wide * std::cos(a), 10.0f * high, 1.9f * wide * std::sin(a));
        const glm::vec3 p = thrown(at, v, age), now = v - glm::vec3(0, 9.0f * age, 0);
        if (p.y < at.y - 0.2f) continue;
        add(PropKind::WaterDrop, p, towards(now), (0.26f + 0.24f * rng.uniform()) * std::sqrt(size), 0.4f + 0.5f * rng.uniform());
    }
}

} // namespace ocean
