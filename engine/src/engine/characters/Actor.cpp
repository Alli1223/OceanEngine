#include "engine/characters/Actor.hpp"

#include "engine/core/Hash.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

using glm::vec3;

namespace {
constexpr float kTau = glm::two_pi<float>();
float wrap(float a) { return std::remainder(a, kTau); }
float towards(float from, float to, float rate, float dt) { return from + (to - from) * (1.0f - std::exp(-rate * dt)); }
constexpr float kRound = 0.56f; // metres climbed in one round of the ladder motion
} // namespace

void Actor::Spring::step(float target, float stiffness, float damping, float dt) {
    // In small steps: a long frame must not make it explode
    const int steps = std::clamp(static_cast<int>(std::ceil(dt / 0.008f)), 1, 12);
    const float h = std::min(dt, 0.1f) / static_cast<float>(steps);
    for (int i = 0; i < steps; ++i) {
        speed += (stiffness * (target - at) - damping * speed) * h;
        at += speed * h;
    }
}

Bone Actor::grip(BodySide side) const {
    const Bone& g = m_bones.grips[static_cast<size_t>(side)];
    return {world(g.position), m_rotation * g.rotation};
}

Controls Actor::base(const Act& act, float dt, uint32_t& which) {
    const vec3 v = act.velocity / act.scale;
    const float flat = glm::length(glm::vec2(v.x, v.z));
    Stance stance = act.stance;
    if (stance == Stance::Air && m_airborne < 0.10f && v.y < 0.5f && v.y > -2.5f) stance = Stance::Foot; // down a step

    // --- Which way the feet point
    const float travel = flat > 0.05f ? std::atan2(v.x, v.z) : act.heading;
    float wanted = act.heading;
    if (stance == Stance::Swim) {
        if (flat > 0.6f) wanted = travel;
    } else if (stance == Stance::Foot && m_moving > 0.25f && !act.rooted) { // the hips turn part of the way into a sidestep
        float aside = wrap(travel - act.heading);
        if (std::abs(aside) > 1.75f) aside = wrap(aside + glm::pi<float>());
        wanted += std::clamp(0.6f * aside, -0.9f, 0.9f);
    }
    const float off = wrap(wanted - m_heading);
    if (act.rooted || stance != Stance::Foot || m_moving > 0.25f) {
        m_heading = wrap(m_heading + off * (1.0f - std::exp(-(act.rooted ? 14.0f : stance == Stance::Swim ? 5.0f : 11.0f) * dt)));
        m_turning = 0.0f, m_turnedFor = 0.0f;
    } else { // standing: they look round first, and then step after it
        m_turnedFor = std::abs(off) > 0.20f ? m_turnedFor + dt : 0.0f;
        if (m_turning <= 0.0f && (std::abs(off) > 0.85f || m_turnedFor > 0.7f)) m_turning = 1.0f;
        if (m_turning > 0.0f) {
            m_heading = wrap(m_heading + off * (1.0f - std::exp(-8.0f * dt)));
            if (std::abs(off) < 0.05f) m_turning = std::max(m_turning - 5.0f * dt, 0.0f);
        }
    }

    // --- Getting about
    m_moving = towards(m_moving, stance == Stance::Foot ? glm::smoothstep(0.08f, 0.55f, flat) : 0.0f, 12.0f, dt);
    m_speed = towards(m_speed, flat, 14.0f, dt);
    if (flat > 0.1f) {
        const float a = travel - m_heading;
        m_way = glm::mix(m_way, glm::vec2(std::sin(a), std::cos(a)), 1.0f - std::exp(-12.0f * dt));
        if (glm::length(m_way) > 0.05f) m_way = glm::normalize(m_way);
    }
    if (stance == Stance::Foot && flat < 0.35f) { // stopping, the stride is left where it is; setting off, a foot soon comes down: the sound of steps starts there too
        if (m_moving < 0.02f) m_phase = glm::fract(m_phase) < 0.5f ? 0.38f : 0.88f;
    } else m_phase = glm::fract(m_phase + 0.5f * stepsPerSecond(flat) * dt);

    which = static_cast<uint32_t>(stance) + 1;
    switch (stance) {
    case Stance::Foot: break;
    case Stance::Air: {
        const bool rising = v.y > 0.6f;
        which = 40 + (rising ? 0 : 1);
        m_falling = std::min(v.y, 0.0f);
        return sample(clip(rising ? Motion::Rise : Motion::Fall), m_airborne);
    }
    case Stance::Swim: {
        const Motion how = flat < 0.55f ? Motion::Tread : flat < 2.9f ? Motion::Breaststroke : Motion::Crawl;
        which = 50 + static_cast<uint32_t>(how);
        m_time += dt * (how == Motion::Breaststroke ? 0.35f + 0.27f * flat : how == Motion::Crawl ? 0.26f * flat : 1.0f);
        return sample(clip(how), m_time);
    }
    case Stance::Climb:
        m_climb += v.y * dt / kRound;
        return sample(clip(Motion::Ladder), m_climb);
    case Stance::Sit: return sample(clip(Motion::Sit), m_time += dt);
    case Stance::Dangle: return sample(clip(Motion::Dangle), m_time += dt);
    case Stance::Lie: return sample(clip(Motion::Lie), m_time += dt);
    case Stance::Soak: return sample(clip(Motion::Soak), m_time += dt);
    }
    m_time += dt;
    Controls c = sample(clip(Motion::Stand), m_time);
    c.spine.x += 9.0f * act.tired, c.chest.x += 7.0f * act.tired, c.head.x -= 12.0f * act.tired, c.hips.y -= 0.025f * act.tired;
    if (m_moving > 0.001f) c = blend(c, walk({.phase = m_phase, .speed = m_speed, .way = m_way, .swagger = act.swagger, .tired = act.tired}), m_moving);
    if (m_turning > 0.0f && m_moving < 0.9f) { // small steps on the spot
        const float step = std::sin(m_time * 12.0f), up = m_turning * (1.0f - m_moving);
        c.leftLeg.foot.y += 0.06f * up * std::max(step, 0.0f), c.rightLeg.foot.y += 0.06f * up * std::max(-step, 0.0f);
        c.leftLeg.pitch += 22.0f * up * std::max(step, 0.0f), c.rightLeg.pitch += 22.0f * up * std::max(-step, 0.0f);
        c.hips.x += 0.018f * up * -step, c.hips.y -= 0.012f * up;
    }
    return c;
}

// Another motion starts from the pose (and the speed) the last one was left in: the difference
// dies away like a spring coming to rest.
void Actor::inertia(const Controls& wanted, uint32_t which, float fade, float dt) {
    const auto shown = numbers(m_shown), last = numbers(m_last), offset = numbers(m_offset), speed = numbers(m_offsetSpeed);
    const auto want = numbers(wanted);
    if (m_fresh) {
        m_which = which;
        m_offset = {}, m_offsetSpeed = {};
        std::ranges::fill(offset, 0.0f), std::ranges::fill(speed, 0.0f);
        m_last = wanted;
    } else if (which != m_which) {
        m_which = which;
        m_rate = 4.2f / std::max(fade, 0.05f);
        for (size_t i = 0; i < kControlCount; ++i) {
            const float v = dt > 1e-4f ? (shown[i] - last[i]) / dt : 0.0f;
            offset[i] = shown[i] - want[i];
            speed[i] = std::clamp(v, -6.0f * std::abs(offset[i]) - 0.2f, 6.0f * std::abs(offset[i]) + 0.2f);
        }
    }
    m_last = m_shown;
    const float e = std::exp(-m_rate * dt);
    for (size_t i = 0; i < kControlCount; ++i) {
        const float j = speed[i] + m_rate * offset[i];
        offset[i] = (offset[i] + j * dt) * e;
        speed[i] = (speed[i] - j * m_rate * dt) * e;
        shown[i] = want[i] + offset[i];
    }
}

void Actor::update(const Act& act, float dt, const Build& build) {
    dt = std::clamp(dt, 0.0f, 0.25f);
    if (m_fresh || glm::length(act.position - m_position) > 6.0f) { // come into being, or sent somewhere else
        m_fresh = true;
        m_heading = act.heading;
        m_velocity = act.velocity;
        m_time = 0.37f * static_cast<float>(act.seed % 97u);
        m_ground = {};
        m_lookX = m_lookY = {};
        m_blink = 0.7f + 0.03f * static_cast<float>(act.seed % 89u);
        m_fidgets = act.seed;
    }
    m_airborne = act.stance == Stance::Air ? m_airborne + dt : 0.0f;
    if (m_stance == Stance::Air && act.stance == Stance::Foot && m_falling < -1.5f) m_drop.speed += std::max(0.30f * m_falling, -2.6f); // the knees take it
    if (act.stance != Stance::Air) m_falling = 0.0f;
    m_stance = act.stance;

    uint32_t which = 0;
    Controls want = base(act, dt, which);
    float fade = act.stance == Stance::Foot ? 0.24f : act.stance == Stance::Air ? 0.13f : 0.34f;

    // --- Hands
    if (act.hands != m_hands) {
        m_hands = act.hands;
        m_handsTime = 0.0f;
    } else m_handsTime += dt;
    const float still = 1.0f - m_moving;
    auto lay = [&](const Clip& c, float time) {
        Share s = c.share;
        s.legs *= still, s.body *= 1.0f - 0.65f * m_moving; // whoever walks, walks
        if (act.stance != Stance::Foot) s.legs = 0.0f, s.body *= 0.5f;
        want = blend(want, sample(c, time), 1.0f, s);
    };
    if (act.hands != Motion::None) {
        const Clip& c = clip(act.hands);
        lay(c, act.handsTime.value_or(m_handsTime + (c.loops ? 0.13f * static_cast<float>(act.seed % 41u) : 0.0f)));
        which = which * 64 + static_cast<uint32_t>(act.hands);
        fade = std::min(fade, c.fade) + (c.fade > fade ? 0.5f * (c.fade - fade) : 0.0f);
        m_idle = 0.0f, m_fidget = Motion::None;
    } else {
        which *= 64;
        // Nothing to do for a while: something to pass the time
        m_idle = act.idles && act.stance == Stance::Foot && m_moving < 0.05f && m_turning <= 0.0f && !act.lookAt ? m_idle + dt : 0.0f;
        if (m_idle <= 0.0f) m_fidget = Motion::None;
        if (m_fidget == Motion::None && m_idle > 5.0f + static_cast<float>(hashCombine(act.seed, m_fidgets) % 60u) * 0.1f) {
            constexpr std::array kWays{Motion::LookAround, Motion::HandsOnHips, Motion::ArmsFolded, Motion::ScratchHead, Motion::LookAround, Motion::Stretch, Motion::HandsOnHips};
            m_fidget = kWays[hashCombine(act.seed + 17u, ++m_fidgets) % kWays.size()];
            m_fidgetTime = 0.0f;
        }
        if (m_fidget != Motion::None) {
            const Clip& c = clip(m_fidget);
            m_fidgetTime += dt;
            lay(c, m_fidgetTime);
            which += static_cast<uint32_t>(m_fidget);
            fade = c.fade;
            if (m_fidgetTime > (c.loops ? 2.0f * c.length : c.length)) m_fidget = Motion::None, m_idle = 0.001f;
        }
    }
    inertia(want, which, fade, dt);
    Controls c = m_shown;

    // --- What the body does by itself, on top
    const vec3 local = glm::angleAxis(-m_heading, vec3(0, 1, 0)) * (act.velocity / act.scale), before = glm::angleAxis(-m_heading, vec3(0, 1, 0)) * m_velocity;
    const vec3 push = dt > 1e-4f && !m_fresh ? glm::clamp((local - before) / dt, vec3(-14.0f), vec3(14.0f)) : vec3(0.0f);
    m_velocity = act.velocity / act.scale;
    const bool onFoot = act.stance == Stance::Foot;
    m_leanX.step(onFoot ? 1.05f * push.z : 0.0f, 90.0f, 15.0f, dt); // into speeding up, against slowing down, into a bend
    m_leanZ.step(onFoot ? -1.05f * push.x : 0.0f, 90.0f, 15.0f, dt);
    c.pelvis.x += 0.55f * m_leanX.at, c.spine.x += 0.45f * m_leanX.at, c.head.x -= 0.6f * m_leanX.at;
    c.pelvis.z += 0.55f * m_leanZ.at, c.spine.z += 0.45f * m_leanZ.at, c.head.z -= 0.6f * m_leanZ.at;
    m_drop.step(0.0f, 130.0f, 15.0f, dt);
    const float drop = std::clamp(m_drop.at, -0.26f, 0.03f);
    c.hips.y += drop, c.spine.x -= 85.0f * drop, c.head.x += 40.0f * drop;
    for (Controls::Arm* a : {&c.left, &c.right}) a->hand.x -= 0.5f * std::min(drop, 0.0f);

    m_effort = towards(m_effort, onFoot ? glm::smoothstep(2.5f, 5.5f, m_speed) : act.stance == Stance::Swim ? 0.6f : 0.0f, m_speed > 3.0f ? 0.25f : 0.12f, dt);
    m_breath = std::fmod(m_breath + kTau * (0.24f + 0.42f * m_effort) * dt, kTau);
    const float breath = std::sin(m_breath) * (1.0f + 1.3f * m_effort);
    c.chest.x -= 0.9f * breath, c.head.x += 0.6f * breath;
    c.left.shrug += 0.0035f * breath, c.right.shrug += 0.0035f * breath;

    // --- Where they look: the eyes first, then the head, then the shoulders
    m_position = act.position;
    m_scale = act.scale;
    m_rotation = act.frame * glm::angleAxis(m_heading, vec3(0, 1, 0));
    float aside = wrap(act.heading - m_heading), up = act.pitch;
    bool sees = false;
    if (act.lookAt) {
        const vec3 to = glm::conjugate(m_rotation) * (*act.lookAt - m_position) / m_scale - (vec3(0.0f, 1.42f, 0.0f) + c.hips);
        const float a = std::atan2(to.x, to.z);
        if (std::abs(a) < 1.9f) aside = std::clamp(a, -1.25f, 1.25f), up = std::atan2(to.y, std::max(std::hypot(to.x, to.z), 0.1f)), sees = true;
    }
    const float awake = act.stance == Stance::Lie ? 0.0f : 1.0f, freely = act.stance == Stance::Swim ? (m_speed > 0.6f ? 0.15f : 0.6f) : act.stance == Stance::Climb ? 0.5f : 1.0f;
    m_lookX.step(std::clamp(glm::degrees(aside), -75.0f, 75.0f) * freely * awake, 140.0f, 23.0f, dt);
    m_lookY.step(std::clamp(glm::degrees(up), -58.0f, 52.0f) * freely * awake, 140.0f, 23.0f, dt);
    const float trunk = sees ? 0.16f : 0.42f; // turned with the view, the shoulders go along; looking at somebody it is the head
    c.spine.y += 0.4f * trunk * m_lookX.at, c.chest.y += 0.6f * trunk * m_lookX.at;
    c.neck.y += 0.45f * (1.0f - trunk) * m_lookX.at, c.head.y += 0.55f * (1.0f - trunk) * m_lookX.at;
    c.chest.x -= 0.18f * m_lookY.at, c.neck.x -= 0.32f * m_lookY.at, c.head.x -= 0.42f * m_lookY.at;

    // --- Face
    m_glance -= dt;
    if (m_glance < 0.0f) { // eyes never rest for long
        const uint32_t r = hashCombine(act.seed + 5u, static_cast<uint32_t>(m_time * 60.0f));
        const float wide = sees ? 2.5f : 8.0f;
        m_gaze = {wide * (static_cast<float>(r % 200u) / 100.0f - 1.0f), 0.6f * wide * (static_cast<float>((r >> 9) % 200u) / 100.0f - 1.0f)};
        m_glance = 0.4f + 0.016f * static_cast<float>((r >> 17) % 128u);
    }
    if (awake > 0.0f) c.face.gazeX += m_gaze.x + 0.10f * m_lookX.at, c.face.gazeY += m_gaze.y + 0.06f * m_lookY.at;
    m_blink -= dt;
    if (m_blink < -0.16f) m_blink = 1.4f + 0.037f * static_cast<float>(hashCombine(act.seed, static_cast<uint32_t>(m_time * 31.0f)) % 100u);
    if (m_blink < 0.0f) c.face.lids = std::max(c.face.lids, std::sin(glm::pi<float>() * -m_blink / 0.16f));
    if (act.talking) {
        const float t = m_time * 9.5f;
        c.face.mouth = std::max(c.face.mouth, 0.16f + 0.62f * std::max(0.0f, std::sin(t) * 0.6f + std::sin(1.73f * t + 1.0f) * 0.4f) * glm::smoothstep(-0.7f, 0.0f, std::sin(0.31f * t)));
        c.head.x += 2.0f * std::sin(0.42f * t);
    }
    c.face.gazeX = std::clamp(c.face.gazeX, -22.0f, 22.0f), c.face.gazeY = std::clamp(c.face.gazeY, -16.0f, 14.0f);

    // --- Hands on things, feet on the ground
    Reach reach;
    for (size_t i = 0; i < 2; ++i) {
        m_hold[i] = m_fresh ? (act.hold[i] ? 1.0f : 0.0f) : towards(m_hold[i], act.hold[i] ? 1.0f : 0.0f, 11.0f, dt);
        if (act.hold[i]) { // a hand takes a moment to get to the next spoke
            const vec3 at = glm::conjugate(m_rotation) * (*act.hold[i] - m_position) / m_scale;
            m_held[i] = m_fresh || m_hold[i] < 0.3f ? at : m_held[i] + (at - m_held[i]) * (1.0f - std::exp(-22.0f * dt));
        }
        reach.hands[i] = {m_held[i], m_hold[i]};
        const Controls::Leg& leg = i == 0 ? c.leftLeg : c.rightLeg;
        float higher = 0.0f;
        if (act.ground && onFoot) {
            const vec3 foot = world({(i == 0 ? 1.0f : -1.0f) * leg.foot.x, 0.0f, leg.foot.z + 0.03f});
            higher = std::clamp((act.ground(foot) - m_position.y) / m_scale, -0.34f, 0.34f);
        }
        m_ground[i] = m_fresh ? higher : towards(m_ground[i], higher, 16.0f, dt);
        reach.ground[i] = m_ground[i];
    }
    c.hips.y += std::min({m_ground[0], m_ground[1], 0.0f}) + 0.35f * std::max(std::min(m_ground[0], m_ground[1]), 0.0f);

    // --- Hair and cloth lag behind
    const vec3 drag = glm::clamp(local, vec3(-6.0f), vec3(6.0f));
    m_hairX.step(1.1f * push.z + 3.4f * drag.z - 2.2f * drag.y, 60.0f, 5.5f, dt);
    m_hairZ.step(-1.1f * push.x - 2.5f * drag.x + 0.25f * c.head.z, 60.0f, 5.5f, dt);
    m_skirtX.step(0.5f * push.z + 2.0f * drag.z, 80.0f, 8.0f, dt);
    m_skirtZ.step(-0.5f * push.x - 1.5f * drag.x, 80.0f, 8.0f, dt);
    const float bounce = 5.0f * std::sin(2.0f * kTau * m_phase) * m_moving;
    const bool lies = act.stance == Stance::Lie || act.stance == Stance::Swim;
    const Loose loose{lies ? vec3(0.0f) : vec3(m_hairX.at + bounce, 0.0f, m_hairZ.at), lies ? vec3(0.0f) : vec3(0.5f * m_hairX.at - bounce, 0.0f, 0.6f * m_hairZ.at), lies ? vec3(0.0f) : vec3(0.8f * m_skirtX.at, 0.0f, m_skirtZ.at)};

    m_bones = solve(c, build, reach, loose);
    m_skin = skinMatrices(m_bones, build);
    m_fresh = false;
}

} // namespace ocean
