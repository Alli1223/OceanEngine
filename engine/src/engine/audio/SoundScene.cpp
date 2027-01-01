#include "engine/audio/SoundScene.hpp"

#include "engine/world/HouseType.hpp"
#include "engine/world/WorldColliders.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

Space spaceAt(glm::vec3 p, const SoundScene& scene) {
    for (const BoatState& boat : scene.boats) {
        if (glm::length(p - boat.position) > boatModel(boat.type).halfLength + 6.0f) continue;
        const glm::vec3 local = boat.toLocal(p);
        const auto& rooms = boat.spec().rooms;
        for (size_t i = 0; i < rooms.size(); ++i)
            if (const Room& r = rooms[i]; local.z > r.zMin && local.z < r.zMax && local.y > r.yMin && local.y < r.yMax && std::abs(local.x) < boat.spec().hull.at(local.z).halfBeam)
                return {static_cast<uint32_t>(boat.id) * 16u + static_cast<uint32_t>(i) + 1u, 0.84f};
    }
    Space space;
    scene.colliders.gatherRoofs({p.x, p.z}, 0.5f, [&](const HouseType& house, glm::vec3 origin, float yaw) {
        const Solid frame{origin, {}, yaw};
        const glm::vec2 q = frame.toLocal({p.x, p.z});
        const float y = p.y - origin.y;
        if (std::abs(q.x) > house.half.x || std::abs(q.y) > house.half.y || y < house.floor - 0.3f || y > roofHeight(house, q.x, q.y)) return;
        // By an open door more gets in
        float nearest = 10.0f;
        for (const HouseOpening& o : house.openings) {
            const bool ends = o.side == Side::Front || o.side == Side::Back;
            const float wall = (ends ? house.half.y : house.half.x) * (o.side == Side::Front || o.side == Side::Right ? 1.0f : -1.0f);
            const glm::vec2 at = ends ? glm::vec2(o.at, wall) : glm::vec2(wall, o.at);
            nearest = std::min(nearest, glm::length(q - at) + (o.door ? 0.0f : 1.5f) + 2.0f * std::abs(y - house.level(o.storey) - 1.4f) * (std::abs(y - house.level(o.storey) - 1.4f) > 1.8f ? 1.0f : 0.0f));
        }
        space = {hash2i(static_cast<int32_t>(origin.x * 4.0f), static_cast<int32_t>(origin.z * 4.0f), 77u) | 0x80000000u, std::lerp(0.45f, 0.82f, std::clamp(nearest / 3.5f, 0.0f, 1.0f))};
    });
    return space;
}

void Stage::begin(const SoundScene& scene) {
    m_scene = &scene;
    m_ahead = glm::normalize(scene.ear.forward);
    const glm::vec3 flat{m_ahead.z, 0.0f, -m_ahead.x}; // +X is to the left of +Z here
    m_right = glm::length(flat) > 1e-3f ? -glm::normalize(flat) : m_right;
    m_up = glm::cross(m_right, m_ahead);
    m_space = spaceAt(scene.ear.position, scene);
    const float target = m_space.id ? 1.0f : 0.0f;
    m_inside += (target - m_inside) * (1.0f - std::exp(-6.0f * scene.dt));
}

float Stage::distance(glm::vec3 p) const { return glm::length(p - m_scene->ear.position); }

void Stage::muffle(VoiceState& state, float walls) const {
    state.gain *= 1.0f - 0.86f * walls;
    state.cutoff = std::min(state.cutoff, 20000.0f * std::pow(0.028f, walls));
    if (m_scene->submerged) {
        state.gain *= 0.35f;
        state.cutoff = std::min(state.cutoff, 420.0f);
    }
}

bool Stage::place(const SoundDef& def, glm::vec3 world, Space space, float gain, float pitch, VoiceState& out) const {
    const glm::vec3 d = world - m_scene->ear.position;
    const float distance = glm::length(d);
    out.gain = gain * def.near / std::max(distance, def.near) * (1.0f - glm::smoothstep(0.55f * def.far, def.far, distance));
    out.pitch = pitch;
    out.position = {glm::dot(d, m_right), glm::dot(d, m_up), glm::dot(d, m_ahead)};
    // Air swallows the high notes first, and fog helps it.
    out.cutoff = std::max(20000.0f * std::exp(-distance / (240.0f - 130.0f * m_scene->weather.y)), 450.0f);
    // Far away the echoes are as loud as the sound itself.
    out.reverb = def.reverb * (0.7f + 0.8f * std::min(distance / def.far * 2.0f, 1.0f));
    if (space.id != m_space.id) muffle(out, 1.0f - (1.0f - (space.id ? space.walls : 0.0f)) * (1.0f - (m_space.id ? m_space.walls * m_inside : 0.0f)));
    else muffle(out, 0.0f);
    return distance < def.far;
}

int Stage::pick(Sound id) {
    const int n = soundDef(id).variants;
    int& last = m_last[static_cast<size_t>(id)];
    return last = n > 1 ? (last + m_rng.rangeInt(1, n - 1)) % n : 0; // never twice the same
}

void Stage::play(Sound id, glm::vec3 position, float gain, float pitch, uint16_t boat, float delay) {
    if (delay > 0.0f || !m_scene) { // between updates there is no listener to place it for
        m_later.push_back({delay, id, position, gain, pitch, boat});
        return;
    }
    const SoundDef& def = soundDef(id);
    const BoatState* on = boat ? findBoat(m_scene->boats, boat) : nullptr;
    const glm::vec3 world = on ? on->toWorld(position) : position;
    VoiceState state;
    if (distance(world) > def.far) return;
    const Space space = spaceAt(world, *m_scene);
    pitch *= m_rng.range(0.95f, 1.06f);
    if (!place(def, world, space, gain * m_rng.range(0.85f, 1.1f), pitch, state) || state.gain < 0.004f) return;
    ++m_plays[static_cast<size_t>(id)];
    if (const VoiceId voice = m_mixer.play(id, pick(id), state)) m_playing.push_back({voice, &def, position, gain, pitch, 12.0f / pitch, boat, space});
}

void Stage::ambience(Loop& loop, float gain, float pitch, float balance, bool indoors) {
    VoiceState state{.gain = gain, .pitch = pitch, .position = {balance, 0.0f, std::sqrt(std::max(1.0f - balance * balance, 0.0f))}, .cutoff = 20000.0f, .reverb = 0.0f};
    if (!indoors) muffle(state, m_space.id ? m_space.walls * m_inside : 0.0f);
    loop.quiet = gain > 0.004f ? 0.0f : loop.quiet + m_scene->dt;
    if (!loop.voice && gain > 0.006f) loop.voice = m_mixer.play(loop.id, 0, state);
    else if (loop.voice && loop.quiet > 1.5f) stop(loop);
    else m_mixer.set(loop.voice, state);
}

void Stage::source(Loop& loop, glm::vec3 position, float gain, float pitch) {
    const SoundDef& def = soundDef(loop.id);
    VoiceState state;
    const bool near = gain > 0.004f && distance(position) < def.far;
    if (!near && !loop.voice) return;
    place(def, position, spaceAt(position, *m_scene), gain, pitch, state);
    loop.quiet = near ? 0.0f : loop.quiet + m_scene->dt;
    if (!loop.voice) state.from = loop.from, loop.voice = m_mixer.play(loop.id, loop.variant % def.variants, state);
    else if (loop.quiet > 1.0f) stop(loop);
    else m_mixer.set(loop.voice, state);
}

void Stage::stop(Loop& loop) {
    m_mixer.stop(loop.voice);
    loop.voice = 0;
}

void Stage::end() {
    // What is still sounding moves with the listener, with its boat, and through doors.
    for (Playing& p : m_playing) {
        p.left -= m_scene->dt;
        if (p.left <= 0.0f) continue;
        const BoatState* on = p.boat ? findBoat(m_scene->boats, p.boat) : nullptr;
        VoiceState state;
        place(*p.def, on ? on->toWorld(p.position) : p.position, p.space, p.gain, p.pitch, state);
        m_mixer.set(p.voice, state);
    }
    std::erase_if(m_playing, [](const Playing& p) { return p.left <= 0.0f; });
    std::vector<Later> due;
    for (Later& l : m_later) l.delay -= m_scene->dt;
    std::ranges::copy_if(m_later, std::back_inserter(due), [](const Later& l) { return l.delay <= 0.0f; });
    std::erase_if(m_later, [](const Later& l) { return l.delay <= 0.0f; });
    for (const Later& l : due) play(l.id, l.position, l.gain, l.pitch, l.boat);
    m_scene = nullptr;
}

void Stage::clear() {
    m_mixer.stopAll();
    m_playing.clear();
    m_later.clear();
}

} // namespace ocean
