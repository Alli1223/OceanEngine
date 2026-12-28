#include "engine/items/OwnArms.hpp"

#include <glm/geometric.hpp>

#include <algorithm>

namespace ocean {

using glm::vec3;

namespace {
constexpr vec3 kEyes{0.0f, 1.45f, 0.10f};                                                // where the camera is in the body
constexpr float kReach = 0.96f * (body::kUpperArm + body::kForearm) + 0.7f * body::kPalm; // of an arm that is not quite stretched
const vec3 kBehind = kEyes + vec3(0.0f, -0.45f, -0.55f);                                 // out of sight
} // namespace

void OwnArms::pose(vec3 eye, const glm::quat& view, const Build& build, const Hand& left, const Hand& right) {
    const std::array<const Hand*, 2> hands{&left, &right};
    const auto shoulder = [&](size_t i) { return (i == 0 ? 1.0f : -1.0f) * vec3(body::kShoulder.x + build.shoulders, 0.0f, 0.0f) + vec3(0.0f, body::kShoulder.y, body::kShoulder.z); };
    // The body comes along as far as the arms are too short
    vec3 leans{0.0f};
    for (int round = 0; round < 8; ++round, leans.y = std::min(leans.y, 0.0f)) // but never up into the view
        for (size_t i = 0; i < 2; ++i) {
            const vec3 to = kEyes + hands[i]->at - (shoulder(i) + leans);
            if (const float far = glm::length(to); far > kReach) leans += to * (1.0f - kReach / far);
        }

    Controls c;
    c.hips = leans;
    Reach reach;
    for (size_t i = 0; i < 2; ++i) {
        const Hand& hand = *hands[i];
        c.arm(static_cast<BodySide>(i)).grip = hand.grip, c.arm(static_cast<BodySide>(i)).elbow = hand.elbow;
        const vec3 at = kEyes + hand.at, y = glm::normalize(hand.thumb), wanted = hand.knuckles + hand.natural * glm::normalize(at - shoulder(i) - leans);
        vec3 z = wanted - y * glm::dot(wanted, y);
        z = glm::dot(z, z) > 1e-6f ? glm::normalize(z) : glm::normalize(glm::cross(y, vec3(1.0f, 0.0f, 0.0f)));
        reach.hands[i] = {at, 1.0f, glm::quat_cast(glm::mat3(glm::cross(y, z), y, z))};
    }
    m_bones = solve(c, build, reach, {});
    m_skin = skinMatrices(m_bones, build);

    // Everything else shrinks to a point behind the eyes
    std::array<bool, kJointCount> arm{};
    for (const BodySide s : kBothSides)
        for (const Joint j : {Joint::UpperArmL, Joint::ForearmL, Joint::HandL, Joint::FingersL, Joint::ThumbL}) arm[index(sided(j, s))] = true;
    for (size_t j = 0; j < kJointCount; ++j)
        if (!arm[j])
            for (int r = 0; r < 3; ++r) m_skin[j].rows[r][0] = m_skin[j].rows[r][1] = m_skin[j].rows[r][2] = 0.0f, m_skin[j].rows[r][3] = (kBehind + leans)[r];

    m_rotation = view, m_position = eye - view * kEyes, m_seen = true;
}

} // namespace ocean
