#pragma once

#include "engine/characters/Appearance.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <cmath>

// Measures of the body that everything worn on it goes by.
namespace ocean::parts {

using glm::vec2;
using glm::vec3;
using J = Joint;
using P = Paint;
using W = Weave;
using Look = PartBuilder::Look;
inline constexpr float kPi = glm::pi<float>(), kTau = glm::two_pi<float>();

struct ArmSpace { // along the arm from the wrist, towards the thumb, out of the back of the hand
    explicit ArmSpace(BodySide which) : side(which), mirror(sign(which), 1.0f, 1.0f) {
        shoulder = bindOf(sided(J::UpperArmL, which)), elbow = bindOf(sided(J::ForearmL, which)), wrist = bindOf(sided(J::HandL, which));
        along = glm::normalize(wrist - elbow);
        thumb = glm::normalize(vec3(0, 0, 1) - along * along.z);
        back = glm::cross(along, thumb) * -sign(which);
        if (back.y < 0.0f) back = -back;
        axes = glm::mat3(thumb, along, glm::cross(thumb, along));
    }
    vec3 at(float a, float t = 0.0f, float b = 0.0f) const { return wrist + along * a + thumb * t + back * b; }
    vec3 upper(float t) const { return glm::mix(shoulder, elbow, t); } // 0 = shoulder
    vec3 fore(float t) const { return glm::mix(elbow, wrist, t); }
    BodySide side;
    vec3 mirror, shoulder, elbow, wrist, along, thumb, back;
    glm::mat3 axes;
    Bind clavicle() const { return to(sided(J::ClavicleL, side)); }
    Bind upperArm() const { return to(sided(J::UpperArmL, side)); }
    Bind forearm() const { return to(sided(J::ForearmL, side)); }
    Bind hand() const { return to(sided(J::HandL, side)); }
};

// Sections of the trunk, `out` metres off the skin
inline std::vector<Sculpt::Ring> trunkRings(float out, float from, float to, float loose = 0.0f) {
    const std::vector<Sculpt::Ring> body{{0.70f, 0.112f, 0.086f, -0.004f}, {0.755f, 0.137f, 0.102f, -0.006f}, {0.82f, 0.138f, 0.103f, -0.004f}, {0.90f, 0.122f, 0.093f, 0.002f}, {0.98f, 0.126f, 0.095f, 0.006f}, {1.05f, 0.141f, 0.101f, 0.006f}, {1.11f, 0.147f, 0.098f, 0.002f}, {1.155f, 0.130f, 0.085f, -0.003f}, {1.185f, 0.082f, 0.066f, -0.006f}};
    auto at = [&](float y) {
        size_t i = 0;
        while (i + 2 < body.size() && body[i + 1].y < y) ++i;
        const float t = glm::clamp((y - body[i].y) / (body[i + 1].y - body[i].y), 0.0f, 1.0f);
        return Sculpt::Ring{y, glm::mix(body[i].rx, body[i + 1].rx, t), glm::mix(body[i].rz, body[i + 1].rz, t), glm::mix(body[i].z, body[i + 1].z, t)};
    };
    std::vector<Sculpt::Ring> rings;
    rings.push_back(at(from));
    for (const auto& r : body)
        if (r.y > from + 0.015f && r.y < to - 0.015f) rings.push_back(r);
    rings.push_back(at(to));
    for (auto& r : rings) {
        const float bag = loose * glm::smoothstep(1.10f, 0.95f, r.y);
        r.rx += out + bag, r.rz += out + bag;
    }
    return rings;
}

// Folds where a sleeve or a trouser leg bends: rings about the line through a and b, near `at`
inline float folds(vec3 p, vec3 a, vec3 b, float at, float reach, float depth) {
    const vec3 d = b - a;
    const float l = glm::length(d), t = glm::dot(p - a, d) / l, away = std::abs(t - at * l);
    if (away > reach) return 0.0f;
    const float round = std::sin(23.0f * p.x + 31.0f * p.z + 2.0f), fine = 0.55f + 0.45f * std::sin(41.0f * p.z - 29.0f * p.x);
    return depth * fine * std::sin((t - at * l) * 170.0f + 2.6f * round) * glm::smoothstep(reach, 0.2f * reach, away);
}

const Sculpt& bareHead(size_t nose); // to put things on
vec3 onFace(float x, float y, float out = 0.0f); // the point of the face in front of (x, y)

} // namespace ocean::parts
