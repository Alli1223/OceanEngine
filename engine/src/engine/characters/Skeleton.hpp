#pragma once

#include <glm/vec3.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

// The bones every person has. Clothes, hair and bodies (parts/) are bound to them, the rig (Rig.hpp)
// moves them. Bind pose: feet on y = 0, facing +Z, so the left side is +X; arms out at 45 degrees.
// All joints are aligned with the axes there, so a rotation means the same thing for each of them.
namespace ocean {

enum class Joint : uint8_t {
    Hips, Spine, Chest, Neck, Head,
    EyeL, EyeR, LidL, LidR, BrowL, BrowR, Mouth,
    ClavicleL, UpperArmL, ForearmL, HandL, FingersL, ThumbL,
    ClavicleR, UpperArmR, ForearmR, HandR, FingersR, ThumbR,
    ThighL, ShinL, FootL, ToesL,
    ThighR, ShinR, FootR, ToesR,
    HairA, HairB,   // long hair, swinging behind the head
    SkirtF, SkirtB, // skirts and coat tails, in front and behind
    Count
};
inline constexpr size_t kJointCount = static_cast<size_t>(Joint::Count);
constexpr size_t index(Joint j) { return static_cast<size_t>(j); }

enum class BodySide : uint8_t { Left, Right };
inline constexpr std::array kBothSides{BodySide::Left, BodySide::Right};
constexpr float sign(BodySide s) { return s == BodySide::Left ? 1.0f : -1.0f; }
constexpr Joint sided(Joint left, BodySide s) { // ClavicleL..ThumbL, ThighL..ToesL and the pairs of the face
    if (s == BodySide::Left) return left;
    const size_t j = index(left);
    return static_cast<Joint>(j + (j >= index(Joint::ThighL) ? 4 : j >= index(Joint::ClavicleL) ? 6 : 1));
}

struct JointDef {
    const char* name;
    Joint parent; // itself for the root
    glm::vec3 bind;
};

namespace body { // measures, metres
inline constexpr float kUpperArm = 0.235f, kForearm = 0.215f, kPalm = 0.080f; // kPalm: from the wrist to the middle of a fist
inline constexpr float kThigh = 0.345f, kShin = 0.340f;
inline constexpr float kAnkle = 0.085f, kBall = 0.105f, kHeel = 0.050f; // height; ahead of and behind the ankle
inline constexpr glm::vec3 kShoulder{0.165f, 1.155f, -0.005f}, kHip{0.085f, 0.770f, 0.0f};
inline constexpr glm::vec3 kArmWay{0.690f, -0.700f, 0.184f};      // of the forearm and the hand
inline constexpr glm::vec3 kUpperArmWay{0.7065f, -0.7065f, -0.04f};
inline constexpr glm::vec3 kHeadCentre{0.0f, 1.450f, 0.012f}, kHeadRadii{0.160f, 0.186f, 0.170f};
inline constexpr glm::vec3 kEye{0.062f, 1.452f, 0.137f};
inline constexpr float kEyeRadius = 0.036f;
inline constexpr float kHeight = 1.64f;
} // namespace body

const std::array<JointDef, kJointCount>& skeleton();
inline glm::vec3 bindOf(Joint j) { return skeleton()[index(j)].bind; }

} // namespace ocean
