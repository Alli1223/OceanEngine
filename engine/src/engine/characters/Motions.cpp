#include "engine/characters/Motions.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>

namespace ocean {

using glm::vec3;

namespace {

constexpr float kTau = glm::two_pi<float>();

float lerpTable(std::initializer_list<glm::vec2> table, float x) {
    const glm::vec2* last = table.begin();
    if (x <= last->x) return last->y;
    for (const glm::vec2& next : table) {
        if (x < next.x) return glm::mix(last->y, next.y, (x - last->x) / (next.x - last->x));
        last = &next;
    }
    return last->y;
}

} // namespace

// --- Walking and running

float stepsPerSecond(float speed) { return lerpTable({{0.0f, 1.25f}, {0.6f, 1.5f}, {1.3f, 1.95f}, {2.2f, 2.45f}, {3.2f, 2.85f}, {5.6f, 3.45f}, {8.0f, 3.9f}}, speed); }

Controls walk(const Gait& g) {
    const float v = std::max(g.speed, 0.0f), cycle = 2.0f / stepsPerSecond(v); // seconds
    const float run = glm::smoothstep(1.9f, 3.9f, v), effort = glm::smoothstep(0.0f, 1.0f, v);
    const float duty = lerpTable({{0.0f, 0.68f}, {1.3f, 0.61f}, {2.2f, 0.50f}, {3.2f, 0.40f}, {5.6f, 0.30f}, {8.0f, 0.25f}}, v); // share of the time a foot is down
    const float ahead = g.way.y >= -0.15f ? 1.0f : -1.0f; // backwards: heel and toe change places
    Controls c;

    // --- Feet. On the ground they go back exactly as fast as the body goes ahead.
    const float stance = v * cycle * duty; // how far that is
    for (const BodySide s : kBothSides) {
        Controls::Leg& leg = c.leg(s);
        const float p = glm::fract(g.phase + (s == BodySide::Left ? 0.0f : 0.5f)), side = sign(s);
        const float centre = glm::mix(0.02f, -0.03f, run); // runners land under themselves
        float along, lift = 0.0f, pitch;
        const float strike = glm::mix(-20.0f, -6.0f, run) * effort, off = glm::mix(46.0f, 58.0f, run) * effort;
        if (p < duty) {
            const float u = p / duty;
            along = stance * (0.5f - u);
            pitch = u < 0.18f ? strike * (1.0f - glm::smoothstep(0.0f, 0.18f, u)) : off * std::pow(glm::smoothstep(glm::mix(0.52f, 0.42f, run), 1.06f, u), 1.35f) * 1.08f;
        } else {
            const float u = (p - duty) / (1.0f - duty), back = -0.5f * stance, front = 0.5f * stance;
            const float leave = -v * cycle * (1.0f - duty); // the speed it has as it lifts off and lands, per unit of u
            const float u2 = u * u, u3 = u2 * u;
            along = (2 * u3 - 3 * u2 + 1) * back + (u3 - 2 * u2 + u) * leave + (-2 * u3 + 3 * u2) * front + (u3 - u2) * leave;
            const float heelUp = std::sin(glm::pi<float>() * std::pow(u, 0.72f)); // highest early on, as the shin folds up
            lift = heelUp * glm::mix(0.055f, 0.27f, run) * effort + (1.0f - run) * 0.02f * std::sin(glm::pi<float>() * u) * effort;
            pitch = glm::mix(off * 1.08f, strike, glm::smoothstep(0.05f, glm::mix(0.72f, 0.85f, run), u)) - 9.0f * std::sin(glm::pi<float>() * glm::clamp(u * 1.6f - 0.6f, 0.0f, 1.0f)) * effort;
        }
        along += centre * effort;
        if (ahead < 0.0f) pitch = pitch > 0.0f ? -0.35f * pitch : -1.4f * pitch; // onto the toes, off the heel
        const float apart = glm::mix(0.078f, 0.050f, run * std::abs(g.way.y)) + 0.05f * std::abs(g.way.x);
        // Sideways the feet pass in front of and behind each other
        const float cross = g.way.x * std::cos(kTau * p) * 0.05f;
        leg.foot = {apart + side * g.way.x * along, lift, g.way.y * along + cross};
        leg.pitch = pitch * std::max(std::abs(g.way.y), 0.45f);
        leg.splay = glm::mix(8.0f, 3.0f, run);
        leg.knee = glm::mix(3.0f, 0.0f, run);
    }

    // --- Body. Walking, it rises over the standing leg; running, it sinks into it and flies between
    const float ph = kTau * g.phase, twice = 2.0f * ph, middle = kTau * duty; // middle: twice the phase at which a leg stands upright
    const float swing = g.swagger * (1.0f - 0.45f * g.tired);
    const float bobWalk = 0.017f * std::cos(twice - middle), bobRun = -0.040f * std::cos(twice - middle);
    c.hips.y = -glm::mix(0.030f, 0.065f, run) * effort + glm::mix(bobWalk, bobRun, run) * effort - 0.035f * g.tired;
    const float over = std::cos(ph - 0.5f * middle); // > 0 while the left leg carries
    c.hips.x = glm::mix(0.022f, 0.010f, run) * over * effort * swing;
    c.pelvis.y = -glm::mix(6.0f, 9.0f, run) * std::cos(ph) * effort * swing * g.way.y; // the hip goes ahead with its leg
    c.pelvis.z = glm::mix(3.6f, 2.6f, run) * over * effort * swing;                   // and drops on the side in the air
    c.pelvis.x = glm::mix(2.0f, 7.0f, run) * effort * ahead;
    c.spine.z = 0.6f * -c.pelvis.z, c.chest.z = 0.55f * -c.pelvis.z;
    c.spine.y = -0.9f * c.pelvis.y, c.chest.y = -1.15f * c.pelvis.y; // the shoulders go against the hips
    c.spine.x = glm::mix(1.0f, 5.0f, run) * effort * ahead + 9.0f * g.tired;
    c.chest.x = glm::mix(0.0f, 3.0f, run) * effort * ahead + 7.0f * g.tired + 1.4f * std::cos(twice - middle + 0.8f) * effort;
    // The head stays level and looks where it is going
    const float lean = c.pelvis.x + c.spine.x + c.chest.x;
    c.neck.x = -0.35f * lean, c.head.x = -0.52f * lean + 1.3f * std::cos(twice - middle + 1.5f) * effort;
    c.neck.y = -0.5f * (c.pelvis.y + c.spine.y + c.chest.y), c.head.y = c.neck.y;
    c.head.z = -0.3f * (c.pelvis.z + c.spine.z + c.chest.z);

    // --- Arms: against the legs, the forearm a little behind the upper arm
    for (const BodySide s : kBothSides) {
        Controls::Arm& arm = c.arm(s);
        const float p = ph + (s == BodySide::Left ? glm::pi<float>() : 0.0f), swings = std::cos(p - 0.15f), late = std::cos(p - 0.75f);
        const float upper = glm::radians((glm::mix(17.0f, 38.0f, run) * swings - glm::mix(3.0f, 12.0f, run)) * effort * swing);
        const float bend = glm::radians(glm::mix(14.0f, 84.0f, run) * effort + 12.0f + (glm::mix(9.0f, 13.0f, run) * late) * effort * swing);
        const float out = glm::radians(glm::mix(11.0f, 15.0f, run));
        const vec3 elbow = vec3(std::sin(out), -std::cos(upper) * std::cos(out), std::sin(upper)) * body::kUpperArm;
        const float fore = upper + bend;
        vec3 wrist = vec3(glm::mix(0.10f, -0.32f, run * glm::smoothstep(-0.3f, 1.0f, swings)), -std::cos(fore), std::sin(fore));
        wrist = glm::normalize(wrist) * (body::kForearm + body::kPalm);
        arm.hand = body::kShoulder + elbow + wrist;
        arm.elbow = 4.0f * run;
        arm.grip = glm::mix(0.34f, 0.85f, run);
        arm.wrist = {-6.0f * late * (1.0f - run) * effort, 0.0f, 0.0f};
        arm.shrug = 0.010f * run;
    }
    c.face.mouth = glm::mix(0.0f, 0.30f, run);
    return c;
}

// --- Clips

namespace {

using C = Controls;

// Keys are written as changes to the one before (or to `base`).
struct Script {
    Clip clip;
    C pose;
    Script(const char* name, float length, Share share, bool loops = true, float fade = 0.22f) { clip = {name, length, loops, share, fade, {}}; }
    template <class F> Script& key(float at, F&& change) {
        change(pose);
        clip.keys.push_back({at, pose});
        return *this;
    }
    template <class F> Script& base(F&& change) {
        change(pose);
        return *this;
    }
    // The second half of a round is the first one with left and right swapped.
    Script& mirrored() {
        const std::vector<Clip::Key> half = clip.keys;
        for (const Clip::Key& k : half) clip.keys.push_back({k.at + 0.5f * clip.length, k.pose.mirrored()});
        return *this;
    }
    operator Clip() const { return clip; }
};

constexpr vec3 kMouth{0.0f, 1.375f, 0.215f};

void squat(C& c, float down, float lean) { // knees bent, back straight
    c.hips = {0.0f, -down, -0.35f * down - 0.002f * lean};
    c.pelvis.x = 0.45f * lean, c.spine.x = 0.3f * lean, c.chest.x = 0.25f * lean, c.neck.x = -0.25f * lean, c.head.x = -0.35f * lean;
    c.leftLeg.foot.x = c.rightLeg.foot.x = 0.105f + 0.2f * down;
}
void sitting(C& c) { // the seat 0.46 above the floor, which is 0.09 above their origin (VillageLife.cpp)
    c.hips = {0.0f, -0.185f, 0.02f};
    c.pelvis.x = -6.0f, c.spine.x = 6.0f, c.chest.x = 4.0f, c.head.x = -3.0f;
    for (C::Leg* leg : {&c.leftLeg, &c.rightLeg}) leg->foot = {0.115f, 0.09f, 0.375f}, leg->splay = 10.0f, leg->knee = 8.0f;
    for (C::Arm* arm : {&c.left, &c.right}) arm->hand = {0.115f, 0.875f, 0.27f}, arm->grip = 0.2f, arm->elbow = 12.0f, arm->wrist = {10.0f, -80.0f, 0.0f};
}

std::array<Clip, static_cast<size_t>(Motion::Count)> makeClips() {
    std::array<Clip, static_cast<size_t>(Motion::Count)> all;
    auto put = [&](Motion m, Clip c) { all[static_cast<size_t>(m)] = std::move(c); };
    const Share arms = Share::arms(), upper = Share::upper(), right = Share::rightArm(), whole = Share::all();
    const Share rightAndHead{0.25f, 0.6f, 0.0f, 1.0f, 0.0f, 0.5f}, bodyAndArms{1.0f, 1.0f, 1.0f, 1.0f, 0.85f, 1.0f};

    // The weight goes from one leg to the other
    put(Motion::Stand, Script("stand", 7.2f, whole)
        .base([](C& c) { c.leftLeg.foot = {0.095f, 0.0f, 0.02f}, c.rightLeg.foot = {0.095f, 0.0f, -0.02f}, c.hips.y = -0.008f, c.rightLeg.splay = 14.0f; })
        .key(0.0f, [](C& c) { c.hips.x = 0.018f, c.pelvis.z = 2.2f, c.spine.z = -1.6f, c.chest.z = -1.2f, c.head.z = 0.8f; })
        .key(1.8f, [](C& c) { c.hips.x = 0.015f, c.chest.x = -1.6f, c.head.y = 3.0f, c.left.hand.z += 0.012f, c.right.hand.z -= 0.006f; })
        .key(3.6f, [](C& c) { c.hips.x = -0.016f, c.pelvis.z = -2.0f, c.spine.z = 1.5f, c.chest.z = 1.1f, c.head.z = -0.8f, c.chest.x = 0.0f, c.head.y = 0.0f; })
        .key(5.4f, [](C& c) { c.hips.x = -0.014f, c.chest.x = -1.6f, c.head.y = -3.0f, c.left.hand.z -= 0.012f, c.right.hand.z += 0.010f; }));

    // --- In the water. Feet move with the hips there (free = 1).
    auto wet = [](C& c) { c.leftLeg.free = c.rightLeg.free = 1.0f; };
    put(Motion::Tread, Script("treading water", 1.5f, whole, true, 0.35f)
        .base(wet)
        .base([](C& c) { // hands scull, legs whisk
            c.hips.y = 0.06f, c.pelvis.x = 9.0f, c.spine.x = 5.0f, c.head.x = -13.0f, c.face.mouth = 0.25f;
            for (C::Arm* a : {&c.left, &c.right}) a->grip = 0.08f, a->elbow = 30.0f, a->wrist = {0.0f, -80.0f, 0.0f};
        })
        .key(0.0f, [](C& c) {
            c.left.hand = {0.43f, 1.01f, 0.21f}, c.right.hand = {0.20f, 0.98f, 0.30f}, c.left.wrist.z = 12.0f, c.right.wrist.z = -12.0f;
            c.leftLeg.foot = {0.20f, 0.16f, 0.13f}, c.leftLeg.knee = 24.0f, c.leftLeg.pitch = 5.0f, c.rightLeg.foot = {0.07f, 0.05f, -0.16f}, c.rightLeg.knee = 6.0f, c.rightLeg.pitch = 38.0f;
            c.pelvis.y = 5.0f, c.chest.y = -5.0f;
        })
        .key(0.375f, [](C& c) {
            c.hips.y = 0.085f;
            c.left.hand = {0.34f, 0.95f, 0.28f}, c.right.hand = {0.32f, 1.03f, 0.27f};
            c.leftLeg.foot = {0.24f, 0.07f, -0.05f}, c.rightLeg.foot = {0.10f, 0.17f, 0.02f}, c.leftLeg.pitch = 26.0f, c.rightLeg.pitch = 16.0f;
        })
        .mirrored());
    // Pull, breathe, kick like a frog, glide
    put(Motion::Breaststroke, Script("breaststroke", 1.45f, whole, true, 0.32f)
        .base(wet)
        .base([](C& c) { c.hips = {0.0f, 0.44f, -0.36f}, c.face.mouth = 0.2f, c.left.grip = c.right.grip = 0.02f; })
        .key(0.0f, [](C& c) { // glide
            c.pelvis.x = 79.0f, c.spine.x = -4.0f, c.chest.x = -8.0f, c.neck.x = -16.0f, c.head.x = -24.0f;
            c.left.hand = c.right.hand = {0.055f, 1.66f, 0.03f}, c.left.elbow = c.right.elbow = 40.0f, c.left.wrist = c.right.wrist = {0.0f, -70.0f, 0.0f};
            c.leftLeg.foot = c.rightLeg.foot = {0.050f, -0.02f, -0.03f}, c.leftLeg.pitch = c.rightLeg.pitch = 62.0f, c.leftLeg.splay = c.rightLeg.splay = 4.0f, c.leftLeg.knee = c.rightLeg.knee = 0.0f;
        })
        .key(0.38f, [](C& c) { // arms out and down
            c.hips.y = 0.45f, c.pelvis.x = 72.0f, c.chest.x = -14.0f, c.head.x = -30.0f;
            c.left.hand = c.right.hand = {0.44f, 1.36f, 0.16f}, c.left.elbow = c.right.elbow = 62.0f, c.left.wrist = c.right.wrist = {18.0f, -40.0f, 0.0f};
        })
        .key(0.66f, [](C& c) { // in under the chest, head up, heels drawn up
            c.hips.y = 0.47f, c.pelvis.x = 60.0f, c.spine.x = -10.0f, c.chest.x = -16.0f, c.neck.x = -12.0f, c.head.x = -22.0f, c.face.mouth = 0.7f;
            c.left.hand = c.right.hand = {0.085f, 1.13f, 0.27f}, c.left.elbow = c.right.elbow = 8.0f, c.left.wrist = c.right.wrist = {0.0f, -60.0f, 0.0f};
            c.leftLeg.foot = c.rightLeg.foot = {0.15f, 0.37f, -0.12f}, c.leftLeg.pitch = c.rightLeg.pitch = 10.0f, c.leftLeg.splay = c.rightLeg.splay = 45.0f, c.leftLeg.knee = c.rightLeg.knee = 42.0f;
        })
        .key(0.90f, [](C& c) { // arms shoot forward, legs kick out
            c.hips.y = 0.45f, c.pelvis.x = 74.0f, c.spine.x = -5.0f, c.chest.x = -8.0f, c.neck.x = -15.0f, c.head.x = -20.0f, c.face.mouth = 0.2f;
            c.left.hand = c.right.hand = {0.055f, 1.52f, 0.20f}, c.left.elbow = c.right.elbow = 20.0f;
            c.leftLeg.foot = c.rightLeg.foot = {0.40f, 0.17f, -0.05f}, c.leftLeg.pitch = c.rightLeg.pitch = 20.0f, c.leftLeg.splay = c.rightLeg.splay = 60.0f;
        })
        .key(1.14f, [](C& c) {
            c.hips.y = 0.44f, c.pelvis.x = 80.0f, c.head.x = -24.0f;
            c.left.hand = c.right.hand = {0.05f, 1.66f, 0.05f};
            c.leftLeg.foot = c.rightLeg.foot = {0.10f, 0.00f, -0.03f}, c.leftLeg.pitch = c.rightLeg.pitch = 58.0f, c.leftLeg.splay = c.rightLeg.splay = 12.0f, c.leftLeg.knee = c.rightLeg.knee = 8.0f;
        }));
    { // Front crawl. The arms go round, so their way is worked out rather than keyed by hand
        Script s("crawl", 1.16f, whole, true, 0.32f);
        s.base(wet);
        constexpr int kKeys = 16;
        for (int i = 0; i < kKeys; ++i) {
            const float t = static_cast<float>(i) / kKeys;
            s.key(t * s.clip.length, [t](C& c) {
                const float roll = std::sin(kTau * t); // > 0: onto the right side, the left arm out of the water
                c.hips = {0.0f, 0.46f + 0.012f * std::cos(2.0f * kTau * t), -0.42f};
                c.pelvis = {83.0f, 0.0f, 0.0f}, c.spine = {-3.0f, 9.0f * roll, 0.0f}, c.chest = {-5.0f, 26.0f * roll, 0.0f};
                const float breathe = glm::smoothstep(0.25f, 0.85f, roll);
                c.neck = {-9.0f, -16.0f * roll + 20.0f * breathe, 0.0f}, c.head = {-20.0f, -17.0f * roll + 38.0f * breathe, 0.0f};
                c.face.mouth = 0.15f + 0.7f * breathe;
                for (const BodySide side : kBothSides) {
                    const float p = glm::fract(t + (side == BodySide::Left ? 0.0f : 0.5f)); // 0.. 0.5 over the water, then pulls through it
                    C::Arm& a = c.arm(side);
                    if (p < 0.5f) { // elbow high, hand hanging, then reaching
                        const float u = p / 0.5f;
                        a.hand = vec3(0.235f + 0.15f * std::sin(glm::pi<float>() * u), glm::mix(0.74f, 1.655f, glm::smoothstep(0.0f, 1.0f, u)), -0.05f - 0.23f * std::sin(glm::pi<float>() * u) + 0.06f * u);
                        a.elbow = glm::mix(25.0f, 95.0f, std::sin(glm::pi<float>() * u)), a.wrist = {-10.0f + 25.0f * u, -60.0f, 0.0f}, a.grip = 0.15f;
                    } else {
                        const float u = (p - 0.5f) / 0.5f;
                        a.hand = vec3(0.235f - 0.12f * std::sin(glm::pi<float>() * u), glm::mix(1.655f, 0.74f, u * u * (3.0f - 2.0f * u) * 0.6f + 0.4f * u), 0.01f + 0.34f * std::sin(glm::pi<float>() * u));
                        a.elbow = 45.0f * std::sin(glm::pi<float>() * u) + 25.0f * u, a.wrist = {12.0f, -60.0f, 0.0f}, a.grip = 0.02f;
                    }
                    const float kick = std::sin(3.0f * kTau * t + (side == BodySide::Left ? 0.0f : glm::pi<float>())); // three to a side
                    C::Leg& l = c.leg(side);
                    l.foot = {0.065f, 0.02f + 0.02f * std::abs(kick), -0.02f + 0.115f * kick}, l.pitch = 60.0f - 10.0f * kick, l.splay = -4.0f, l.knee = 0.0f;
                }
            });
        }
        put(Motion::Crawl, s);
    }

    // Hand over hand, the opposite foot with it. One round is two rungs; time follows the climbing.
    put(Motion::Ladder, Script("ladder", 1.0f, whole, true, 0.2f)
        .base([](C& c) {
            c.pelvis.x = 5.0f, c.chest.x = 3.0f, c.head.x = -16.0f;
            for (C::Arm* a : {&c.left, &c.right}) a->grip = 0.95f, a->elbow = 18.0f, a->wrist = {0.0f, -75.0f, 0.0f};
        })
        .key(0.0f, [](C& c) {
            c.hips = {0.015f, -0.09f, -0.05f};
            c.left.hand = {0.155f, 1.50f, 0.31f}, c.right.hand = {0.155f, 1.22f, 0.31f};
            c.rightLeg.foot = {0.10f, 0.28f, 0.22f}, c.leftLeg.foot = {0.10f, 0.0f, 0.18f}, c.leftLeg.pitch = 12.0f, c.rightLeg.pitch = 2.0f, c.rightLeg.knee = 14.0f, c.leftLeg.knee = 6.0f;
            c.pelvis.z = -3.0f, c.chest.z = 4.0f;
        })
        .key(0.27f, [](C& c) {
            c.hips = {-0.015f, -0.05f, -0.06f};
            c.left.hand.y = 1.36f, c.right.hand = {0.165f, 1.42f, 0.25f};
            c.rightLeg.foot.y = 0.14f, c.leftLeg.foot = {0.11f, 0.13f, 0.11f}, c.leftLeg.pitch = 20.0f;
            c.pelvis.z = 0.0f, c.chest.z = 0.0f;
        })
        .mirrored());

    // --- In the air
    put(Motion::Rise, Script("jump", 0.5f, whole, false, 0.09f)
        .key(0.0f, [](C& c) {
            c.pelvis.x = 5.0f, c.chest.x = -7.0f, c.head.x = -8.0f, c.leftLeg.free = c.rightLeg.free = 1.0f;
            c.left.hand = {0.30f, 1.24f, 0.27f}, c.right.hand = {0.34f, 0.94f, -0.12f}, c.left.grip = c.right.grip = 0.5f, c.left.elbow = 20.0f, c.right.elbow = 30.0f;
            c.leftLeg.foot = {0.09f, 0.05f, -0.10f}, c.leftLeg.pitch = 45.0f, c.rightLeg.foot = {0.09f, 0.21f, 0.12f}, c.rightLeg.pitch = 22.0f;
        })
        .key(0.45f, [](C& c) { c.left.hand = {0.38f, 1.18f, 0.15f}, c.right.hand = {0.38f, 1.08f, -0.02f}, c.leftLeg.foot = {0.09f, 0.12f, -0.14f}, c.rightLeg.foot = {0.09f, 0.25f, 0.13f}, c.chest.x = 2.0f, c.head.x = 2.0f; }));
    put(Motion::Fall, Script("falling", 0.7f, whole, true, 0.28f)
        .base([](C& c) {
            c.leftLeg.free = c.rightLeg.free = 1.0f, c.pelvis.x = 4.0f, c.spine.x = 5.0f, c.head.x = 8.0f, c.face.brows = 0.8f, c.face.mouth = 0.55f, c.face.lids = -0.3f;
            for (C::Arm* a : {&c.left, &c.right}) a->grip = 0.1f, a->elbow = 45.0f, a->wrist = {-15.0f, -70.0f, 0.0f};
        })
        .key(0.0f, [](C& c) { c.left.hand = {0.50f, 1.30f, 0.05f}, c.right.hand = {0.51f, 1.20f, 0.10f}, c.leftLeg.foot = {0.12f, 0.08f, 0.09f}, c.rightLeg.foot = {0.11f, 0.14f, -0.09f}, c.leftLeg.pitch = 16.0f, c.rightLeg.pitch = 34.0f; })
        .key(0.35f, [](C& c) { c.left.hand = {0.50f, 1.18f, 0.12f}, c.right.hand = {0.50f, 1.31f, 0.02f}, c.leftLeg.foot.z = 0.05f, c.rightLeg.foot.z = -0.05f; }));

    // --- Off their feet
    put(Motion::Sit, Script("sitting", 5.0f, whole, true, 0.4f)
        .base(sitting)
        .key(0.0f, [](C&) {})
        .key(2.5f, [](C& c) { c.chest.x += 2.0f, c.head.y = 5.0f, c.head.x -= 2.0f; }));
    put(Motion::Dangle, Script("legs over the edge", 2.6f, whole, true, 0.4f)
        .base(sitting)
        .base([](C& c) { c.leftLeg.pitch = c.rightLeg.pitch = 22.0f, c.spine.x = 10.0f, c.leftLeg.knee = c.rightLeg.knee = 4.0f; })
        .key(0.0f, [](C& c) { c.leftLeg.foot = {0.11f, 0.10f, 0.45f}, c.rightLeg.foot = {0.11f, 0.075f, 0.30f}; })
        .key(1.3f, [](C& c) { c.leftLeg.foot = {0.11f, 0.075f, 0.30f}, c.rightLeg.foot = {0.11f, 0.10f, 0.45f}; }));
    put(Motion::Lie, Script("asleep", 4.2f, whole, true, 0.5f) // stretched out; whoever draws them lays them down
        .base([](C& c) {
            c.face.lids = 1.3f, c.face.mouth = 0.16f, c.leftLeg.free = c.rightLeg.free = 1.0f, c.head.y = 14.0f, c.head.x = 6.0f, c.leftLeg.pitch = c.rightLeg.pitch = 26.0f, c.leftLeg.splay = c.rightLeg.splay = 16.0f;
            c.left.hand = {0.02f, 0.98f, 0.185f}, c.right.hand = {0.04f, 1.06f, 0.175f}, c.left.grip = c.right.grip = 0.15f, c.left.elbow = c.right.elbow = 30.0f, c.left.wrist = c.right.wrist = {5.0f, -20.0f, 0.0f};
            c.leftLeg.foot.y = 0.02f, c.leftLeg.knee = 10.0f;
        })
        .key(0.0f, [](C&) {})
        .key(1.7f, [](C& c) { c.left.hand.z += 0.016f, c.right.hand.z += 0.016f, c.chest.x = -2.0f; }));

    // --- At work. Hands: where they are on whatever is held
    put(Motion::Carry, Script("carrying", 4.0f, bodyAndArms) // something in both arms, before the belly
        .base([](C& c) {
            c.spine.x = -5.0f, c.chest.x = -4.0f, c.head.x = 5.0f, c.left.grip = c.right.grip = 0.25f, c.left.elbow = c.right.elbow = 14.0f, c.left.wrist = c.right.wrist = {24.0f, 22.0f, 0.0f};
            c.left.hand = c.right.hand = {0.205f, 0.90f, 0.33f};
            c.leftLeg.foot = c.rightLeg.foot = {0.11f, 0.0f, 0.0f};
        })
        .key(0.0f, [](C&) {})
        .key(2.0f, [](C& c) { c.left.hand.y += 0.008f, c.right.hand.y += 0.008f; }));
    all[static_cast<size_t>(Motion::Carry)].share.legs = 0.0f;
    put(Motion::Push, all[static_cast<size_t>(Motion::Carry)]); // a wagon, by its handle
    for (Clip::Key& k : all[static_cast<size_t>(Motion::Push)].keys) {
        Controls& c = k.pose;
        c.spine.x = 7.0f, c.chest.x = 5.0f, c.head.x = -9.0f;
        c.left.hand = c.right.hand = {0.22f, 0.95f, 0.36f}, c.left.grip = c.right.grip = 1.0f, c.left.elbow = c.right.elbow = 20.0f, c.left.wrist = c.right.wrist = {-20.0f, -70.0f, 0.0f};
    }
    put(Motion::Hug, all[static_cast<size_t>(Motion::Carry)]);
    for (Clip::Key& k : all[static_cast<size_t>(Motion::Hug)].keys) k.pose.left.hand = k.pose.right.hand = {0.27f, 0.99f, 0.30f};

    put(Motion::Helm, Script("at the helm", 5.0f, bodyAndArms)
        .base([](C& c) {
            c.leftLeg.foot = {0.17f, 0.0f, 0.06f}, c.rightLeg.foot = {0.17f, 0.0f, -0.06f}, c.leftLeg.splay = c.rightLeg.splay = 16.0f, c.hips.y = -0.03f, c.chest.x = -2.0f;
            c.left.hand = c.right.hand = {0.27f, 1.13f, 0.36f}, c.left.grip = c.right.grip = 0.95f, c.left.elbow = c.right.elbow = 14.0f, c.left.wrist = c.right.wrist = {0.0f, -30.0f, 0.0f};
        })
        .key(0.0f, [](C& c) { c.hips.x = 0.012f, c.head.y = 5.0f; })
        .key(2.5f, [](C& c) { c.hips.x = -0.012f, c.head.y = -6.0f; }));
    put(Motion::Ropes, Script("hauling", 1.5f, bodyAndArms) // hand over hand; the body goes back with every pull
        .base([](C& c) { c.leftLeg.foot = {0.13f, 0.0f, 0.20f}, c.rightLeg.foot = {0.13f, 0.0f, -0.17f}, c.rightLeg.splay = 28.0f, c.left.grip = c.right.grip = 1.0f, c.left.wrist = c.right.wrist = {0.0f, -50.0f, 0.0f}, c.left.elbow = c.right.elbow = 18.0f, c.head.x = -12.0f; })
        .key(0.0f, [](C& c) { c.hips = {0.0f, -0.05f, 0.05f}, c.spine.x = 7.0f, c.chest.y = -8.0f, c.left.hand = {0.05f, 1.45f, 0.36f}, c.right.hand = {0.09f, 1.08f, 0.29f}; })
        .key(0.55f, [](C& c) { c.hips = {0.0f, -0.10f, -0.07f}, c.spine.x = -7.0f, c.chest.y = 10.0f, c.left.hand = {0.08f, 1.06f, 0.25f}, c.right.hand = {0.10f, 1.02f, 0.25f}, c.face.frown = 0.7f; })
        .key(0.75f, [](C& c) { c.hips = {0.0f, -0.05f, 0.05f}, c.spine.x = 7.0f, c.chest.y = 8.0f, c.right.hand = {0.05f, 1.45f, 0.36f}, c.left.hand = {0.09f, 1.08f, 0.29f}, c.face.frown = 0.2f; })
        .key(1.30f, [](C& c) { c.hips = {0.0f, -0.10f, -0.07f}, c.spine.x = -7.0f, c.chest.y = -10.0f, c.right.hand = {0.08f, 1.06f, 0.25f}, c.left.hand = {0.10f, 1.02f, 0.25f}, c.face.frown = 0.7f; }));
    put(Motion::Capstan, Script("at the capstan", 1.5f, bodyAndArms) // leaning into the bar
        .base([](C& c) {
            c.hips = {0.0f, -0.10f, -0.03f}, c.pelvis.x = 16.0f, c.spine.x = 9.0f, c.chest.x = 6.0f, c.head.x = -22.0f, c.face.frown = 0.6f;
            c.left.hand = c.right.hand = {0.22f, 1.04f, 0.36f}, c.left.grip = c.right.grip = 1.0f, c.left.elbow = c.right.elbow = 22.0f, c.left.wrist = c.right.wrist = {-20.0f, -70.0f, 0.0f};
        })
        .key(0.0f, [](C& c) { c.leftLeg.foot = {0.11f, 0.0f, 0.12f}, c.rightLeg.foot = {0.11f, 0.0f, -0.28f}, c.rightLeg.pitch = 32.0f, c.leftLeg.pitch = 0.0f; })
        .key(0.375f, [](C& c) { c.hips.y = -0.08f, c.leftLeg.foot.z = -0.08f, c.rightLeg.foot = {0.11f, 0.07f, -0.02f}, c.rightLeg.pitch = 14.0f; })
        .mirrored());
    put(Motion::Pump, Script("pumping", 1.1f, bodyAndArms)
        .base([](C& c) { c.left.grip = c.right.grip = 1.0f, c.left.wrist = c.right.wrist = {0.0f, -80.0f, 0.0f}, c.left.elbow = c.right.elbow = 26.0f; })
        .key(0.0f, [](C& c) { squat(c, 0.03f, 6.0f), c.left.hand = c.right.hand = {0.09f, 1.22f, 0.33f}, c.leftLeg.foot.z = 0.12f, c.rightLeg.foot.z = -0.14f; })
        .key(0.55f, [](C& c) { squat(c, 0.13f, 40.0f), c.left.hand = c.right.hand = {0.09f, 0.98f, 0.36f}, c.leftLeg.foot.z = 0.12f, c.rightLeg.foot.z = -0.14f; }));
    // The shovel runs from the right hand, on top, to the left one half way down
    put(Motion::Dig, Script("digging", 0.85f, bodyAndArms)
        .base([](C& c) { c.left.grip = c.right.grip = 1.0f, c.leftLeg.splay = 14.0f, c.rightLeg.splay = 24.0f; })
        .key(0.0f, [](C& c) { squat(c, 0.05f, 16.0f), c.leftLeg.foot.z = 0.20f, c.rightLeg.foot.z = -0.14f, c.right.hand = {0.10f, 1.13f, 0.17f}, c.left.hand = {0.06f, 0.86f, 0.42f}, c.chest.y = -10.0f; })
        .key(0.35f, [](C& c) { squat(c, 0.03f, 6.0f), c.leftLeg.foot.z = 0.20f, c.rightLeg.foot.z = -0.14f, c.right.hand = {0.13f, 1.27f, 0.13f}, c.left.hand = {0.08f, 0.98f, 0.36f}, c.chest.y = -16.0f; })
        .key(0.55f, [](C& c) { squat(c, 0.16f, 44.0f), c.leftLeg.foot.z = 0.20f, c.rightLeg.foot.z = -0.14f, c.right.hand = {0.06f, 1.06f, 0.24f}, c.left.hand = {0.04f, 0.76f, 0.40f}, c.chest.y = -4.0f, c.face.frown = 0.6f; })
        .key(0.70f, [](C& c) { squat(c, 0.12f, 34.0f), c.leftLeg.foot.z = 0.20f, c.rightLeg.foot.z = -0.14f, c.right.hand = {0.09f, 1.00f, 0.13f}, c.left.hand = {0.06f, 0.86f, 0.42f}, c.chest.y = 8.0f, c.face.frown = 0.2f; }));
    put(Motion::HammerRest, Script("with a hammer", 3.0f, right)
        .base([](C& c) { c.right.grip = 1.0f, c.right.hand = {0.225f, 0.70f, 0.10f}, c.right.wrist = {0.0f, 0.0f, 10.0f}; })
        .key(0.0f, [](C&) {})
        .key(1.5f, [](C& c) { c.right.hand.y += 0.005f; }));
    put(Motion::Hammer, Script("hammering", 0.5f, upper, true, 0.12f)
        .base([](C& c) { c.right.grip = 1.0f, c.left.hand = {0.10f, 1.04f, 0.38f}, c.left.grip = 0.6f, c.left.elbow = 10.0f, c.head.x = 6.0f, c.face.frown = 0.5f; })
        .key(0.0f, [](C& c) { c.right.hand = {0.12f, 1.10f, 0.36f}, c.right.wrist.z = -22.0f, c.chest.y = 5.0f, c.chest.x = 4.0f; })
        .key(0.08f, [](C& c) { c.right.hand = {0.13f, 1.12f, 0.35f}, c.right.wrist.z = -12.0f; })
        .key(0.30f, [](C& c) { c.right.hand = {0.24f, 1.37f, 0.16f}, c.right.wrist.z = 34.0f, c.chest.y = -12.0f, c.chest.x = -3.0f; })
        .key(0.38f, [](C& c) { c.right.hand = {0.24f, 1.36f, 0.18f}, c.right.wrist.z = 38.0f; }));
    put(Motion::BucketRest, Script("with a bucket", 3.0f, right) // hangs from the hand
        .base([](C& c) { c.right.grip = 1.0f, c.right.hand = {0.265f, 0.665f, 0.05f}, c.right.shrug = -0.012f; })
        .key(0.0f, [](C&) {})
        .key(1.5f, [](C& c) { c.right.hand.x += 0.004f; }));
    put(Motion::Bucket, Script("bailing", 0.7f, bodyAndArms, false, 0.10f)
        .base([](C& c) { c.left.grip = c.right.grip = 0.9f, c.leftLeg.foot.z = 0.14f, c.rightLeg.foot.z = -0.10f; })
        .key(0.0f, [](C& c) { squat(c, 0.12f, 34.0f), c.right.hand = {0.10f, 0.86f, 0.28f}, c.left.hand = {0.09f, 0.78f, 0.30f}, c.leftLeg.foot.z = 0.14f, c.rightLeg.foot.z = -0.10f; })
        .key(0.28f, [](C& c) { squat(c, 0.03f, -6.0f), c.right.hand = {0.10f, 1.24f, 0.42f}, c.left.hand = {0.09f, 1.14f, 0.44f}, c.leftLeg.foot.z = 0.14f, c.rightLeg.foot.z = -0.10f; })
        .key(0.70f, [](C& c) { squat(c, 0.0f, 0.0f), c.right.hand = {0.20f, 0.90f, 0.26f}, c.left.hand = {0.18f, 0.90f, 0.26f}; }));
    put(Motion::SpyglassRest, Script("with a spyglass", 3.0f, right)
        .base([](C& c) { c.right.grip = 0.95f, c.right.hand = {0.16f, 0.99f, 0.27f}, c.right.wrist = {10.0f, -20.0f, 0.0f}, c.right.elbow = 4.0f; })
        .key(0.0f, [](C&) {})
        .key(1.5f, [](C& c) { c.right.hand.y += 0.006f; }));
    put(Motion::Spyglass, Script("looking through a spyglass", 4.0f, upper) // the left hand further along it
        .base([](C& c) {
            c.right.grip = c.left.grip = 0.8f, c.right.hand = {0.045f, 1.44f, 0.235f}, c.left.hand = {-0.03f, 1.425f, 0.40f}, c.right.elbow = 38.0f, c.left.elbow = 26.0f, c.right.wrist = {10.0f, -10.0f, -30.0f}, c.left.wrist = {0.0f, 70.0f, 0.0f};
            c.head.x = 2.0f, c.head.z = 3.0f, c.face.frown = 0.4f, c.face.lids = 0.35f, c.hips.y = -0.01f, c.chest.y = 6.0f, c.head.y = -5.0f;
        })
        .key(0.0f, [](C&) {})
        .key(2.0f, [](C& c) { c.chest.x = -1.0f, c.right.hand.y += 0.003f, c.left.hand.y += 0.003f; }));
    put(Motion::ReadMap, Script("reading a map", 5.0f, upper)
        .base([](C& c) { c.left.hand = c.right.hand = {0.175f, 1.075f, 0.36f}, c.left.grip = c.right.grip = 0.85f, c.left.wrist = c.right.wrist = {10.0f, 20.0f, 0.0f}, c.left.elbow = c.right.elbow = 8.0f, c.neck.x = 9.0f, c.head.x = 13.0f, c.face.gazeY = -14.0f, c.face.frown = 0.3f; })
        .key(0.0f, [](C& c) { c.head.y = 7.0f, c.face.gazeX = 5.0f; })
        .key(2.2f, [](C& c) { c.head.y = -6.0f, c.face.gazeX = -5.0f; })
        .key(3.0f, [](C& c) { c.head.y = -7.0f, c.left.hand.y += 0.008f; }));

    // --- Weapons. A blade goes where the thumb points: wrist.z < 0 lowers its point forward, > 0 lays it back
    const auto sword = [](C& c) { c.right.grip = 1.0f, c.right.hand = {0.225f, 0.98f, 0.27f}, c.right.wrist = {0.0f, 0.0f, -26.0f}, c.right.elbow = 8.0f; };
    const auto relaxed = [](C& c) { c.right.hand.y += 0.008f; };
    put(Motion::SwordRest, Script("with a sword", 3.0f, right).base(sword).key(0.0f, [](C&) {}).key(1.5f, relaxed));
    put(Motion::SwordGuard, Script("on guard", 3.0f, upper, true, 0.09f) // the blade across, the body behind it
        .base([](C& c) { c.right.grip = 1.0f, c.right.hand = {0.16f, 1.24f, 0.42f}, c.right.wrist = {0.0f, -52.0f, 6.0f}, c.right.elbow = 22.0f, c.left.hand = {0.22f, 1.08f, 0.10f}, c.left.grip = 0.7f, c.chest.y = 14.0f, c.spine.x = 5.0f, c.head.y = -12.0f, c.face.frown = 0.6f; })
        .key(0.0f, [](C&) {})
        .key(1.5f, [](C& c) { c.right.hand.y += 0.012f, c.left.hand.y += 0.01f; }));
    const auto counter = [](C& c) { c.left.grip = 0.6f, c.left.hand = {0.27f, 0.98f, 0.02f}, c.left.elbow = 12.0f; }; // the other arm keeps the balance
    put(Motion::SwordCut, Script("cutting", 1.0f, upper, false, 0.05f) // from high on the right down to the left
        .base(sword).base(counter)
        .key(0.0f, [](C&) {})
        .key(0.20f, [](C& c) { c.right.hand = {0.36f, 1.46f, 0.02f}, c.right.wrist = {0.0f, 30.0f, 34.0f}, c.chest.y = -26.0f, c.spine.y = -12.0f, c.chest.x = -4.0f, c.head.y = 26.0f, c.face.frown = 0.8f; })
        .key(0.38f, [](C& c) { c.right.hand = {0.08f, 1.22f, 0.56f}, c.right.wrist = {0.0f, 30.0f, -62.0f}, c.chest.y = 10.0f, c.spine.y = 5.0f, c.chest.x = 6.0f, c.head.y = -8.0f, c.left.hand = {0.36f, 1.02f, -0.12f}, c.face.mouth = 0.4f; })
        .key(0.55f, [](C& c) { c.right.hand = {-0.18f, 0.94f, 0.38f}, c.right.wrist = {0.0f, 40.0f, -70.0f}, c.chest.y = 30.0f, c.spine.y = 14.0f, c.spine.x = 8.0f, c.head.y = -34.0f; })
        .key(1.0f, [&](C& c) { c = C{}, sword(c), counter(c); }));
    put(Motion::SwordBackCut, Script("cutting back", 1.0f, upper, false, 0.05f) // and from the left out again
        .base(sword).base(counter)
        .key(0.0f, [](C&) {})
        .key(0.20f, [](C& c) { c.right.hand = {-0.16f, 1.32f, 0.26f}, c.right.wrist = {0.0f, -60.0f, 30.0f}, c.chest.y = 30.0f, c.spine.y = 12.0f, c.head.y = -30.0f, c.face.frown = 0.8f; })
        .key(0.38f, [](C& c) { c.right.hand = {0.12f, 1.24f, 0.56f}, c.right.wrist = {0.0f, -60.0f, -58.0f}, c.chest.y = -4.0f, c.spine.y = -2.0f, c.head.y = 5.0f, c.left.hand = {0.34f, 0.96f, 0.08f}, c.face.mouth = 0.4f; })
        .key(0.55f, [](C& c) { c.right.hand = {0.46f, 1.12f, 0.24f}, c.right.wrist = {0.0f, -50.0f, -60.0f}, c.chest.y = -28.0f, c.spine.y = -12.0f, c.head.y = 28.0f; })
        .key(1.0f, [&](C& c) { c = C{}, sword(c), counter(c); }));
    put(Motion::SwordChop, Script("chopping", 1.0f, upper, false, 0.05f) // straight down
        .base(sword).base(counter)
        .key(0.0f, [](C&) {})
        .key(0.22f, [](C& c) { c.right.hand = {0.14f, 1.72f, 0.02f}, c.right.wrist = {0.0f, 0.0f, 42.0f}, c.chest.x = -10.0f, c.spine.x = -5.0f, c.head.x = 8.0f, c.face.frown = 0.8f; })
        .key(0.38f, [](C& c) { c.right.hand = {0.07f, 1.26f, 0.56f}, c.right.wrist = {0.0f, 0.0f, -55.0f}, c.chest.x = 10.0f, c.spine.x = 8.0f, c.head.x = -8.0f, c.left.hand = {0.30f, 1.04f, -0.10f}, c.face.mouth = 0.5f; })
        .key(0.55f, [](C& c) { c.right.hand = {0.07f, 0.86f, 0.42f}, c.right.wrist = {0.0f, 0.0f, -66.0f}, c.chest.x = 18.0f, c.spine.x = 12.0f, c.head.x = -20.0f; })
        .key(1.0f, [&](C& c) { c = C{}, sword(c), counter(c); }));

    const auto rapier = [](C& c) { c.right.grip = 1.0f, c.right.hand = {0.17f, 1.06f, 0.34f}, c.right.wrist = {0.0f, 10.0f, -58.0f}, c.right.elbow = 6.0f, c.chest.y = -8.0f; };
    const auto behind = [](C& c) { c.left.hand = {0.26f, 1.20f, -0.16f}, c.left.grip = 0.3f, c.left.elbow = 35.0f; }; // as fencers do
    put(Motion::RapierRest, Script("with a rapier", 2.4f, right).base(rapier).key(0.0f, [](C&) {}).key(1.2f, [](C& c) { c.right.hand += vec3(-0.01f, 0.014f, 0.01f), c.right.wrist.z += 3.0f; }));
    put(Motion::RapierThrust, Script("thrusting", 1.0f, upper, false, 0.05f)
        .base(rapier).base(behind)
        .key(0.0f, [](C&) {})
        .key(0.18f, [](C& c) { c.right.hand = {0.22f, 1.16f, 0.10f}, c.right.wrist.z = -78.0f, c.chest.y = -24.0f, c.spine.y = -10.0f, c.head.y = 28.0f, c.face.frown = 0.8f; })
        .key(0.38f, [](C& c) { c.right.hand = {0.05f, 1.33f, 0.70f}, c.right.wrist.z = -88.0f, c.chest.y = 24.0f, c.spine.y = 12.0f, c.spine.x = 14.0f, c.head.y = -30.0f, c.head.x = -10.0f, c.left.hand = {0.34f, 1.10f, -0.36f}, c.face.mouth = 0.4f; })
        .key(0.52f, [](C& c) { c.right.hand.z = 0.68f; })
        .key(1.0f, [&](C& c) { c = C{}, rapier(c), behind(c); }));

    // Both hands on the grip: the left one below the right, whichever way it goes
    const auto great = [](C& c) { c.left.grip = c.right.grip = 1.0f, c.right.hand = {0.13f, 1.02f, 0.30f}, c.left.hand = {0.00f, 0.88f, 0.25f}, c.left.elbow = c.right.elbow = 16.0f, c.chest.y = 6.0f, c.right.wrist = c.left.wrist = {0.0f, 0.0f, -10.0f}; };
    put(Motion::GreatswordRest, Script("with a greatsword", 3.4f, upper).base(great).key(0.0f, [](C&) {}).key(1.7f, [](C& c) { c.right.hand.y += 0.010f, c.left.hand.y += 0.010f; }));
    put(Motion::GreatswordGuard, Script("behind a greatsword", 3.0f, upper, true, 0.12f)
        .base([](C& c) { c.left.grip = c.right.grip = 1.0f, c.right.hand = {0.10f, 1.30f, 0.42f}, c.left.hand = {-0.02f, 1.13f, 0.42f}, c.left.elbow = c.right.elbow = 30.0f, c.spine.x = 6.0f, c.face.frown = 0.6f; })
        .key(0.0f, [](C&) {})
        .key(1.5f, [](C& c) { c.right.hand.y += 0.012f, c.left.hand.y += 0.012f; }));
    put(Motion::GreatswordSweep, Script("sweeping", 1.0f, upper, false, 0.06f)
        .base(great)
        .key(0.0f, [](C&) {})
        .key(0.24f, [](C& c) { c.right.hand = {0.38f, 1.18f, 0.04f}, c.left.hand = {-0.20f, 1.10f, 0.16f}, c.chest.y = -34.0f, c.spine.y = -20.0f, c.head.y = 44.0f, c.face.frown = 1.0f; })
        .key(0.38f, [](C& c) { c.right.hand = {0.12f, 1.12f, 0.54f}, c.left.hand = {-0.08f, 1.08f, 0.37f}, c.chest.y = 2.0f, c.spine.y = 0.0f, c.head.y = 0.0f, c.spine.x = 8.0f, c.face.mouth = 0.6f; })
        .key(0.56f, [](C& c) { c.right.hand = {-0.24f, 1.10f, 0.36f}, c.left.hand = {0.12f, 1.06f, 0.24f}, c.chest.y = 38.0f, c.spine.y = 22.0f, c.head.y = -44.0f; })
        .key(1.0f, [&](C& c) { c = C{}, great(c); }));
    put(Motion::GreatswordChop, Script("splitting", 1.0f, upper, false, 0.06f)
        .base(great)
        .key(0.0f, [](C&) {})
        .key(0.24f, [](C& c) { c.right.hand = {0.06f, 1.74f, 0.02f}, c.left.hand = {0.04f, 1.70f, 0.18f}, c.chest.x = -14.0f, c.spine.x = -8.0f, c.head.x = 14.0f, c.face.frown = 1.0f; })
        .key(0.38f, [](C& c) { c.right.hand = {0.04f, 1.30f, 0.56f}, c.left.hand = {0.02f, 1.20f, 0.42f}, c.chest.x = 12.0f, c.spine.x = 10.0f, c.head.x = -10.0f, c.face.mouth = 0.6f; })
        .key(0.56f, [](C& c) { c.right.hand = {0.04f, 0.80f, 0.44f}, c.left.hand = {0.02f, 0.86f, 0.28f}, c.chest.x = 26.0f, c.spine.x = 18.0f, c.head.x = -30.0f; })
        .key(1.0f, [&](C& c) { c = C{}, great(c); }));

    // Firearms. While they aim the hands are held where the sights need them (PeopleView.cpp)
    put(Motion::PistolRest, Script("with a pistol", 3.0f, right) // the muzzle up beside the shoulder
        .base([](C& c) { c.right.grip = 0.9f, c.right.hand = {0.20f, 1.10f, 0.24f}, c.right.wrist = {0.0f, 0.0f, 18.0f}, c.right.elbow = 6.0f; })
        .key(0.0f, [](C&) {})
        .key(1.5f, relaxed));
    const auto levelled = [](C& c) { c.right.grip = 0.9f, c.right.hand = {0.05f, 1.42f, 0.60f}, c.right.elbow = 12.0f, c.left.hand = {0.25f, 0.96f, -0.02f}, c.left.grip = 0.7f, c.chest.y = 16.0f, c.head.y = -14.0f, c.face.frown = 0.5f, c.face.lids = 0.25f; };
    put(Motion::PistolAim, Script("aiming a pistol", 3.0f, upper, true, 0.10f).base(levelled).key(0.0f, [](C&) {}).key(1.5f, [](C& c) { c.right.hand.y += 0.005f; }));
    put(Motion::PistolFire, Script("firing a pistol", 1.0f, upper, false, 0.03f)
        .base(levelled)
        .key(0.0f, [](C&) {})
        .key(0.14f, [](C& c) { c.right.hand = {0.08f, 1.58f, 0.46f}, c.chest.x = -5.0f, c.face.lids = 0.9f, c.head.x = -4.0f; })
        .key(0.45f, [](C& c) { c.right.hand = {0.06f, 1.46f, 0.55f}, c.chest.x = -1.0f, c.face.lids = 0.2f; })
        .key(1.0f, [&](C& c) { c = C{}, levelled(c); }));
    put(Motion::PistolLoad, Script("loading a pistol", 1.0f, upper, false, 0.14f) // powder and ball from the belt, down the barrel, and rammed home
        .base([](C& c) { c.right.grip = 0.9f, c.right.hand = {0.07f, 1.04f, 0.30f}, c.right.wrist = {0.0f, 0.0f, 0.0f}, c.right.elbow = 14.0f, c.left.grip = 0.85f, c.neck.x = 9.0f, c.head.x = 14.0f, c.face.gazeY = -14.0f, c.face.frown = 0.3f; })
        .key(0.0f, [](C& c) { c.left.hand = {0.19f, 0.86f, 0.13f}; })
        .key(0.20f, [](C& c) { c.left.hand = {-0.01f, 1.38f, 0.33f}, c.left.elbow = 20.0f; })
        .key(0.32f, [](C& c) { c.left.hand.y = 1.34f; })
        .key(0.45f, [](C& c) { c.left.hand.y = 1.44f; })
        .key(0.55f, [](C& c) { c.left.hand.y = 1.26f; })
        .key(0.65f, [](C& c) { c.left.hand.y = 1.44f; })
        .key(0.75f, [](C& c) { c.left.hand.y = 1.25f; })
        .key(0.90f, [](C& c) { c.left.hand = {0.04f, 1.10f, 0.33f}, c.head.x = 6.0f; }) // cocks it
        .key(1.0f, [](C& c) { c.left.hand = {0.20f, 0.98f, 0.18f}, c.head.x = 0.0f, c.neck.x = 0.0f, c.face.gazeY = 0.0f; }));
    put(Motion::MusketRest, Script("with a musket", 3.6f, upper) // across the body
        .base([](C& c) { c.right.grip = 0.9f, c.left.grip = 0.85f, c.right.hand = {0.17f, 0.95f, 0.21f}, c.left.hand = {0.13f, 1.20f, 0.29f}, c.right.elbow = 12.0f, c.left.elbow = 10.0f, c.left.wrist = {0.0f, 50.0f, 0.0f}; })
        .key(0.0f, [](C&) {})
        .key(1.8f, [](C& c) { c.right.hand.y += 0.007f, c.left.hand.y += 0.007f; }));
    const auto shouldered = [](C& c) {
        c.right.grip = 0.9f, c.left.grip = 0.8f, c.right.hand = {0.105f, 1.36f, 0.24f}, c.left.hand = {-0.065f, 1.36f, 0.56f}, c.right.elbow = 48.0f, c.left.elbow = 8.0f, c.left.wrist = {0.0f, 70.0f, 0.0f};
        c.chest.y = -18.0f, c.head.y = 14.0f, c.head.z = 9.0f, c.neck.z = 5.0f, c.head.x = 5.0f, c.face.frown = 0.5f, c.face.lids = 0.3f;
    };
    put(Motion::MusketAim, Script("aiming a musket", 3.4f, upper, true, 0.12f).base(shouldered).key(0.0f, [](C&) {}).key(1.7f, [](C& c) { c.right.hand.y += 0.004f, c.left.hand.y += 0.004f; }));
    put(Motion::MusketFire, Script("firing a musket", 1.0f, upper, false, 0.03f)
        .base(shouldered)
        .key(0.0f, [](C&) {})
        .key(0.13f, [](C& c) { c.right.hand += vec3(0.02f, 0.03f, -0.09f), c.left.hand += vec3(0.02f, 0.09f, -0.08f), c.chest.x = -8.0f, c.spine.x = -4.0f, c.chest.y = -26.0f, c.face.lids = 1.0f; })
        .key(0.50f, [&](C& c) { c = C{}, shouldered(c); c.left.hand.y += 0.01f; })
        .key(1.0f, [&](C& c) { c = C{}, shouldered(c); }));
    put(Motion::MusketLoad, Script("loading a musket", 1.0f, upper, false, 0.16f) // stood upright before them, the ramrod going up and down
        .base([](C& c) { c.left.grip = 0.9f, c.left.hand = {0.05f, 1.10f, 0.34f}, c.left.elbow = 16.0f, c.right.grip = 0.85f, c.right.elbow = 18.0f, c.neck.x = 7.0f, c.head.x = 9.0f, c.face.frown = 0.3f, c.face.gazeY = -10.0f; })
        .key(0.0f, [](C& c) { c.right.hand = {0.20f, 0.86f, 0.14f}; })
        .key(0.18f, [](C& c) { c.right.hand = {0.00f, 1.50f, 0.36f}; })
        .key(0.30f, [](C& c) { c.right.hand.y = 1.46f; })
        .key(0.42f, [](C& c) { c.right.hand.y = 1.66f; })
        .key(0.52f, [](C& c) { c.right.hand.y = 1.42f; })
        .key(0.62f, [](C& c) { c.right.hand.y = 1.66f; })
        .key(0.72f, [](C& c) { c.right.hand.y = 1.41f; })
        .key(0.88f, [](C& c) { c.right.hand = {0.10f, 0.98f, 0.33f}, c.head.x = 4.0f; })
        .key(1.0f, [](C& c) { c.right.hand = {0.13f, 0.95f, 0.26f}, c.left.hand = {0.10f, 1.18f, 0.32f}, c.head.x = 0.0f, c.neck.x = 0.0f; }));

    // A bow stands in the left fist; the right hand has the string
    put(Motion::BowRest, Script("with a bow", 3.2f, arms)
        .base([](C& c) { c.left.grip = 0.95f, c.left.hand = {0.25f, 0.86f, 0.22f}, c.left.wrist = {0.0f, 0.0f, 14.0f}, c.left.elbow = 8.0f, c.right.hand = {0.22f, 0.80f, 0.14f}, c.right.grip = 0.6f; })
        .key(0.0f, [](C&) {})
        .key(1.6f, [](C& c) { c.left.hand.y += 0.007f, c.right.hand.y += 0.005f; }));
    const auto stance = [](C& c) { c.left.grip = 0.95f, c.left.elbow = 20.0f, c.right.grip = 0.75f, c.right.elbow = 55.0f, c.face.frown = 0.5f, c.face.lids = 0.2f; };
    put(Motion::BowDraw, Script("drawing a bow", 1.0f, upper, false, 0.10f) // the shoulders open as the string comes back to the cheek
        .base(stance)
        .key(0.0f, [](C& c) { c.left.hand = {0.02f, 1.30f, 0.56f}, c.right.hand = {0.02f, 1.28f, 0.42f}, c.chest.y = -8.0f, c.head.y = 6.0f; })
        .key(1.0f, [](C& c) { c.left.hand = {-0.02f, 1.42f, 0.66f}, c.right.hand = {0.10f, 1.42f, 0.10f}, c.chest.y = -34.0f, c.spine.y = -10.0f, c.head.y = 40.0f, c.head.z = 5.0f, c.chest.x = -3.0f; }));
    put(Motion::BowLoose, Script("loosing", 1.0f, upper, false, 0.03f)
        .base(stance)
        .key(0.0f, [](C& c) { c.left.hand = {-0.02f, 1.42f, 0.66f}, c.right.hand = {0.14f, 1.42f, 0.02f}, c.right.grip = 0.15f, c.chest.y = -36.0f, c.spine.y = -10.0f, c.head.y = 41.0f; })
        .key(0.30f, [](C& c) { c.left.hand = {0.00f, 1.36f, 0.66f}, c.right.hand = {0.24f, 1.36f, -0.08f}, c.right.grip = 0.05f; })
        .key(1.0f, [](C& c) { c.left.hand = {0.12f, 1.14f, 0.46f}, c.right.hand = {0.22f, 0.98f, 0.16f}, c.right.grip = 0.4f, c.chest.y = -10.0f, c.spine.y = 0.0f, c.head.y = 8.0f; }));

    put(Motion::Lantern, Script("with a lantern", 3.2f, right) // held up beside the face
        .base([](C& c) { c.right.grip = 1.0f, c.right.elbow = 14.0f, c.right.wrist = {0.0f, -70.0f, 0.0f}; })
        .key(0.0f, [](C& c) { c.right.hand = {0.27f, 1.20f, 0.33f}; })
        .key(1.6f, [](C& c) { c.right.hand = {0.275f, 1.215f, 0.325f}; }));
    // The broom stands on the floor in front: right hand on top, left one below
    put(Motion::Broom, Script("sweeping", 1.35f, bodyAndArms)
        .base([](C& c) { c.left.grip = c.right.grip = 1.0f, c.neck.x = 8.0f, c.head.x = 10.0f; })
        .key(0.0f, [](C& c) { squat(c, 0.03f, 16.0f), c.chest.y = 16.0f, c.pelvis.y = 5.0f, c.right.hand = {0.05f, 1.17f, 0.25f}, c.left.hand = {0.12f, 0.93f, 0.33f}, c.leftLeg.foot.z = 0.10f, c.rightLeg.foot.z = -0.08f; })
        .key(0.62f, [](C& c) { squat(c, 0.05f, 20.0f), c.chest.y = -18.0f, c.pelvis.y = -5.0f, c.right.hand = {0.10f, 1.12f, 0.26f}, c.left.hand = {-0.02f, 0.88f, 0.36f}, c.leftLeg.foot.z = 0.10f, c.rightLeg.foot.z = -0.08f; })
        .key(0.95f, [](C& c) { c.right.hand.y += 0.05f, c.left.hand.y += 0.06f, c.chest.y = 2.0f; }));
    put(Motion::WateringCan, Script("watering", 4.0f, bodyAndArms)
        .base([](C& c) { c.right.grip = 1.0f, c.right.wrist = {0.0f, -10.0f, 0.0f}, c.left.hand = {0.24f, 0.80f, -0.02f}; })
        .key(0.0f, [](C& c) { squat(c, 0.05f, 18.0f), c.right.hand = {0.15f, 0.90f, 0.33f}, c.right.wrist.z = -14.0f, c.head.x = 9.0f, c.chest.y = 9.0f; })
        .key(2.0f, [](C& c) { c.right.hand.x = 0.21f, c.chest.y = 1.0f, c.right.hand.z = 0.35f; }));
    put(Motion::Fishing, Script("fishing", 6.0f, upper)
        .base([](C& c) { c.right.grip = c.left.grip = 1.0f, c.right.hand = {0.09f, 0.98f, 0.27f}, c.left.hand = {0.02f, 0.93f, 0.15f}, c.right.wrist = {0.0f, 0.0f, -12.0f}, c.left.elbow = 8.0f, c.head.x = 7.0f; })
        .key(0.0f, [](C&) {})
        .key(2.6f, [](C& c) { c.right.hand.y += 0.012f; })
        .key(3.1f, [](C& c) { c.right.hand.y += 0.05f, c.right.wrist.z = 4.0f, c.chest.x = -4.0f, c.face.brows = 0.6f; }) // a bite?
        .key(3.7f, [](C& c) { c.right.hand.y -= 0.062f, c.right.wrist.z = -12.0f, c.chest.x = 0.0f, c.face.brows = 0.0f; }));
    const auto angling = [](C& c) { c.right.grip = c.left.grip = 1.0f, c.right.hand = {0.09f, 0.98f, 0.27f}, c.left.hand = {0.02f, 0.93f, 0.15f}, c.right.wrist = {0.0f, 0.0f, -12.0f}, c.left.elbow = 8.0f; };
    put(Motion::Cast, Script("casting", 1.0f, upper, true, 0.12f) // drawn back until 0.55, then let go
        .base(angling)
        .key(0.0f, [](C&) {})
        .key(0.55f, [](C& c) { c.right.hand = {0.24f, 1.40f, 0.02f}, c.left.hand = {-0.02f, 1.22f, 0.20f}, c.right.elbow = 40.0f, c.chest = {-7.0f, -16.0f, 0.0f}, c.spine.x = -5.0f, c.head.y = 12.0f, c.face.brows = 0.4f; })
        .key(0.70f, [](C& c) { c.right.hand = {0.07f, 1.16f, 0.45f}, c.left.hand = {0.02f, 1.02f, 0.30f}, c.right.elbow = 5.0f, c.chest = {10.0f, 8.0f, 0.0f}, c.spine.x = 6.0f, c.head.y = -4.0f; }));
    put(Motion::Reel, Script("winding the reel", 0.62f, upper)
        .base(angling)
        .base([](C& c) { c.right.hand = {0.07f, 1.04f, 0.25f}, c.chest.x = -5.0f, c.spine.x = -4.0f, c.left.elbow = 22.0f, c.face.brows = -0.2f, c.face.mouth = 0.1f; })
        .key(0.0f, [](C& c) { c.left.hand = {0.02f, 1.06f, 0.35f}; })
        .key(0.155f, [](C& c) { c.left.hand = {0.02f, 1.02f, 0.39f}; })
        .key(0.31f, [](C& c) { c.left.hand = {0.02f, 0.98f, 0.35f}; })
        .key(0.465f, [](C& c) { c.left.hand = {0.02f, 1.02f, 0.31f}; }));
    put(Motion::Drink, Script("drinking", 7.5f, rightAndHead)
        .base([](C& c) { c.right.grip = 0.95f, c.right.hand = {0.17f, 0.98f, 0.29f}, c.right.wrist = {0.0f, 0.0f, -4.0f}; })
        .key(0.0f, [](C&) {})
        .key(4.2f, [](C& c) { c.right.hand.y += 0.01f; })
        .key(5.0f, [](C& c) { c.right.hand = {0.075f, 1.32f, 0.23f}, c.right.elbow = 30.0f, c.right.wrist.z = 22.0f, c.head.x = -8.0f, c.face.mouth = 0.3f, c.face.lids = 0.3f; })
        .key(5.8f, [](C& c) { c.right.hand = {0.07f, 1.35f, 0.225f}, c.right.wrist.z = 46.0f, c.head.x = -20.0f, c.face.lids = 0.75f; })
        .key(6.6f, [](C& c) { c.right.hand = {0.15f, 1.06f, 0.29f}, c.right.elbow = 0.0f, c.right.wrist.z = 0.0f, c.head.x = 0.0f, c.face.mouth = 0.0f, c.face.lids = 0.0f; }));
    put(Motion::Basket, Script("with a basket", 3.0f, right) // over the forearm
        .base([](C& c) { c.right.grip = 0.9f, c.right.hand = {0.23f, 0.95f, 0.22f}, c.right.wrist = {0.0f, -60.0f, 0.0f}; })
        .key(0.0f, [](C&) {})
        .key(1.5f, [](C& c) { c.right.hand.y += 0.006f; }));
    put(Motion::Talk, Script("talking", 6.4f, upper)
        .base([](C& c) { c.left.grip = c.right.grip = 0.15f; })
        .key(0.0f, [](C& c) { c.left.hand = {0.20f, 0.96f, 0.23f}, c.right.hand = {0.16f, 0.98f, 0.25f}, c.left.wrist = c.right.wrist = {0.0f, 40.0f, 0.0f}; })
        .key(0.9f, [](C& c) { c.right.hand = {0.30f, 1.13f, 0.33f}, c.right.wrist = {-10.0f, 75.0f, 0.0f}, c.head = {4.0f, -6.0f, 3.0f}, c.face.brows = 0.7f, c.chest.y = -4.0f; })
        .key(1.5f, [](C& c) { c.right.hand = {0.27f, 1.06f, 0.33f}, c.head.x = -2.0f; })
        .key(2.4f, [](C& c) { c.right.hand = {0.14f, 1.02f, 0.27f}, c.right.wrist = {0.0f, 20.0f, 0.0f}, c.left.hand = {0.30f, 1.10f, 0.31f}, c.left.wrist = {-10.0f, 70.0f, 0.0f}, c.head = {5.0f, 6.0f, -4.0f}, c.face.brows = 0.1f, c.chest.y = 5.0f; })
        .key(3.3f, [](C& c) { c.left.hand = {0.19f, 0.99f, 0.25f}, c.right.hand = {0.18f, 1.00f, 0.26f}, c.head = {-3.0f, 0.0f, 0.0f}, c.face.brows = 0.8f; })
        .key(4.1f, [](C& c) { c.left.hand = {0.33f, 1.17f, 0.27f}, c.right.hand = {0.33f, 1.18f, 0.27f}, c.left.wrist = c.right.wrist = {-20.0f, 95.0f, 0.0f}, c.left.shrug = c.right.shrug = 0.03f, c.head = {2.0f, 0.0f, 6.0f}, c.chest.y = 0.0f; })
        .key(5.0f, [](C& c) { c.left.hand = {0.17f, 0.97f, 0.24f}, c.right.hand = {0.15f, 0.96f, 0.25f}, c.left.wrist = c.right.wrist = {0.0f, 40.0f, 0.0f}, c.left.shrug = c.right.shrug = 0.0f, c.head = {4.0f, 3.0f, 0.0f}, c.face.brows = 0.2f; }));
    put(Motion::Listen, Script("listening", 5.2f, upper)
        .base([](C& c) { c.left.hand = {0.02f, 0.90f, 0.20f}, c.right.hand = {0.04f, 0.93f, 0.215f}, c.left.grip = 0.6f, c.right.grip = 0.45f, c.left.wrist = c.right.wrist = {10.0f, -20.0f, 0.0f}, c.head.z = 4.0f; })
        .key(0.0f, [](C&) {})
        .key(1.5f, [](C& c) { c.head.x = 8.0f; })
        .key(1.85f, [](C& c) { c.head.x = -2.0f; })
        .key(2.2f, [](C& c) { c.head.x = 6.0f, c.face.brows = 0.4f; })
        .key(3.4f, [](C& c) { c.head.x = 0.0f, c.head.z = -3.0f, c.face.brows = 0.0f; }));
    put(Motion::Wave, Script("waving", 0.72f, rightAndHead)
        .base([](C& c) { c.right.grip = 0.02f, c.right.elbow = 10.0f, c.right.wrist = {0.0f, -80.0f, 0.0f}, c.face.brows = 0.8f, c.face.mouth = 0.7f; })
        .key(0.0f, [](C& c) { c.right.hand = {0.27f, 1.56f, 0.12f}, c.chest.z = -3.0f; })
        .key(0.36f, [](C& c) { c.right.hand = {0.43f, 1.53f, 0.10f}; }));
    put(Motion::Stir, Script("at work", 1.3f, upper) // round and round in a bowl, the other hand holding it
        .base([](C& c) { c.left.hand = {0.20f, 0.95f, 0.36f}, c.left.grip = 0.45f, c.right.grip = 0.95f, c.right.wrist = {0.0f, -70.0f, 0.0f}, c.neck.x = 8.0f, c.head.x = 11.0f, c.chest.x = 5.0f; })
        .key(0.0f, [](C& c) { c.right.hand = {0.10f, 1.05f, 0.40f}; })
        .key(0.325f, [](C& c) { c.right.hand = {0.04f, 1.045f, 0.35f}; })
        .key(0.65f, [](C& c) { c.right.hand = {0.10f, 1.05f, 0.30f}; })
        .key(0.975f, [](C& c) { c.right.hand = {0.16f, 1.055f, 0.35f}; }));
    put(Motion::Forge, Script("at the anvil", 1.25f, bodyAndArms)
        .base([](C& c) { c.leftLeg.foot = {0.14f, 0.0f, 0.14f}, c.rightLeg.foot = {0.14f, 0.0f, -0.10f}, c.left.hand = {0.10f, 0.98f, 0.36f}, c.left.grip = c.right.grip = 1.0f, c.face.frown = 0.5f; })
        .key(0.0f, [](C& c) { c.hips.y = -0.05f, c.spine.x = 10.0f, c.chest = {8.0f, 8.0f, 0.0f}, c.right.hand = {0.06f, 0.99f, 0.40f}, c.right.wrist.z = -26.0f, c.head.x = 4.0f; })
        .key(0.13f, [](C& c) { c.right.hand = {0.08f, 1.05f, 0.38f}, c.right.wrist.z = -8.0f; })
        .key(0.72f, [](C& c) { c.hips.y = -0.015f, c.spine.x = -2.0f, c.chest = {-5.0f, -16.0f, 0.0f}, c.right.hand = {0.26f, 1.53f, 0.08f}, c.right.wrist.z = 38.0f, c.head.x = 6.0f; })
        .key(0.95f, [](C& c) { c.right.hand = {0.25f, 1.50f, 0.13f}, c.hips.y = -0.02f; }));
    put(Motion::Weave, Script("weaving", 2.2f, upper) // the shuttle goes from hand to hand
        .base([](C& c) { c.left.grip = c.right.grip = 0.6f, c.left.wrist = c.right.wrist = {0.0f, -40.0f, 0.0f}, c.neck.x = 7.0f, c.head.x = 11.0f, c.chest.x = 4.0f; })
        .key(0.0f, [](C& c) { c.right.hand = {0.06f, 1.00f, 0.40f}, c.left.hand = {0.30f, 0.98f, 0.33f}, c.chest.y = 7.0f; })
        .key(0.5f, [](C& c) { c.right.hand = {0.12f, 1.00f, 0.30f}, c.left.hand = {0.20f, 1.12f, 0.38f}; })
        .mirrored());
    put(Motion::Serve, Script("behind the counter", 5.5f, upper) // wiping it
        .base([](C& c) { c.left.hand = {0.24f, 0.93f, 0.31f}, c.left.grip = 0.05f, c.left.wrist = {-28.0f, -80.0f, 0.0f}, c.right.grip = 0.25f, c.right.wrist = {-24.0f, -80.0f, 0.0f}, c.spine.x = 5.0f; })
        .key(0.0f, [](C& c) { c.right.hand = {0.06f, 0.95f, 0.38f}, c.head = {8.0f, -4.0f, 0.0f}; })
        .key(0.55f, [](C& c) { c.right.hand = {0.27f, 0.95f, 0.36f}; })
        .key(1.10f, [](C& c) { c.right.hand = {0.06f, 0.95f, 0.33f}; })
        .key(1.65f, [](C& c) { c.right.hand = {0.27f, 0.95f, 0.38f}; })
        .key(2.4f, [](C& c) { c.right.hand = {0.23f, 0.93f, 0.31f}, c.head = {-3.0f, 9.0f, 0.0f}, c.spine.x = 1.0f; })
        .key(4.4f, [](C& c) { c.head = {-3.0f, -10.0f, 0.0f}; }));
    put(Motion::Barber, Script("scissors and comb", 2.4f, upper)
        .base([](C& c) { c.left.grip = c.right.grip = 0.75f, c.right.wrist = {0.0f, 0.0f, -20.0f}, c.left.wrist = {10.0f, 10.0f, 0.0f}; })
        .key(0.0f, [](C& c) { c.right.hand = {0.12f, 1.14f, 0.33f}, c.left.hand = {0.13f, 1.05f, 0.32f}, c.head.z = 3.0f; })
        .key(0.25f, [](C& c) { c.right.hand.y += 0.02f, c.right.grip = 0.45f; })
        .key(0.45f, [](C& c) { c.right.hand.y -= 0.02f, c.right.grip = 0.8f; })
        .key(0.70f, [](C& c) { c.right.hand.y += 0.02f, c.right.grip = 0.45f; })
        .key(0.90f, [](C& c) { c.right.hand.y -= 0.02f, c.right.grip = 0.8f; })
        .key(1.7f, [](C& c) { c.head.z = -3.0f, c.left.hand = {0.16f, 1.11f, 0.33f}; }));
    put(Motion::LapHands, Script("hands in the lap", 4.0f, arms).base(sitting).key(0.0f, [](C&) {}).key(2.0f, [](C& c) { c.left.hand.y += 0.004f; }));

    // --- At a piece of furniture
    put(Motion::Soak, Script("in the bath", 6.0f, whole, true, 0.5f) // leaning back, arms along the rim, knees up
        .base([](C& c) {
            c.hips = {0.0f, -0.63f, 0.0f}, c.pelvis.x = -24.0f, c.spine.x = -4.0f, c.chest.x = 6.0f, c.neck.x = 6.0f, c.head.x = 6.0f;
            c.leftLeg.foot = {0.09f, 0.02f, 0.53f}, c.rightLeg.foot = {0.09f, 0.02f, 0.58f}, c.leftLeg.pitch = c.rightLeg.pitch = -12.0f, c.leftLeg.knee = c.rightLeg.knee = 6.0f;
            c.left.hand = c.right.hand = {0.41f, 1.17f, 0.28f}, c.left.elbow = c.right.elbow = 40.0f, c.left.grip = c.right.grip = 0.35f, c.left.wrist = c.right.wrist = {10.0f, -70.0f, 0.0f}, c.face.mouth = 0.12f;
        })
        .key(0.0f, [](C& c) { c.face.lids = 1.15f, c.head.z = 5.0f; })
        .key(2.4f, [](C& c) { c.head.x = 0.0f, c.leftLeg.foot.z = 0.50f; })
        .key(3.4f, [](C& c) { c.face.lids = 0.1f, c.head = {8.0f, 10.0f, 0.0f}, c.right.hand = {0.30f, 1.12f, 0.36f}; })
        .key(4.8f, [](C& c) { c.head.y = -6.0f, c.face.lids = 0.3f, c.leftLeg.foot.z = 0.54f; }));
    put(Motion::Privy, Script("on the privy", 9.0f, upper, true, 0.4f) // elbows on the knees; it takes some doing
        .base([](C& c) { sitting(c), c.spine.x = 44.0f, c.chest.x = 26.0f, c.neck.x = -16.0f, c.head.x = -26.0f, c.left.hand = {0.035f, 1.08f, 0.31f}, c.right.hand = {0.035f, 1.04f, 0.29f}, c.left.grip = c.right.grip = 0.6f, c.left.elbow = c.right.elbow = 30.0f, c.left.wrist = c.right.wrist = {0.0f, -30.0f, 0.0f}; })
        .key(0.0f, [](C& c) { c.head.y = 12.0f, c.face.gazeX = 8.0f, c.face.gazeY = 8.0f; })
        .key(2.0f, [](C& c) { c.head.y = -12.0f, c.face.gazeX = -8.0f; })
        .key(3.6f, [](C& c) { c.head.y = 0.0f, c.face.gazeX = 0.0f, c.face.gazeY = 0.0f; })
        .key(4.4f, [](C& c) { c.spine.x = 54.0f, c.face.frown = 1.0f, c.face.lids = 0.9f, c.left.shrug = c.right.shrug = 0.03f, c.left.grip = c.right.grip = 1.0f; })
        .key(5.8f, [](C& c) { c.spine.x = 56.0f, c.head.x = -20.0f; })
        .key(6.5f, [](C& c) { c.spine.x = 34.0f, c.head.x = -34.0f, c.face.frown = 0.0f, c.face.brows = 0.8f, c.face.lids = 0.4f, c.face.mouth = 0.45f, c.left.shrug = c.right.shrug = 0.0f, c.left.grip = c.right.grip = 0.6f; })
        .key(7.8f, [](C& c) { c.spine.x = 44.0f, c.face.brows = 0.0f, c.face.mouth = 0.0f, c.face.lids = 0.0f; }));
    put(Motion::Cook, Script("over a pot", 1.5f, bodyAndArms, true, 0.35f) // leaning over the stove, round and round
        .base([](C& c) { squat(c, 0.03f, 24.0f), c.right.grip = 0.95f, c.right.wrist = {30.0f, -70.0f, 0.0f}, c.right.elbow = 20.0f, c.left.hand = {0.165f, 0.875f, 0.045f}, c.left.elbow = 60.0f, c.left.wrist = {40.0f, -30.0f, 0.0f}, c.left.grip = 0.45f, c.face.mouth = 0.2f; })
        .key(0.0f, [](C& c) { c.right.hand = {0.10f, 1.35f, 0.46f}, c.head.z = 3.0f; })
        .key(0.375f, [](C& c) { c.right.hand = {0.04f, 1.34f, 0.41f}; })
        .key(0.75f, [](C& c) { c.right.hand = {0.10f, 1.33f, 0.36f}, c.head.z = -3.0f; })
        .key(1.125f, [](C& c) { c.right.hand = {0.16f, 1.34f, 0.41f}; }));
    { // The hands go up and down the keys on their own, the body sways to the tune
        Script s("at the piano", 4.0f, upper, true, 0.3f);
        s.base([](C& c) { sitting(c), c.head.x = 6.0f, c.left.grip = c.right.grip = 0.28f, c.left.elbow = c.right.elbow = 24.0f, c.left.wrist = c.right.wrist = {4.0f, -80.0f, 0.0f}; });
        constexpr std::array kLeft{0.24f, 0.10f, 0.20f, 0.10f, 0.28f, 0.14f, 0.22f, 0.12f}, kRight{0.10f, 0.16f, 0.24f, 0.30f, 0.22f, 0.15f, 0.08f, 0.14f};
        for (int i = 0; i < 16; ++i) {
            const float t = static_cast<float>(i) * 0.25f, beat = std::sin(kTau * t / 4.0f);
            const bool down = i % 2 == 0;
            const auto k = static_cast<size_t>(i / 2);
            s.key(t, [=](C& c) {
                c.left.hand = {kLeft[k], down ? 1.055f : 1.085f, 0.43f}, c.right.hand = {kRight[k], down ? 1.085f : 1.052f, 0.43f};
                c.spine.z = 3.5f * beat, c.chest.y = 4.0f * beat, c.spine.x = 8.0f + 2.0f * std::cos(kTau * t / 2.0f), c.head.z = -4.0f * beat, c.head.y = 7.0f * beat, c.face.lids = beat > 0.6f ? 0.8f : 0.1f, c.face.mouth = 0.15f;
            });
        }
        put(Motion::PlayPiano, s);
    }
    put(Motion::Chess, Script("over a game of chess", 9.0f, upper, true, 0.35f) // a long think, and a move
        .base([](C& c) { sitting(c), c.spine.x = 14.0f, c.chest.x = 6.0f, c.neck.x = 4.0f, c.head.x = 6.0f, c.right.hand = {0.035f, 1.255f, 0.225f}, c.right.elbow = -10.0f, c.right.grip = 0.6f, c.right.wrist = {25.0f, 30.0f, 0.0f}, c.left.hand = {0.02f, 0.97f, 0.27f}, c.left.grip = 0.4f, c.left.wrist = {10.0f, -30.0f, 0.0f}, c.face.gazeY = -12.0f, c.face.frown = 0.5f; })
        .key(0.0f, [](C& c) { c.head.y = 6.0f; })
        .key(3.0f, [](C& c) { c.head.y = -7.0f, c.head.z = 4.0f; })
        .key(5.0f, [](C& c) { c.head = {8.0f, 0.0f, 0.0f}, c.face.frown = 0.0f, c.face.brows = 0.6f; })
        .key(5.8f, [](C& c) { c.spine.x = 22.0f, c.right.hand = {0.08f, 1.13f, 0.46f}, c.right.wrist = {30.0f, -60.0f, 0.0f}, c.right.elbow = 16.0f; })
        .key(6.5f, [](C& c) { c.right.hand = {-0.02f, 1.13f, 0.47f}; })
        .key(7.4f, [](C& c) { c.spine.x = 10.0f, c.right.hand = {0.13f, 0.96f, 0.27f}, c.face.mouth = 0.3f, c.head.x = -2.0f, c.face.gazeY = 0.0f; }));
    put(Motion::Dance, Script("dancing", 2.0f, whole, true, 0.3f) // step and kick, arms swinging
        .base([](C& c) { c.left.grip = c.right.grip = 0.4f, c.left.elbow = c.right.elbow = 40.0f, c.face.mouth = 0.5f, c.face.brows = 0.6f; })
        .key(0.0f, [](C& c) { c.hips = {0.05f, -0.06f, 0.0f}, c.pelvis.z = 5.0f, c.chest.z = -6.0f, c.chest.y = 12.0f, c.head.z = 5.0f, c.left.hand = {0.26f, 1.30f, 0.26f}, c.right.hand = {0.26f, 0.90f, 0.10f}, c.leftLeg.foot = {0.13f, 0.0f, 0.02f}, c.rightLeg.foot = {0.12f, 0.03f, -0.05f}, c.rightLeg.pitch = 25.0f; })
        .key(0.25f, [](C& c) { c.hips = {0.06f, -0.01f, 0.0f}, c.rightLeg.foot = {0.10f, 0.20f, 0.24f}, c.rightLeg.pitch = -12.0f, c.left.hand = {0.36f, 1.36f, 0.10f}, c.right.hand = {0.40f, 1.05f, 0.10f}; })
        .key(0.5f, [](C& c) { c.hips = {0.04f, -0.06f, 0.0f}, c.rightLeg.foot = {0.12f, 0.03f, 0.05f}, c.rightLeg.pitch = 15.0f; })
        .key(0.75f, [](C& c) { c.hips = {-0.02f, 0.0f, 0.0f}, c.rightLeg.foot = {0.15f, 0.0f, 0.0f}, c.leftLeg.foot = {0.11f, 0.06f, 0.0f}, c.leftLeg.pitch = 20.0f, c.pelvis.z = 0.0f, c.chest.z = 0.0f, c.chest.y = 0.0f; })
        .mirrored());
    put(Motion::Concertina, Script("playing the concertina", 2.0f, upper, true, 0.3f) // out and in again, two beats each
        .base([](C& c) { c.left.grip = c.right.grip = 0.7f, c.left.elbow = c.right.elbow = 34.0f, c.face.mouth = 0.35f, c.face.brows = 0.5f; })
        .key(0.0f, [](C& c) { c.left.hand = c.right.hand = {0.13f, 1.10f, 0.31f}, c.spine.z = -3.0f, c.head.z = 5.0f, c.face.lids = 0.1f; })
        .key(0.5f, [](C& c) { c.left.hand = {0.20f, 1.15f, 0.30f}, c.right.hand = {0.19f, 1.11f, 0.30f}, c.chest.y = 5.0f, c.head.z = 0.0f; })
        .key(1.0f, [](C& c) { c.left.hand = {0.25f, 1.17f, 0.27f}, c.right.hand = {0.25f, 1.10f, 0.27f}, c.spine.z = 3.0f, c.head.z = -6.0f, c.face.lids = 0.8f, c.chest.y = 0.0f; })
        .key(1.5f, [](C& c) { c.left.hand = {0.19f, 1.10f, 0.30f}, c.right.hand = {0.20f, 1.14f, 0.30f}, c.chest.y = -5.0f, c.head.z = 0.0f; }));
    // --- Music (items/Music.hpp), a beat every half second
    put(Motion::PlayFiddle, Script("playing the fiddle", 2.0f, upper, true, 0.3f) // a long bow, and two short ones
        .base([](C& c) {
            c.left.hand = {0.20f, 1.37f, 0.40f}, c.left.grip = 0.6f, c.left.elbow = -8.0f, c.left.wrist = {0.0f, 100.0f, 0.0f}, c.right.grip = 0.6f, c.right.elbow = 40.0f, c.right.wrist = {0.0f, -50.0f, 0.0f};
            c.head.z = -16.0f, c.head.y = 14.0f, c.head.x = 8.0f, c.face.brows = 0.5f, c.face.lids = 0.35f, c.face.mouth = 0.12f;
        })
        .key(0.0f, [](C& c) { c.right.hand = {0.12f, 1.30f, 0.40f}, c.chest.y = 4.0f, c.spine.z = -2.0f; })
        .key(0.5f, [](C& c) { c.right.hand = {0.38f, 1.17f, 0.30f}, c.chest.y = -4.0f; })
        .key(1.0f, [](C& c) { c.right.hand = {0.12f, 1.31f, 0.40f}, c.spine.z = 3.0f, c.face.lids = 0.8f; })
        .key(1.25f, [](C& c) { c.right.hand = {0.24f, 1.25f, 0.36f}; })
        .key(1.5f, [](C& c) { c.right.hand = {0.13f, 1.30f, 0.40f}; })
        .key(1.75f, [](C& c) { c.right.hand = {0.25f, 1.24f, 0.36f}, c.spine.z = 0.0f, c.face.lids = 0.35f; }));
    put(Motion::PlayWhistle, Script("playing the whistle", 1.0f, upper, true, 0.3f)
        .base([](C& c) {
            c.left.hand = {0.035f, 1.235f, 0.255f}, c.right.hand = {0.035f, 1.150f, 0.300f}, c.left.grip = c.right.grip = 0.45f, c.left.elbow = c.right.elbow = 14.0f, c.left.wrist = c.right.wrist = {10.0f, -60.0f, 0.0f};
            c.head.x = 9.0f, c.face.brows = 0.6f, c.face.mouth = 0.10f;
        })
        .key(0.0f, [](C& c) { c.spine.x = 2.0f, c.head.z = -3.0f; })
        .key(0.25f, [](C& c) { c.left.grip = 0.30f, c.right.hand.y += 0.004f; })
        .key(0.5f, [](C& c) { c.spine.x = -2.0f, c.head.z = 4.0f, c.right.grip = 0.30f, c.left.grip = 0.45f; })
        .key(0.75f, [](C& c) { c.right.grip = 0.45f; }));
    put(Motion::PlayDrum, Script("beating the drum", 1.0f, upper, true, 0.3f)
        .base([](C& c) {
            c.left.hand = {0.19f, 1.12f, 0.26f}, c.left.grip = 0.7f, c.left.elbow = 16.0f, c.right.grip = 0.8f, c.right.elbow = 34.0f, c.right.wrist = {0.0f, -10.0f, 0.0f};
            c.head.x = 5.0f, c.head.y = 9.0f, c.face.mouth = 0.25f, c.face.brows = 0.4f;
        })
        .key(0.0f, [](C& c) { c.right.hand = {0.05f, 1.08f, 0.36f}, c.neck.x = 6.0f; })
        .key(0.17f, [](C& c) { c.right.hand = {0.13f, 1.22f, 0.36f}, c.right.wrist.z = 24.0f; })
        .key(0.5f, [](C& c) { c.right.hand = {0.06f, 1.02f, 0.36f}, c.right.wrist.z = -12.0f, c.neck.x = 0.0f; })
        .key(0.67f, [](C& c) { c.right.hand = {0.12f, 1.16f, 0.36f}, c.right.wrist.z = 14.0f; })
        .key(0.75f, [](C& c) { c.right.hand = {0.07f, 1.06f, 0.36f}, c.right.wrist.z = 0.0f; })
        .key(0.88f, [](C& c) { c.right.hand = {0.12f, 1.16f, 0.36f}, c.right.wrist.z = 14.0f; }));
    put(Motion::Clap, Script("clapping along", 1.0f, upper, true, 0.3f)
        .base([](C& c) { c.left.grip = c.right.grip = 0.05f, c.left.elbow = c.right.elbow = 30.0f, c.left.wrist = c.right.wrist = {0.0f, 0.0f, 20.0f}, c.face.mouth = 0.5f, c.face.brows = 0.6f; })
        .key(0.0f, [](C& c) { c.left.hand = c.right.hand = {0.025f, 1.19f, 0.33f}, c.head.z = -4.0f, c.spine.z = -2.0f; })
        .key(0.20f, [](C& c) { c.left.hand = c.right.hand = {0.16f, 1.17f, 0.31f}; })
        .key(0.42f, [](C& c) { c.left.hand = c.right.hand = {0.14f, 1.18f, 0.31f}; })
        .key(0.5f, [](C& c) { c.left.hand = c.right.hand = {0.025f, 1.19f, 0.33f}, c.head.z = 4.0f, c.spine.z = 2.0f; })
        .key(0.70f, [](C& c) { c.left.hand = c.right.hand = {0.16f, 1.17f, 0.31f}; })
        .key(0.92f, [](C& c) { c.left.hand = c.right.hand = {0.14f, 1.18f, 0.31f}; }));
    put(Motion::Sway, Script("swaying to the music", 4.0f, whole, true, 0.5f)
        .base([](C& c) { c.left.hand = {0.10f, 0.86f, 0.17f}, c.right.hand = {0.07f, 0.84f, 0.19f}, c.left.grip = c.right.grip = 0.3f, c.left.elbow = c.right.elbow = 18.0f, c.face.mouth = 0.15f, c.face.brows = 0.4f, c.leftLeg.foot.x = c.rightLeg.foot.x = 0.12f; })
        .key(0.0f, [](C& c) { c.hips = {0.045f, -0.012f, 0.0f}, c.spine.z = -4.0f, c.head.z = 7.0f, c.face.lids = 0.4f, c.rightLeg.pitch = 8.0f; })
        .key(1.0f, [](C& c) { c.hips = {0.0f, -0.004f, 0.0f}, c.spine.z = 0.0f, c.head.z = 0.0f; })
        .mirrored());
    put(Motion::Hornpipe, Script("dancing a hornpipe", 2.0f, whole, true, 0.3f) // arms folded, knees high
        .base([](C& c) {
            c.left.hand = {-0.075f, 1.175f, 0.215f}, c.right.hand = {-0.085f, 1.130f, 0.190f}, c.left.elbow = c.right.elbow = 62.0f, c.left.wrist = {6.0f, -40.0f, 0.0f}, c.right.wrist = {10.0f, -40.0f, 0.0f}, c.left.grip = c.right.grip = 0.3f;
            c.chest.x = -4.0f, c.head.x = -3.0f, c.face.mouth = 0.4f, c.face.brows = 0.7f;
        })
        .key(0.0f, [](C& c) { c.hips = {0.03f, -0.05f, 0.0f}, c.leftLeg.foot = {0.07f, 0.0f, 0.02f}, c.rightLeg.foot = {0.08f, 0.10f, 0.16f}, c.rightLeg.pitch = 10.0f; })
        .key(0.25f, [](C& c) { c.hips = {0.03f, 0.03f, 0.0f}, c.leftLeg.foot = {0.07f, 0.05f, 0.02f}, c.leftLeg.pitch = 24.0f, c.rightLeg.foot = {0.10f, 0.34f, 0.26f}, c.rightLeg.pitch = 24.0f, c.chest.y = 8.0f; })
        .key(0.5f, [](C& c) { c.hips = {0.02f, -0.05f, 0.0f}, c.leftLeg.foot = {0.07f, 0.0f, 0.02f}, c.leftLeg.pitch = 0.0f, c.rightLeg.foot = {0.16f, 0.04f, 0.27f}, c.rightLeg.pitch = -28.0f; })
        .key(0.75f, [](C& c) { c.hips = {0.0f, 0.02f, 0.0f}, c.leftLeg.foot = {0.07f, 0.04f, 0.02f}, c.leftLeg.pitch = 20.0f, c.rightLeg.foot = {0.08f, 0.06f, 0.04f}, c.rightLeg.pitch = 20.0f, c.chest.y = 0.0f; })
        .mirrored());

    // --- Gestures (emotes() in items/Music.cpp)
    put(Motion::Point, Script("pointing", 2.6f, Share{0.6f, 0.8f, 0.0f, 1.0f, 0.0f, 0.8f}, false, 0.22f)
        .base([](C& c) { c.right.grip = 0.75f, c.right.elbow = 6.0f, c.right.wrist = {0.0f, -80.0f, 0.0f}, c.face.brows = 0.8f; })
        .key(0.0f, [](C& c) { c.right.hand = {0.24f, 1.10f, 0.30f}; })
        .key(0.35f, [](C& c) { c.right.hand = {0.13f, 1.42f, 0.60f}, c.chest.y = 10.0f, c.face.mouth = 0.5f; })
        .key(0.6f, [](C& c) { c.right.hand = {0.13f, 1.39f, 0.56f}; })
        .key(0.85f, [](C& c) { c.right.hand = {0.13f, 1.42f, 0.60f}; })
        .key(2.2f, [](C& c) { c.right.hand = {0.13f, 1.41f, 0.59f}, c.face.mouth = 0.1f; })
        .key(2.6f, [](C& c) { c.right.hand = {0.23f, 0.95f, 0.25f}, c.chest.y = 0.0f; }));
    put(Motion::Cheer, Script("cheering", 1.4f, upper, true, 0.2f)
        .base([](C& c) { c.left.grip = c.right.grip = 1.0f, c.left.elbow = c.right.elbow = 14.0f, c.face.mouth = 1.0f, c.face.brows = 1.0f, c.head.x = -12.0f, c.chest.x = -6.0f; })
        .key(0.0f, [](C& c) { c.left.hand = c.right.hand = {0.27f, 1.50f, 0.16f}; })
        .key(0.30f, [](C& c) { c.left.hand = c.right.hand = {0.25f, 1.84f, 0.06f}, c.left.shrug = c.right.shrug = 0.03f; })
        .key(0.70f, [](C& c) { c.left.hand = c.right.hand = {0.29f, 1.55f, 0.14f}, c.left.shrug = c.right.shrug = 0.0f; })
        .key(1.00f, [](C& c) { c.left.hand = c.right.hand = {0.25f, 1.84f, 0.06f}, c.left.shrug = c.right.shrug = 0.03f; }));
    put(Motion::Bow, Script("bowing", 2.6f, whole, false, 0.3f)
        .key(0.0f, [](C&) {})
        .key(0.45f, [](C& c) { c.right.hand = {0.34f, 1.18f, 0.24f}, c.right.grip = 0.1f, c.left.hand = {0.10f, 0.92f, -0.17f}, c.left.elbow = 30.0f, c.rightLeg.foot = {0.10f, 0.0f, -0.10f}; })
        .key(1.0f, [](C& c) { c.hips = {0.0f, -0.05f, -0.08f}, c.pelvis.x = 18.0f, c.spine.x = 22.0f, c.chest.x = 14.0f, c.head.x = 16.0f, c.right.hand = {-0.05f, 1.08f, 0.24f}, c.right.elbow = 30.0f, c.rightLeg.foot = {0.10f, 0.03f, -0.22f}, c.rightLeg.pitch = 22.0f, c.face.lids = 0.9f; })
        .key(1.6f, [](C&) {})
        .key(2.2f, [](C& c) { c = C{}; })
        .key(2.6f, [](C&) {}));
    put(Motion::Laugh, Script("laughing", 1.6f, upper, true, 0.25f)
        .base([](C& c) { c.left.hand = {0.02f, 0.98f, 0.20f}, c.right.hand = {0.05f, 0.93f, 0.21f}, c.left.grip = c.right.grip = 0.3f, c.left.elbow = c.right.elbow = 32.0f, c.face.mouth = 1.0f, c.face.brows = 0.9f, c.face.lids = 0.85f; })
        .key(0.0f, [](C& c) { c.spine.x = -8.0f, c.head.x = -16.0f; })
        .key(0.2f, [](C& c) { c.spine.x = -4.0f, c.head.x = -12.0f; })
        .key(0.4f, [](C& c) { c.spine.x = -9.0f, c.head.x = -17.0f; })
        .key(0.6f, [](C& c) { c.spine.x = 0.0f, c.head.x = -5.0f; })
        .key(0.8f, [](C& c) { c.spine.x = 12.0f, c.head.x = 6.0f; })
        .key(1.0f, [](C& c) { c.spine.x = 9.0f, c.head.x = 3.0f; })
        .key(1.2f, [](C& c) { c.spine.x = 13.0f, c.head.x = 7.0f; })
        .key(1.4f, [](C& c) { c.spine.x = 4.0f, c.head.x = -5.0f; }));
    put(Motion::SitDown, Script("sitting on the ground", 5.0f, whole, true, 0.55f) // knees drawn up, leaning back on one hand
        .base([](C& c) {
            c.hips = {0.0f, -0.735f, -0.05f}, c.pelvis.x = -14.0f, c.spine.x = 10.0f, c.chest.x = 8.0f, c.head.x = -4.0f;
            c.leftLeg.foot = {0.13f, 0.0f, 0.43f}, c.rightLeg.foot = {0.10f, 0.0f, 0.62f}, c.rightLeg.pitch = -12.0f, c.leftLeg.knee = 10.0f, c.rightLeg.knee = 14.0f;
            c.left.hand = {0.10f, 1.13f, 0.34f}, c.left.grip = 0.25f, c.left.elbow = 20.0f, c.right.hand = {0.27f, 0.84f, -0.17f}, c.right.grip = 0.05f, c.right.wrist = {-50.0f, 0.0f, 0.0f};
        })
        .key(0.0f, [](C& c) { c.head.y = 6.0f; })
        .key(2.5f, [](C& c) { c.head.y = -7.0f, c.chest.x += 2.0f; }));
    put(Motion::Read, Script("reading a book", 8.0f, upper, true, 0.35f) // open on the right hand; the left one turns the page
        .base([](C& c) { c.right.hand = {0.04f, 1.10f, 0.29f}, c.right.grip = 0.35f, c.right.elbow = 10.0f, c.right.wrist = {0.0f, 80.0f, 0.0f}, c.left.hand = {0.08f, 1.10f, 0.31f}, c.left.grip = 0.3f, c.left.wrist = {0.0f, 60.0f, 0.0f}, c.left.elbow = 12.0f, c.neck.x = 9.0f, c.head.x = 13.0f, c.face.gazeY = -14.0f; })
        .key(0.0f, [](C& c) { c.head.y = 5.0f, c.face.gazeX = 5.0f; })
        .key(2.6f, [](C& c) { c.head.y = -4.0f, c.face.gazeX = -5.0f; })
        .key(5.6f, [](C& c) { c.head.y = -5.0f, c.face.brows = 0.6f; })
        .key(6.3f, [](C& c) { c.left.hand = {0.12f, 1.17f, 0.32f}; })
        .key(6.8f, [](C& c) { c.left.hand = {-0.02f, 1.19f, 0.31f}; })
        .key(7.3f, [](C& c) { c.left.hand = {0.08f, 1.10f, 0.31f}, c.face.brows = 0.0f; }));
    put(Motion::Eat, Script("eating", 3.6f, rightAndHead, true, 0.3f)
        .base([](C& c) { c.right.grip = 0.75f, c.right.wrist = {10.0f, -30.0f, 0.0f}, c.right.elbow = 18.0f; })
        .key(0.0f, [](C& c) { c.right.hand = {0.13f, 1.12f, 0.28f}; })
        .key(0.6f, [](C& c) { c.right.hand = {0.035f, 1.335f, 0.235f}, c.face.mouth = 0.9f, c.head.x = 4.0f; })
        .key(0.85f, [](C& c) { c.face.mouth = 0.1f, c.head.x = 8.0f; })
        .key(1.3f, [](C& c) { c.right.hand = {0.13f, 1.14f, 0.28f}, c.face.mouth = 0.35f, c.head.x = 0.0f; })
        .key(1.7f, [](C& c) { c.face.mouth = 0.0f; })
        .key(2.1f, [](C& c) { c.face.mouth = 0.35f; })
        .key(2.5f, [](C& c) { c.face.mouth = 0.0f; })
        .key(2.9f, [](C& c) { c.face.mouth = 0.3f; })
        .key(3.3f, [](C& c) { c.face.mouth = 0.0f; }));
    put(Motion::WashFace, Script("washing", 4.0f, bodyAndArms, true, 0.3f)
        .base([](C& c) { c.left.grip = c.right.grip = 0.15f, c.left.elbow = c.right.elbow = 25.0f, c.left.wrist = c.right.wrist = {20.0f, 40.0f, 0.0f}; })
        .key(0.0f, [](C& c) { squat(c, 0.03f, 24.0f), c.left.hand = c.right.hand = {0.055f, 1.10f, 0.35f}; })
        .key(0.7f, [](C& c) { c.left.hand = c.right.hand = {0.05f, 1.07f, 0.36f}; })
        .key(1.3f, [](C& c) { squat(c, 0.04f, 32.0f), c.left.hand = c.right.hand = {0.065f, 1.47f, 0.225f}, c.face.lids = 1.0f; })
        .key(1.6f, [](C& c) { c.left.hand.y = 1.52f, c.right.hand.y = 1.42f; })
        .key(1.9f, [](C& c) { c.left.hand.y = 1.42f, c.right.hand.y = 1.52f; })
        .key(2.2f, [](C& c) { c.left.hand.y = 1.52f, c.right.hand.y = 1.42f; })
        .key(2.5f, [](C& c) { c.left.hand.y = c.right.hand.y = 1.44f; })
        .key(3.2f, [](C& c) { squat(c, 0.02f, 10.0f), c.left.hand = c.right.hand = {0.09f, 1.15f, 0.33f}, c.face.lids = 0.2f, c.face.brows = 0.8f; }));
    put(Motion::WarmHands, Script("warming their hands", 5.0f, upper, true, 0.35f)
        .base([](C& c) { c.left.grip = c.right.grip = 0.05f, c.left.elbow = c.right.elbow = 16.0f, c.spine.x = 5.0f, c.head.x = 4.0f; })
        .key(0.0f, [](C& c) { c.left.hand = c.right.hand = {0.12f, 1.02f, 0.40f}, c.left.wrist = c.right.wrist = {-55.0f, -80.0f, 0.0f}; })
        .key(2.4f, [](C& c) { c.left.hand = c.right.hand = {0.14f, 1.04f, 0.41f}, c.left.shrug = c.right.shrug = 0.02f; })
        .key(3.0f, [](C& c) { c.left.hand = {0.025f, 1.06f, 0.29f}, c.right.hand = {0.025f, 1.03f, 0.29f}, c.left.wrist = c.right.wrist = {0.0f, 0.0f, 0.0f}; })
        .key(3.3f, [](C& c) { c.left.hand.y = 1.03f, c.right.hand.y = 1.06f; })
        .key(3.6f, [](C& c) { c.left.hand.y = 1.06f, c.right.hand.y = 1.03f; })
        .key(3.9f, [](C& c) { c.left.hand.y = 1.03f, c.right.hand.y = 1.06f; }));
    put(Motion::Pet, Script("stroking a cat", 2.4f, bodyAndArms, true, 0.35f) // down on one's haunches
        .base([](C& c) {
            squat(c, 0.40f, 44.0f), c.leftLeg.foot = {0.13f, 0.0f, 0.12f}, c.rightLeg.foot = {0.14f, 0.05f, -0.14f}, c.rightLeg.pitch = 34.0f, c.leftLeg.knee = c.rightLeg.knee = 16.0f;
            c.left.hand = {0.13f, 0.98f, 0.24f}, c.left.grip = 0.3f, c.left.wrist = {10.0f, -80.0f, 0.0f}, c.right.grip = 0.12f, c.right.elbow = 14.0f, c.right.wrist = {-10.0f, -80.0f, 0.0f}, c.face.mouth = 0.25f, c.face.brows = 0.4f;
        })
        .key(0.0f, [](C& c) { c.right.hand = {-0.06f, 0.97f, 0.43f}; })
        .key(0.9f, [](C& c) { c.right.hand = {0.17f, 0.97f, 0.42f}, c.head.z = 5.0f; })
        .key(1.3f, [](C& c) { c.right.hand = {0.12f, 1.05f, 0.42f}; })
        .key(1.8f, [](C& c) { c.right.hand = {-0.06f, 1.04f, 0.43f}, c.head.z = 0.0f; }));
    put(Motion::Peer, Script("peering in", 6.0f, bodyAndArms, true, 0.4f) // hands on the knees
        .base([](C& c) { squat(c, 0.09f, 40.0f), c.head.x = -20.0f, c.left.hand = c.right.hand = {0.13f, 0.76f, 0.13f}, c.left.grip = c.right.grip = 0.2f, c.left.elbow = c.right.elbow = 36.0f, c.left.wrist = c.right.wrist = {0.0f, -70.0f, 0.0f}, c.face.brows = 0.6f; })
        .key(0.0f, [](C& c) { c.head.y = 15.0f, c.face.gazeX = 10.0f; })
        .key(2.6f, [](C& c) { c.head.y = -15.0f, c.face.gazeX = -12.0f, c.face.mouth = 0.4f; })
        .key(4.2f, [](C& c) { c.head.y = -4.0f, c.head.z = 6.0f, c.face.mouth = 0.0f; }));
    put(Motion::Rummage, Script("with both hands in it", 1.8f, bodyAndArms, true, 0.35f)
        .base([](C& c) { c.left.grip = c.right.grip = 0.45f, c.left.elbow = c.right.elbow = 20.0f, c.left.wrist = c.right.wrist = {10.0f, -80.0f, 0.0f}, c.head.x = 4.0f, c.face.mouth = 0.2f; })
        .key(0.0f, [](C& c) { squat(c, 0.05f, 26.0f), c.left.hand = {0.10f, 1.02f, 0.42f}, c.right.hand = {0.12f, 1.05f, 0.30f}, c.chest.y = 6.0f; })
        .key(0.45f, [](C& c) { c.left.hand = {0.18f, 1.06f, 0.36f}, c.right.hand = {0.06f, 1.01f, 0.36f}; })
        .mirrored());

    // --- To pass the time
    put(Motion::LookAround, Script("looking around", 5.0f, Share{0.6f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f}, false, 0.4f)
        .key(0.0f, [](C&) {})
        .key(1.0f, [](C& c) { c.chest.y = 9.0f, c.neck.y = 14.0f, c.head.y = 20.0f, c.face.gazeX = 10.0f, c.face.brows = 0.4f; })
        .key(2.0f, [](C& c) { c.head.y = 23.0f, c.face.gazeX = 4.0f; })
        .key(3.0f, [](C& c) { c.chest.y = -9.0f, c.neck.y = -14.0f, c.head.y = -20.0f, c.face.gazeX = -10.0f; })
        .key(4.0f, [](C& c) { c.head.y = -22.0f, c.face.gazeX = 0.0f; })
        .key(5.0f, [](C& c) { c = C{}; }));
    put(Motion::HandsOnHips, Script("hands on hips", 6.0f, Share{0.7f, 0.7f, 1.0f, 1.0f, 0.0f, 0.5f}, true, 0.4f)
        .base([](C& c) { c.left.hand = c.right.hand = {0.165f, 0.865f, 0.045f}, c.left.elbow = c.right.elbow = 62.0f, c.left.wrist = c.right.wrist = {40.0f, -30.0f, 0.0f}, c.left.grip = c.right.grip = 0.45f, c.chest.x = -5.0f, c.head.x = 2.0f; })
        .key(0.0f, [](C& c) { c.head.y = 6.0f; })
        .key(3.0f, [](C& c) { c.head.y = -8.0f, c.chest.x = -7.0f; }));
    put(Motion::ArmsFolded, Script("arms folded", 5.0f, Share{0.5f, 0.7f, 1.0f, 1.0f, 0.0f, 0.5f}, true, 0.45f)
        .base([](C& c) { c.left.hand = {-0.075f, 1.045f, 0.205f}, c.right.hand = {-0.085f, 1.000f, 0.180f}, c.left.elbow = c.right.elbow = 24.0f, c.left.wrist = {6.0f, -40.0f, 0.0f}, c.right.wrist = {10.0f, -40.0f, 0.0f}, c.left.grip = c.right.grip = 0.3f, c.chest.x = -3.0f; })
        .key(0.0f, [](C& c) { c.head.y = -5.0f; })
        .key(2.5f, [](C& c) { c.head.y = 6.0f, c.chest.x = -4.5f, c.left.hand.z += 0.007f, c.right.hand.z += 0.007f; }));
    put(Motion::ScratchHead, Script("scratching their head", 2.9f, rightAndHead, false, 0.3f)
        .key(0.0f, [](C&) {})
        .key(0.6f, [](C& c) { c.right.hand = {0.135f, 1.60f, -0.045f}, c.right.elbow = 25.0f, c.right.grip = 0.35f, c.right.wrist = {25.0f, 0.0f, 0.0f}, c.head = {7.0f, 4.0f, 6.0f}, c.face.frown = 0.5f; })
        .key(0.85f, [](C& c) { c.right.hand.y += 0.03f; })
        .key(1.10f, [](C& c) { c.right.hand.y -= 0.03f; })
        .key(1.35f, [](C& c) { c.right.hand.y += 0.03f; })
        .key(1.60f, [](C& c) { c.right.hand.y -= 0.03f; })
        .key(1.95f, [](C& c) { c.right.hand.y += 0.01f; })
        .key(2.9f, [](C& c) { c = C{}; }));
    put(Motion::Stretch, Script("stretching", 3.4f, Share{1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0f}, false, 0.35f)
        .key(0.0f, [](C&) {})
        .key(1.0f, [](C& c) { c.left.hand = {0.20f, 1.62f, 0.02f}, c.right.hand = {0.17f, 1.66f, -0.02f}, c.left.grip = c.right.grip = 0.9f, c.left.elbow = c.right.elbow = 30.0f, c.chest.x = -13.0f, c.spine.x = -6.0f, c.head.x = -14.0f, c.face.lids = 0.9f, c.face.mouth = 0.9f; })
        .key(2.0f, [](C& c) { c.left.hand = {0.36f, 1.60f, -0.04f}, c.right.hand = {0.36f, 1.60f, -0.06f}, c.chest.x = -16.0f, c.spine.z = 4.0f; })
        .key(2.6f, [](C& c) { c.left.hand = {0.45f, 1.05f, 0.05f}, c.right.hand = {0.45f, 1.05f, 0.05f}, c.chest.x = 0.0f, c.spine = {0.0f, 0.0f, 0.0f}, c.head.x = 0.0f, c.face.mouth = 0.2f, c.face.lids = 0.2f; })
        .key(3.4f, [](C& c) { c = C{}; }));
    put(Motion::Ponder, Script("pondering", 5.5f, upper, true, 0.4f) // a hand to the chin, the other under its elbow
        .base([](C& c) { c.right.hand = {0.035f, 1.265f, 0.215f}, c.right.elbow = -14.0f, c.right.grip = 0.6f, c.right.wrist = {25.0f, 30.0f, 0.0f}, c.left.hand = {-0.10f, 0.985f, 0.195f}, c.left.grip = 0.4f, c.left.wrist = {10.0f, 30.0f, 0.0f}, c.head = {7.0f, 0.0f, 5.0f}, c.face.frown = 0.45f; })
        .key(0.0f, [](C& c) { c.head.y = 6.0f, c.face.gazeX = 6.0f; })
        .key(2.0f, [](C& c) { c.head.x = 4.0f; })
        .key(3.4f, [](C& c) { c.head = {9.0f, -8.0f, -3.0f}, c.face.gazeX = -7.0f; }));
    put(Motion::Admire, Script("admiring themselves", 7.0f, upper, true, 0.4f) // in front of a mirror
        .key(0.0f, [](C&) {})
        .key(1.2f, [](C& c) { c.head = {-3.0f, 14.0f, 4.0f}, c.face.brows = 0.6f, c.face.gazeX = -10.0f, c.face.mouth = 0.3f; })
        .key(2.4f, [](C& c) { c.head = {-3.0f, -14.0f, -4.0f}, c.face.gazeX = 10.0f; })
        .key(3.4f, [](C& c) { c.head = {2.0f, 0.0f, 0.0f}, c.face.gazeX = 0.0f, c.right.hand = {0.165f, 0.875f, 0.045f}, c.right.elbow = 60.0f, c.right.wrist = {40.0f, -30.0f, 0.0f}, c.right.grip = 0.45f, c.chest.x = -4.0f; })
        .key(5.6f, [](C& c) { c.head = {-2.0f, 5.0f, 3.0f}, c.face.mouth = 0.45f; })
        .key(6.4f, [](C& c) { c = C{}; }));
    return all;
}

} // namespace

const Clip& clip(Motion motion) {
    static const auto all = makeClips();
    return all[std::min(static_cast<size_t>(motion), all.size() - 1)];
}

Controls sample(const Clip& clip, float time) {
    const auto& keys = clip.keys;
    if (keys.empty()) return {};
    const size_t n = keys.size();
    if (n == 1) return keys.front().pose;
    float t = clip.loops ? time - clip.length * std::floor(time / clip.length) : std::clamp(time, 0.0f, keys.back().at);
    if (!clip.loops && t >= keys.back().at) return keys.back().pose;
    // The keys around it, and their neighbours for the slopes (cubic Hermite, uneven spacing)
    size_t i = 0;
    while (i + 1 < n && keys[i + 1].at <= t) ++i;
    if (clip.loops && t < keys.front().at) t += clip.length, i = n - 1;
    auto key = [&](std::ptrdiff_t k, float& at) -> const Controls& {
        const auto count = static_cast<std::ptrdiff_t>(n);
        if (clip.loops) {
            const std::ptrdiff_t round = k >= 0 ? k / count : -((-k + count - 1) / count), j = k - round * count;
            at = keys[static_cast<size_t>(j)].at + static_cast<float>(round) * clip.length;
            return keys[static_cast<size_t>(j)].pose;
        }
        const auto j = static_cast<size_t>(std::clamp<std::ptrdiff_t>(k, 0, count - 1));
        at = keys[j].at + (k < 0 ? -0.1f : k >= count ? 0.1f : 0.0f);
        return keys[j].pose;
    };
    std::array<float, 4> at{};
    std::array<std::span<const float, kControlCount>, 4> p{numbers(key(static_cast<std::ptrdiff_t>(i) - 1, at[0])), numbers(key(static_cast<std::ptrdiff_t>(i), at[1])), numbers(key(static_cast<std::ptrdiff_t>(i) + 1, at[2])), numbers(key(static_cast<std::ptrdiff_t>(i) + 2, at[3]))};
    const float gap = std::max(at[2] - at[1], 1e-4f), u = std::clamp((t - at[1]) / gap, 0.0f, 1.0f), u2 = u * u, u3 = u2 * u;
    const float a = 2 * u3 - 3 * u2 + 1, b = u3 - 2 * u2 + u, c = -2 * u3 + 3 * u2, d = u3 - u2;
    Controls out;
    const auto o = numbers(out);
    for (size_t k = 0; k < kControlCount; ++k) {
        const float before = (p[1][k] - p[0][k]) / std::max(at[1] - at[0], 1e-4f), between = (p[2][k] - p[1][k]) / gap, after = (p[3][k] - p[2][k]) / std::max(at[3] - at[2], 1e-4f);
        // No overshoot: the slope is flat where a number turns round
        auto slope = [](float x, float y) { return x * y <= 0.0f ? 0.0f : 2.0f * x * y / (x + y); };
        o[k] = a * p[1][k] + b * gap * slope(before, between) + c * p[2][k] + d * gap * slope(between, after);
    }
    return out;
}

} // namespace ocean
