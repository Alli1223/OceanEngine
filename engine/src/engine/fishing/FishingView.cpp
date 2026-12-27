#include "engine/fishing/FishingView.hpp"

#include "engine/multiplayer/Protocol.hpp"
#include "engine/physics/SeaSurface.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/quaternion.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

using glm::vec2;
using glm::vec3;

namespace {
constexpr vec3 kX{1, 0, 0}, kY{0, 1, 0}, kZ{0, 0, 1};
constexpr float kSee = 55.0f;    // metres to the furthest fish that are drawn
constexpr float kDangle = 0.55f; // line below the tip when it is not in the water
constexpr float kHaul = 16.0f;   // m/s, of an empty line on its way home

glm::quat along(vec3 way) { // +Z that way, +Y as far up as it goes
    const float l = glm::length(way);
    if (l < 1e-5f) return {1, 0, 0, 0};
    way /= l;
    return glm::angleAxis(std::atan2(way.x, way.z), kY) * glm::angleAxis(-std::asin(std::clamp(way.y, -1.0f, 1.0f)), kX);
}
} // namespace

void FishingView::begin() {
    for (auto& [id, p] : m_poles) p.seen = false;
    for (auto& [id, h] : m_hooked) h.seen = false;
    m_glows.clear();
}

float FishingView::sinceCast(uint8_t id) const {
    const auto it = m_poles.find(id);
    return it != m_poles.end() ? it->second.sinceCast : 9.0f;
}

void FishingView::splash(vec3 at, float size, int count) {
    for (int i = 0; i < count && m_drops.size() < 260; ++i) {
        const float a = m_rng.range(0.0f, glm::two_pi<float>()), out = m_rng.range(0.2f, 1.0f) * size;
        m_drops.push_back({at, {out * std::cos(a), m_rng.range(1.0f, 2.6f) * size, out * std::sin(a)}, 0.0f, m_rng.range(0.4f, 0.8f), m_rng.range(0.025f, 0.06f) * std::sqrt(size)});
    }
}

void FishingView::rod(const Angler& who, const SimulationWorld& sim, vec3 eye, float dt, const Add& add) {
    dt = std::min(dt, 0.05f);
    const RodType& type = rodType(who.rod);
    Pole& pole = m_poles[who.id];
    pole.seen = true;
    pole.sinceCast += dt;
    const bool out = who.line != nullptr, fight = out && who.line->phase == LinePhase::Fight;
    if (out && !pole.cast) pole.sinceCast = 0.0f;
    pole.cast = out;

    // The rod: back over the shoulder, whipped forward, held up against the pull
    const float tension = out ? std::min(who.line->tension, 1.3f) : 0.0f;
    float want = 0.62f;
    if (who.charge > 0.0f) want = 0.8f + 1.35f * who.charge;
    else if (pole.sinceCast < 0.22f) want = -0.05f;
    else if (fight) want = who.reeling ? 0.98f : 0.72f;
    else if (out && who.line->phase == LinePhase::Bite) want = 0.42f;
    const float quick = pole.sinceCast < 0.22f ? 420.0f : 70.0f;
    pole.speed += (quick * (want - pole.lift) - 2.0f * std::sqrt(quick) * 0.8f * pole.speed) * dt;
    pole.lift += pole.speed * dt;

    const glm::quat held = who.facing * glm::angleAxis(-pole.lift, kX);
    vec3 pull = -kY;
    if (out) {
        const vec3 d = who.line->bobber - (who.grip + held * (vec3(0, 0, type.length) * who.scale));
        pull = glm::normalize(d + vec3(0.0f, -0.01f, 0.0f));
    }
    const vec3 local = glm::inverse(held) * pull; // it bends to where the pull is, not always down
    const float side = std::clamp(std::atan2(local.x, -local.y), -1.2f, 1.2f) * (out ? std::min(3.0f * tension, 1.0f) : 0.0f);
    pole.side += (side - pole.side) * (1.0f - std::exp(-8.0f * dt));
    const float bent = 0.02f * type.length + 0.42f * type.length * std::pow(tension, 0.7f) * std::sqrt(std::max(1.0f - local.z * local.z, 0.05f));
    pole.bendSpeed += (240.0f * (bent - pole.bend) - 11.0f * pole.bendSpeed + 14.0f * type.length * std::clamp(pole.speed, -8.0f, 8.0f)) * dt; // the tip lags behind
    pole.bend = std::clamp(pole.bend + pole.bendSpeed * dt, -0.35f * type.length, 0.62f * type.length);
    const glm::quat q = held * glm::angleAxis(pole.side, kZ);
    add(rodMesh(who.rod), who.grip, q, {0.5f, pole.bend, 1.0f, 0.0f}, who.scale);
    const vec3 tip = who.grip + q * (who.scale * vec3(0.0f, -pole.bend, type.length - 0.25f * pole.bend * pole.bend)); // as in mesh.glsl

    // The line
    const vec3 goal = out ? who.line->bobber + vec3(0.0f, 0.05f, 0.0f) : vec3(0.0f);
    if (pole.fresh || glm::length(pole.at[0] - tip) > 6.0f) {
        for (size_t k = 0; k < kPoints; ++k) {
            const float t = static_cast<float>(k) / (kPoints - 1);
            pole.at[k] = out ? glm::mix(tip, goal, t) : tip - vec3(0.0f, kDangle * t, 0.0f);
        }
        pole.before = pole.at, pole.fresh = false;
    }
    const float straight = out ? glm::length(goal - tip) : 0.0f;
    if (!out) pole.out = std::max(pole.out - kHaul * dt, kDangle + 0.12f * type.length * std::max(who.charge, 0.0f));
    else {
        const float slack = who.line->phase == LinePhase::Flight ? 1.06f * straight : std::min(std::max(who.line->length, straight), 1.02f * straight + 0.15f);
        pole.out = std::max(tension > 0.08f ? glm::mix(slack, straight, std::min(5.0f * (tension - 0.08f), 1.0f)) : slack, straight);
    }
    std::array<float, kPoints> water;
    water.fill(-1e9f);
    for (size_t k = 1; k < kPoints; k += 2) {
        if (pole.at[k].y < 4.0f) water[k] = sim.sea->height({pole.at[k].x, pole.at[k].z});
        if (k + 1 < kPoints) water[k + 1] = water[k];
    }
    const vec2 wind = sim.sea->windDirection() * sim.sea->windSpeed({tip.x, tip.z});
    constexpr int kSteps = 3, kRounds = 14;
    const vec3 from = pole.at[0];
    const float h = dt / kSteps, link = pole.out / (kPoints - 1);
    for (int step = 1; h > 0.0f && step <= kSteps; ++step) {
        const vec3 start = glm::mix(from, tip, static_cast<float>(step) / kSteps);
        for (size_t k = 1; k < kPoints; ++k) {
            vec3& p = pole.at[k];
            const bool wet = p.y < water[k], weight = !out && k + 1 == kPoints; // the bobber hangs on the end
            const vec3 moved = (p - pole.before[k]) * std::exp(-(wet ? 7.0f : weight ? 0.6f : 2.2f) * h);
            pole.before[k] = p;
            p += moved + h * h * vec3((weight ? 0.05f : 0.35f) * wind.x, wet ? std::min(30.0f * (water[k] - p.y), 6.0f) : -9.81f, (weight ? 0.05f : 0.35f) * wind.y);
        }
        for (int n = 0; n < kRounds; ++n) {
            pole.at.front() = start;
            if (out) pole.at.back() = goal;
            for (size_t k = 0; k + 1 < kPoints; ++k) {
                const vec3 d = pole.at[k + 1] - pole.at[k];
                const float l = glm::length(d);
                if (l <= link || l < 1e-6f) continue;
                const float a = k == 0 ? 0.0f : 1.0f, b = k + 2 < kPoints ? 1.0f : out ? 0.0f : 0.15f;
                if (a + b <= 0.0f) continue;
                const vec3 fix = d * ((l - link) / l / (a + b));
                pole.at[k] += a * fix, pole.at[k + 1] -= b * fix;
            }
        }
        // Links alone would let a long line stretch: nothing is further from an end than the line in between
        const auto within = [&](vec3& p, vec3 end, float most) {
            if (const float l = glm::length(p - end); l > most) p = end + (p - end) * (most / l);
        };
        for (size_t k = 1; k < kPoints; ++k) {
            within(pole.at[k], start, link * static_cast<float>(k));
            if (out) within(pole.at[k], goal, link * static_cast<float>(kPoints - 1 - k));
        }
        pole.at.front() = start;
        if (out) pole.at.back() = goal;
    }
    const auto strand = [&](vec3 a, vec3 b) {
        const float l = glm::length(b - a), thick = std::max(0.0018f, 0.0009f * glm::length(0.5f * (a + b) - eye)); // never thinner than a pixel
        if (l > 1e-4f) add(PropKind::FishingLine, a, along(b - a), {0.5f, 0.0f, l / thick, 0.0f}, thick);
    };
    for (size_t k = 0; k + 1 < kPoints; ++k) strand(pole.at[k], pole.at[k + 1]);

    // The bobber, larger the further away it is, or nobody would see it
    vec3 at = pole.at.back(), up = kY;
    if (!out) up = glm::normalize(pole.at[kPoints - 2] - at + vec3(0.0f, 1e-4f, 0.0f)), at -= 0.07f * up;
    else {
        at = who.line->bobber;
        const vec3 v = who.line->velocity;
        if (who.line->phase == LinePhase::Flight) up = glm::normalize(vec3(-v.x, 6.0f, -v.z));
        else if (who.line->phase < LinePhase::Fight) up = glm::normalize(kY + 0.10f * std::min(who.line->tension * 8.0f, 4.0f) * glm::normalize(tip - at) + 0.10f * vec3(std::sin(1.9f * at.x + 2.0f * sim.sea->time()), 0.0f, std::cos(2.3f * sim.sea->time())));
        if (who.line->phase != pole.phase && pole.phase == LinePhase::Flight) splash(at, 1.0f, 16);
        if (who.line->phase == LinePhase::Bite && pole.phase != LinePhase::Bite) splash(at, 1.2f, 18);
        if (who.line->phase >= LinePhase::Fight) strand(at, who.line->fish);
        pole.phase = who.line->phase;
    }
    pole.bobber = at;
    const float size = out ? 1.35f * std::clamp(glm::length(at - eye) / 5.0f, 1.0f, 5.5f) : 1.1f;
    const vec3 face = out ? tip - at : who.facing * kZ;
    add(bobberMesh(who.bobber), at, glm::rotation(kY, up) * glm::angleAxis(std::atan2(face.x, face.z), kY), {0.5f, 0.0f, 1.0f, 0.0f}, size);
    if (who.bobber == BobberKind::Lantern) m_glows.push_back({at + 0.12f * up, who.bobber});
}

void FishingView::water(std::span<const FishingLine> lines, std::span<const uint32_t> strays, const SimulationWorld& sim, vec3 eye, double time, float dt, const Add& add) {
    m_swimmers.clear();
    if (eye.y < 60.0f) m_shoals.near(sim, {eye.x, eye.z}, kSee, time, m_swimmers);
    for (const Swimmer& s : m_swimmers) {
        if (std::ranges::contains(strays, s.key) || std::ranges::any_of(lines, [&](const FishingLine& l) { return l.hasFish() && l.key == s.key; })) continue;
        const float away = glm::length(vec2(s.position.x - eye.x, s.position.z - eye.z)), length = fishLength(s.kind, s.weight);
        const float size = length * glm::smoothstep(kSee, kSee - 8.0f, away);
        if (size < 0.02f) continue;
        const vec3 at{s.position.x, sim.sea->height({s.position.x, s.position.z}) + s.position.y, s.position.z};
        const float hurry = 5.0f + 5.0f * fishType(s.kind).speed / (1.0f + 2.0f * length);
        add(fishMesh(s.kind, Doneness::Raw), at, along(s.velocity), {static_cast<float>(s.key % 97u) / 97.0f, 0.75f, 1.0f, static_cast<float>(std::fmod(time * static_cast<double>(hurry), glm::two_pi<double>())) + static_cast<float>(s.key % 7u)}, size);
    }

    for (const FishingLine& l : lines) {
        if (!l.hasFish()) continue;
        const float length = fishLength(l.kind, fishWeight(l.weight));
        auto [it, fresh] = m_hooked.try_emplace(l.player);
        Hooked& h = it->second;
        h.seen = true;
        if (fresh || glm::length(l.fish - h.last) > 6.0f) h.last = l.fish, h.way = glm::normalize(l.bobber - l.fish + vec3(0.0f, 0.0f, 1e-3f));
        const vec3 v = (l.fish - h.last) / std::max(dt, 1e-3f);
        h.last = l.fish;
        const bool landing = l.phase == LinePhase::Landing;
        vec3 to = l.phase < LinePhase::Fight ? l.bobber - l.fish : landing ? l.bobber - l.fish : glm::length(v) > 0.4f ? v : h.way;
        if (glm::length(to) > 1e-3f) h.way = glm::normalize(glm::mix(h.way, glm::normalize(to), 1.0f - std::exp(-7.0f * dt)) + vec3(0.0f, 0.0f, 1e-4f));
        const float speed = std::min(glm::length(v), 8.0f);
        h.beat = std::fmod(h.beat + dt * (landing ? 32.0f : 6.0f + 4.0f * speed), glm::two_pi<float>());
        const float sea = sim.sea->height({l.fish.x, l.fish.z});
        const bool wet = l.fish.y < sea + 0.05f;
        if (wet != h.wet) splash({l.fish.x, sea, l.fish.z}, 1.0f + 1.1f * std::min(length, 2.2f), 24 + static_cast<int>(16.0f * std::min(length, 2.0f))); // out of the water, or back in
        h.wet = wet;
        h.spray -= dt;
        if (l.phase == LinePhase::Fight && wet && l.fish.y > sea - 0.5f - 0.3f * length && speed > 0.8f && h.spray < 0.0f) h.spray = 0.12f, splash({l.fish.x, sea, l.fish.z}, 0.7f + 0.5f * std::min(length, 2.0f), 5);
        // its mouth is where the hook is
        add(fishMesh(l.kind, Doneness::Raw), l.fish - 0.42f * length * h.way, along(h.way), {0.5f, landing ? 1.6f : 0.8f + 0.12f * speed, 1.0f, h.beat}, length);
    }
    std::erase_if(m_hooked, [](const auto& e) { return !e.second.seen; });

    for (Drop& d : m_drops) d.age += dt, d.velocity.y -= 9.0f * dt, d.at += d.velocity * dt;
    std::erase_if(m_drops, [](const Drop& d) { return d.age > d.life; });
    for (const Drop& d : m_drops) add(PropKind::WaterDrop, d.at, along(d.velocity), {0.4f, 0.0f, 1.0f, 0.0f}, d.size * (1.0f - 0.6f * d.age / d.life));
}

} // namespace ocean
