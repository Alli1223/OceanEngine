#include "engine/world/Fauna.hpp"

#include "engine/core/Hash.hpp"
#include "engine/physics/SeaSurface.hpp"
#include "engine/world/DayNightCycle.hpp"
#include "engine/world/Scatter.hpp"
#include "engine/world/WorldGenerator.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

namespace {
constexpr float kTau = 6.28318530718f;

glm::vec4 orientation(glm::vec3 forward, float bank = 0.0f) {
    // Yaw, then pitch, then roll about the local forward axis (+Z): never upside down.
    forward = glm::normalize(forward);
    const float yaw = std::atan2(forward.x, forward.z), pitch = -std::asin(std::clamp(forward.y, -1.0f, 1.0f));
    const glm::vec4 tilt{std::sin(pitch * 0.5f), 0.0f, 0.0f, std::cos(pitch * 0.5f)};
    const glm::vec4 roll{0.0f, 0.0f, std::sin(bank * 0.5f), std::cos(bank * 0.5f)};
    return multiplyQuaternions(yawQuaternion(yaw), multiplyQuaternions(tilt, roll));
}

float angleDifference(float from, float to) { return std::remainder(to - from, kTau); }

} // namespace

Fauna::Fauna(std::shared_ptr<const WorldGenerator> world) : m_world(std::move(world)) {}

void Fauna::setWorld(std::shared_ptr<const WorldGenerator> world) {
    m_world = std::move(world);
    m_cache.clear();
}

size_t Fauna::count() const {
    size_t n = 0;
    for (const auto& list : m_instances) n += list.size();
    return n;
}

const std::vector<Fauna::Group>& Fauna::population(const Island& is) {
    const auto it = m_cache.find(is.id());
    if (it != m_cache.end()) return it->second;
    if (m_cache.size() > 32) m_cache.clear();

    std::vector<Group> groups;
    const IslandType& type = m_world->type(is);
    const float area = std::clamp(is.radius * is.radius / (150.0f * 150.0f), 0.35f, is.giant() ? 6.0f : 2.5f) * m_settings.density;
    for (uint32_t s = 0; s < type.wildlife.size(); ++s) {
        const WildlifeSpec& spec = type.wildlife[s];
        if (spec.needsPlants && is.cover == IslandCover::Barren) continue;
        Rng rng(hashCombine(is.seed, 0xfa0fa0u + static_cast<uint32_t>(spec.kind) * 131u));
        const int wanted = static_cast<int>(static_cast<float>(rng.rangeInt(spec.groups.min, spec.groups.max)) * area + 0.5f);
        const bool flies = spec.behaviour == Behaviour::Circle, wet = spec.height.max < 0.0f;
        const float reach = is.radius * (spec.behaviour == Behaviour::Leap ? 1.6f : wet ? 1.45f : 1.0f) + (spec.behaviour == Behaviour::Leap ? 60.0f : 0.0f);

        for (int attempt = 0, placed = 0; attempt < wanted * 30 && placed < wanted; ++attempt) {
            const float a = rng.uniform() * kTau;
            const glm::vec2 p = is.center + glm::vec2(std::cos(a), std::sin(a)) * (reach * std::sqrt(rng.uniform()));
            const float ground = m_world->height(is, p);
            if (ground < spec.height.min || ground > spec.height.max) continue;
            if (!wet && !rng.chance(habitatDensity(spec.habitat, m_world->forest(is, p), 1.0f))) continue;
            auto walkable = [&](glm::vec2 q) {
                const float h = m_world->height(is, q);
                return h > spec.height.min && h < spec.height.max && m_world->normal(is, q).y > 0.8f && m_world->lava(is, q) < -2.0f &&
                       !(is.village && is.townDistance(q) < 5.0f);
            };
            if (spec.behaviour == Behaviour::Walk && !walkable(p)) continue;

            Group g;
            g.species = s;
            g.seed = rng.next();
            g.members = static_cast<uint32_t>(rng.rangeInt(spec.groupSize.min, spec.groupSize.max));
            g.center = {p.x, ground, p.y};
            if (flies) // clear the highest ground on the way round
                for (int i = 0; i < 12; ++i) {
                    const float b = kTau * static_cast<float>(i) / 12.0f;
                    g.center.y = std::max(g.center.y, m_world->height(is, p + glm::vec2(std::cos(b), std::sin(b)) * spec.range));
                }
            if (spec.behaviour == Behaviour::Walk) {
                g.paths.resize(g.members);
                for (auto& path : g.paths) {
                    glm::vec2 at = p;
                    for (glm::vec2& point : path) {
                        for (int i = 0; i < 6; ++i) {
                            const float b = rng.uniform() * kTau;
                            const glm::vec2 q = p + glm::vec2(std::cos(b), std::sin(b)) * (spec.range * std::sqrt(rng.uniform()));
                            if (!walkable(q) || !walkable((q + at) * 0.5f)) continue;
                            at = q;
                            break;
                        }
                        point = at;
                    }
                }
            }
            groups.push_back(std::move(g));
            ++placed;
        }
    }
    return m_cache.emplace(is.id(), std::move(groups)).first->second;
}

std::optional<glm::vec3> Fauna::locate(const Island& island, const WildlifeSpec& species) {
    const IslandType& type = m_world->type(island);
    for (const Group& g : population(island))
        if (type.wildlife[g.species].name == species.name) return g.center;
    return std::nullopt;
}

void Fauna::addGroup(const Island& island, const WildlifeSpec& spec, const Group& g, float t, float activity, float seaLevel) {
    std::vector<PropInstance>& out = m_instances[static_cast<size_t>(spec.kind)];
    const auto members = static_cast<uint32_t>(std::ceil(static_cast<float>(g.members) * activity));
    for (uint32_t i = 0; i < members; ++i) {
        Rng r(hashCombine(g.seed, i));
        const float phase = r.range(0.0f, kTau), scale = r.range(spec.scale.min, spec.scale.max), random = r.uniform();
        PropInstance inst;
        glm::vec3 pos = g.center, forward{0, 0, 1};
        float bank = 0.0f;
        inst.params = {random, 0.0f, 0.0f, phase};

        switch (spec.behaviour) {
        case Behaviour::Circle: {
            // Everyone follows the flock's circle with their own offsets; wing beats alternate with glides.
            const float dir = (g.seed & 1u) ? 1.0f : -1.0f;
            const float radius = spec.range * r.range(0.75f, 1.25f), lag = r.range(0.0f, 1.4f);
            const float angle = (t * spec.speed / spec.range + static_cast<float>(g.seed % 1000u)) * dir - lag * dir;
            const float altitude = std::lerp(spec.altitude.min, spec.altitude.max, static_cast<float>((g.seed >> 8) & 255u) / 255.0f);
            const float bob = t * 0.6f + lag * 3.0f;
            const glm::vec2 drift{std::sin(t * 0.05f + static_cast<float>(g.seed % 97u)), std::cos(t * 0.04f + static_cast<float>(g.seed % 89u))};
            pos += glm::vec3(std::cos(angle) * radius + drift.x * spec.range * 0.3f, altitude + r.range(-1.5f, 1.5f) + std::sin(bob) * 0.8f,
                             std::sin(angle) * radius + drift.y * spec.range * 0.3f);
            pos.y = std::max(pos.y, spec.altitude.min);
            forward = {-std::sin(angle) * dir, std::cos(bob) * 0.12f, std::cos(angle) * dir};
            bank = -0.4f * dir;
            inst.params.y = std::sin(t * 0.7f + r.range(0.0f, kTau)) > -0.1f ? 0.9f : 0.05f;
            inst.params.w = t * spec.wingRate + phase;
            break;
        }
        case Behaviour::School:
        case Behaviour::Breathe: {
            const float dir = (g.seed & 1u) ? 1.0f : -1.0f;
            const float radius = spec.range * r.range(0.4f, 1.0f);
            const float angle = (t * spec.speed / radius * r.range(0.9f, 1.15f) + phase) * dir;
            const glm::vec2 wander{std::sin(t * 0.07f + static_cast<float>(g.seed % 61u)), std::cos(t * 0.05f + static_cast<float>(g.seed % 53u))};
            pos.x += wander.x * 3.0f + std::cos(angle) * radius;
            pos.z += wander.y * 3.0f + std::sin(angle) * radius;
            const float bed = m_world->height(island, {pos.x, pos.z});
            pos.y = std::min(bed + r.range(spec.altitude.min, spec.altitude.max) + std::sin(t * 0.8f + phase) * 0.15f, seaLevel - 0.6f);
            if (bed > seaLevel - 0.9f) continue; // swam into the shallows: out of sight for a while
            forward = {-std::sin(angle) * dir, 0.0f, std::cos(angle) * dir};
            if (spec.behaviour == Behaviour::Breathe) { // up in a slant, a few breaths with its back out of the water, and down again
                const float period = r.range(38.0f, 60.0f), rise = 7.0f, stay = 9.0f, c = std::fmod(t + phase * 9.0f, period);
                const float air = seaLevel + (m_sea ? m_sea->height({pos.x, pos.z}) : 0.0f) - 0.07f * scale;
                const float up = glm::smoothstep(0.0f, rise, c) * (1.0f - glm::smoothstep(rise + stay, 2.0f * rise + stay, c)), slope = (air - pos.y) / (spec.speed * rise);
                const float going = c < rise ? std::sin(0.5f * kTau * c / rise) : c > rise + stay && c < 2.0f * rise + stay ? -std::sin(0.5f * kTau * (c - rise - stay) / rise) : 0.0f;
                pos.y = std::lerp(pos.y, air, up);
                forward.y = std::clamp(slope * going, -0.7f, 0.7f);
            }
            if (spec.kind == PropKind::Manta) bank = -0.22f * dir;
            inst.params.y = spec.wingRate > 0.0f ? 0.5f : 0.01f + 0.98f * static_cast<float>(g.seed % 1000u) / 1000.0f; // strokes, or colour
            if (spec.wingRate > 0.0f) inst.params.w = t * spec.wingRate + phase;
            break;
        }
        case Behaviour::Hover: {
            const float a = r.range(0.0f, kTau), d = spec.range * std::sqrt(r.uniform());
            const float f1 = r.range(0.25f, 0.6f), f2 = r.range(0.25f, 0.6f);
            const glm::vec2 home{pos.x + std::cos(a) * d, pos.z + std::sin(a) * d};
            const float ground = i == 0 ? pos.y : m_world->height(island, home);
            if (ground < seaLevel + 0.3f) continue;
            pos = {home.x + std::sin(t * f1 + phase) * 1.5f,
                   ground + r.range(spec.altitude.min, spec.altitude.max) + 0.3f * std::sin(t * 0.7f * f2 + phase * 2.0f),
                   home.y + std::cos(t * f2 + phase * 1.3f) * 1.5f};
            forward = {std::cos(t * f1 + phase) * f1, 0.0f, -std::sin(t * f2 + phase * 1.3f) * f2 + 1e-3f};
            if (spec.wingRate > 0.0f) {
                pos.y += 0.08f * std::sin(t * 5.0f + phase);
                inst.params = {random, 1.0f, 0.01f + 0.98f * r.uniform(), t * spec.wingRate + phase};
            } else {
                inst.params.z = activity; // glow
            }
            break;
        }
        case Behaviour::Walk: {
            // Walk to the next waypoint, then stand and graze until the leg's time is up.
            const auto& path = g.paths[i];
            const float legTime = 2.0f * spec.range / spec.speed + 7.0f + 6.0f * random;
            const float clock = t / legTime + phase;
            const auto leg = static_cast<uint32_t>(clock);
            const glm::vec2 before = path[(leg + kWaypoints - 1) % kWaypoints], from = path[leg % kWaypoints], to = path[(leg + 1) % kWaypoints];
            const float elapsed = (clock - std::floor(clock)) * legTime, distance = glm::length(to - from);
            const float walked = std::min(elapsed * spec.speed, distance);
            const bool moving = walked < distance;
            const glm::vec2 xz = distance > 1e-3f ? from + (to - from) * (walked / distance) : from;
            const glm::vec2 lastDir = glm::length(from - before) > 1e-3f ? from - before : glm::vec2(std::cos(phase), std::sin(phase));
            const glm::vec2 dir = distance > 1e-3f ? to - from : lastDir;
            const float yaw0 = std::atan2(lastDir.x, lastDir.y);
            const float yaw = yaw0 + angleDifference(yaw0, std::atan2(dir.x, dir.y)) * glm::smoothstep(0.0f, 1.0f, elapsed) + (spec.sideways ? kTau * 0.25f : 0.0f);
            const float step = elapsed * (spec.wingRate > 0.0f ? spec.wingRate : 10.0f);
            pos = {xz.x, m_world->height(island, xz) + spec.lift * scale, xz.y};
            if (moving) pos.y += spec.bounce * std::abs(std::sin(step * 0.8f));
            inst.positionScale = glm::vec4(pos, scale);
            inst.rotation = yawQuaternion(yaw);
            inst.params.y = moving ? 0.55f : 0.0f; // stride
            inst.params.w = step;
            out.push_back(inst);
            continue;
        }
        case Behaviour::Leap: {
            const float dir = (g.seed & 1u) ? 1.0f : -1.0f;
            const float radius = spec.range + 3.0f * static_cast<float>(i % 3u);
            const float angle = (t * spec.speed / spec.range + static_cast<float>(g.seed % 1000u) - 0.09f * static_cast<float>(i)) * dir;
            const float period = 6.5f, u = (t + phase * 0.35f) / period, cycle = u - std::floor(u);
            constexpr float kAir = 0.3f;
            const float jump = cycle < kAir ? std::sin(kTau * 0.5f * cycle / kAir) : 0.0f;
            pos.x += std::cos(angle) * radius;
            pos.z += std::sin(angle) * radius;
            pos.y = seaLevel - 1.6f + 3.4f * jump;
            const float climb = cycle < kAir ? 3.4f * std::cos(kTau * 0.5f * cycle / kAir) * kTau * 0.5f / (kAir * period) / spec.speed : 0.0f;
            forward = {-std::sin(angle) * dir, climb, std::cos(angle) * dir};
            if (m_world->height(island, {pos.x, pos.z}) > seaLevel - 3.0f) continue;
            break;
        }
        }
        inst.positionScale = glm::vec4(pos, scale);
        inst.rotation = orientation(forward, bank);
        out.push_back(inst);
    }
}

void Fauna::update(glm::vec3 camera, double time, float /*dt*/, const SkyState& sky, float seaLevel, const SeaSurface* sea) {
    m_sea = sea;
    for (auto& list : m_instances) list.clear();
    if (!m_settings.enabled || !m_world) return;
    if (m_builtDensity != m_settings.density) {
        m_builtDensity = m_settings.density;
        m_cache.clear();
    }

    std::vector<Island> islands;
    const glm::vec2 cam{camera.x, camera.z};
    const glm::vec2 reach(m_settings.radius);
    m_world->islandsInBox(cam - reach, cam + reach, islands);
    auto distance = [&](const Island& i) { return glm::length(i.center - cam) - i.radius; };
    std::sort(islands.begin(), islands.end(), [&](const Island& a, const Island& b) { return distance(a) < distance(b); });
    if (islands.size() > static_cast<size_t>(m_settings.maxIslands)) islands.resize(static_cast<size_t>(m_settings.maxIslands));

    // Wrap time to keep float precision (the same clock as the shaders').
    const auto t = static_cast<float>(std::fmod(time, 3600.0));
    const float day = 1.0f - glm::smoothstep(0.35f, 0.75f, sky.nightFactor);
    const float night = glm::smoothstep(0.4f, 0.8f, sky.lampFactor);
    for (const Island& island : islands) {
        const IslandType& type = m_world->type(island);
        for (const Group& group : population(island)) {
            const WildlifeSpec& spec = type.wildlife[group.species];
            const float activity = spec.active == ActiveTime::Day ? day : spec.active == ActiveTime::Night ? night : 1.0f;
            if (activity < 0.05f || glm::length(glm::vec2(group.center.x, group.center.z) - cam) > spec.viewDistance + spec.range) continue;
            addGroup(island, spec, group, t, activity, seaLevel);
        }
    }
}

} // namespace ocean
