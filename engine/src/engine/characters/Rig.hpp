#pragma once

#include "engine/characters/Skeleton.hpp"

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <optional>
#include <span>

// The control rig: what an animator moves. Hands and feet are put where they should be and the
// elbows and knees follow (inverse kinematics), so motions (Motions.cpp) are easy to write and
// to blend: all of it is plain numbers. solve() turns the controls into bones.
namespace ocean {

// Angles are degrees: x leans or nods forward, y turns to the left, z tips to the right.
struct Controls {
    struct Arm {
        glm::vec3 hand{0.235f, 0.655f, 0.055f}; // middle of the fist, measured as if standing upright; moves with the chest. Right arm: mirrored, so x is always outwards
        float elbow = 0.0f;                // turned outwards about the line from shoulder to hand
        glm::vec3 wrist{0.0f};             // bent towards the palm, twisted palm up, tipped towards the thumb
        float grip = 0.35f;                // 0 = flat hand, 1 = fist
        float shrug = 0.0f;                // metres
    };
    struct Leg {
        glm::vec3 foot{0.090f, 0.0f, 0.0f}; // the sole below the ankle; x outwards
        float knee = 0.0f;                  // turned outwards
        float pitch = 0.0f;                 // of the foot: heel up, or toes up (< 0)
        float splay = 7.0f;                 // toes outwards
        float free = 0.0f;                  // 0 = on the ground, 1 = moves with the hips
    };
    struct Face {
        float brows = 0.0f, frown = 0.0f; // raised (1), drawn together (1)
        float lids = 0.0f;                // 1 = shut, < 0 = wide open
        float mouth = 0.0f;               // how far open
        float gazeX = 0.0f, gazeY = 0.0f; // degrees to the left and up
    };
    glm::vec3 hips{0.0f}; // moved from where they are when standing, metres
    glm::vec3 pelvis{0.0f}, spine{0.0f}, chest{0.0f}, neck{0.0f}, head{0.0f};
    Arm left, right;
    Leg leftLeg, rightLeg;
    Face face;

    Arm& arm(BodySide s) { return s == BodySide::Left ? left : right; }
    const Arm& arm(BodySide s) const { return s == BodySide::Left ? left : right; }
    Leg& leg(BodySide s) { return s == BodySide::Left ? leftLeg : rightLeg; }
    const Leg& leg(BodySide s) const { return s == BodySide::Left ? leftLeg : rightLeg; }
    Controls mirrored() const; // left and right swapped
};
inline constexpr size_t kControlCount = sizeof(Controls) / sizeof(float);
static_assert(sizeof(Controls) == kControlCount * sizeof(float) && kControlCount == 18 + 2 * 9 + 2 * 7 + 6);
inline std::span<float, kControlCount> numbers(Controls& c) { return std::span<float, kControlCount>(reinterpret_cast<float*>(&c), kControlCount); }
inline std::span<const float, kControlCount> numbers(const Controls& c) { return std::span<const float, kControlCount>(reinterpret_cast<const float*>(&c), kControlCount); }

// How much of a motion each part of the body takes.
struct Share {
    float body = 1.0f, head = 1.0f, left = 1.0f, right = 1.0f, legs = 1.0f, face = 1.0f;
    static Share all() { return {}; }
    static Share arms() { return {0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f}; }
    static Share upper() { return {0.6f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0f}; }
    static Share leftArm() { return {0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f}; }
    static Share rightArm() { return {0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f}; }
};
Controls blend(const Controls& from, const Controls& to, float t, const Share& share = Share::all());

// Differences between people. 1 or 0 = like everybody.
struct Build {
    float girth = 1.0f, belly = 1.0f, waist = 1.0f, hips = 1.0f, limbs = 1.0f, head = 1.0f, shoulders = 0.0f; // shoulders: metres further out
};

// Where something is that a hand has to hold on to, in the space of the character.
struct Hold {
    glm::vec3 at{0.0f};
    float weight = 0.0f;
    std::optional<glm::quat> turned{}; // how the fist is turned, as in Skeletal::grips; otherwise as the arm brings it there
};
struct Reach {
    std::array<Hold, 2> hands{}; // by BodySide
    std::array<float, 2> ground{}; // how much higher the ground is under each foot than at the origin
};

struct Bone {
    glm::vec3 position{0.0f};
    glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
};
struct Skeletal {
    std::array<Bone, kJointCount> bones;
    // The middle of a fist and how it is turned: y along a stick held in it, up past the thumb; z the way the fingers point when they are straight.
    std::array<Bone, 2> grips;
    float stretch = 0.0f; // furthest any foot was out of reach, metres. For tests.
    const Bone& operator[](Joint j) const { return bones[index(j)]; }
    Bone& operator[](Joint j) { return bones[index(j)]; }
    glm::vec3 on(Joint j, glm::vec3 bindPoint) const { return bones[index(j)].position + bones[index(j)].rotation * (bindPoint - bindOf(j)); }
};
// Springs that hair and cloth hang on, degrees: how far they swing forward (x) and to the side (z)
struct Loose {
    glm::vec3 hairA{0.0f}, hairB{0.0f}, skirt{0.0f};
};
Skeletal solve(const Controls& controls, const Build& build = {}, const Reach& reach = {}, const Loose& loose = {});

// For the graphics card: three rows of a matrix that takes a point of the bind pose to where it is now.
struct SkinMatrix {
    float rows[3][4];
};
std::array<SkinMatrix, kJointCount> skinMatrices(const Skeletal& pose, const Build& build);
glm::vec3 transformed(const SkinMatrix& m, glm::vec3 p);

} // namespace ocean
