#include "engine/characters/Skeleton.hpp"

namespace ocean {

const std::array<JointDef, kJointCount>& skeleton() {
    using J = Joint;
    using glm::vec3;
    static const std::array<JointDef, kJointCount> joints = [] {
        std::array<JointDef, kJointCount> a{};
        auto put = [&](J j, const char* name, J parent, vec3 at) { a[index(j)] = {name, parent, at}; };
        put(J::Hips, "hips", J::Hips, {0.0f, 0.80f, 0.0f});
        put(J::Spine, "spine", J::Hips, {0.0f, 0.89f, 0.0f});
        put(J::Chest, "chest", J::Spine, {0.0f, 1.01f, 0.0f});
        put(J::Neck, "neck", J::Chest, {0.0f, 1.20f, -0.005f});
        put(J::Head, "head", J::Neck, {0.0f, 1.275f, 0.0f});
        put(J::Mouth, "mouth", J::Head, {0.0f, 1.364f, 0.165f});
        put(J::HairA, "hair", J::Head, {0.0f, 1.42f, -0.145f});
        put(J::HairB, "hair end", J::HairA, {0.0f, 1.24f, -0.165f});
        put(J::SkirtF, "skirt, front", J::Hips, {0.0f, 0.80f, 0.03f});
        put(J::SkirtB, "skirt, back", J::Hips, {0.0f, 0.80f, -0.03f});
        for (const BodySide s : kBothSides) {
            const bool l = s == BodySide::Left;
            const vec3 m{sign(s), 1.0f, 1.0f};
            auto pair = [&](J left, const char* nameL, const char* nameR, J parent, vec3 at) { put(sided(left, s), l ? nameL : nameR, parent, at * m); };
            pair(J::EyeL, "left eye", "right eye", J::Head, body::kEye);
            pair(J::LidL, "left lid", "right lid", J::Head, body::kEye);
            pair(J::BrowL, "left brow", "right brow", J::Head, {0.062f, 1.512f, 0.150f});
            const vec3 elbow = body::kShoulder + body::kUpperArm * body::kUpperArmWay, wrist = elbow + body::kForearm * body::kArmWay;
            pair(J::ClavicleL, "left collarbone", "right collarbone", J::Chest, {0.035f, 1.150f, 0.0f});
            pair(J::UpperArmL, "left upper arm", "right upper arm", sided(J::ClavicleL, s), body::kShoulder);
            pair(J::ForearmL, "left forearm", "right forearm", sided(J::UpperArmL, s), elbow);
            pair(J::HandL, "left hand", "right hand", sided(J::ForearmL, s), wrist);
            pair(J::FingersL, "left fingers", "right fingers", sided(J::HandL, s), wrist + 0.078f * body::kArmWay);
            pair(J::ThumbL, "left thumb", "right thumb", sided(J::HandL, s), wrist + 0.025f * body::kArmWay + vec3(0.004f, 0.004f, 0.026f));
            const vec3 knee = body::kHip + vec3(0.0f, -body::kThigh, 0.0f), ankle = knee - vec3(0.0f, body::kShin, 0.0f);
            pair(J::ThighL, "left thigh", "right thigh", J::Hips, body::kHip);
            pair(J::ShinL, "left shin", "right shin", sided(J::ThighL, s), knee);
            pair(J::FootL, "left foot", "right foot", sided(J::ShinL, s), ankle);
            pair(J::ToesL, "left toes", "right toes", sided(J::FootL, s), {ankle.x, 0.030f, body::kBall});
        }
        return a;
    }();
    return joints;
}

} // namespace ocean
