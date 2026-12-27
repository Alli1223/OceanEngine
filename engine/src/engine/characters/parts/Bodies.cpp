#include "engine/characters/parts/Shapes.hpp"

// Skin: hands, arms, legs and feet.
namespace ocean {

using namespace parts;

namespace {

void hand(Sculpt& s, const ArmSpace& a) {
    const Bind fingers = to(sided(J::FingersL, a.side)), thumb = to(sided(J::ThumbL, a.side));
    s.cone(a.at(-0.03f), a.at(0.012f), 0.027f, 0.024f, a.forearm(), 0.0f);
    s.block(a.at(0.045f), {0.034f, 0.037f, 0.0165f}, 0.015f, a.hand(), 0.022f, a.axes);
    s.ball(a.at(0.030f, 0.022f, -0.009f), {0.017f, 0.024f, 0.016f}, a.hand(), 0.012f, a.axes); // ball of the thumb
    const std::array<float, 4> length{0.047f, 0.055f, 0.051f, 0.039f};
    for (size_t i = 0; i < 4; ++i) {
        const float t = 0.0255f - 0.0172f * static_cast<float>(i);
        const vec3 knuckle = a.at(0.076f, t, 0.001f), middle = a.at(0.076f + 0.55f * length[i], 1.06f * t, -0.003f), tip = a.at(0.076f + length[i], 1.08f * t, -0.012f);
        s.cone(knuckle, middle, 0.0105f, 0.0100f, fingers, 0.006f);
        s.cone(middle, tip, 0.0100f, 0.0088f, fingers, 0.004f);
    }
    s.cone(a.at(0.026f, 0.030f, -0.004f), a.at(0.050f, 0.050f, -0.008f), 0.0135f, 0.0115f, thumb, 0.012f);
    s.cone(a.at(0.050f, 0.050f, -0.008f), a.at(0.077f, 0.056f, -0.013f), 0.0115f, 0.0095f, thumb, 0.004f);
}

void foreArm(Sculpt& s, const ArmSpace& a) {
    s.cone(a.fore(0.0f), a.fore(0.45f), 0.0385f, 0.0385f, a.forearm(), 0.02f);
    s.cone(a.fore(0.45f), a.fore(1.0f), 0.0385f, 0.0265f, a.forearm(), 0.03f);
}

vec3 hip(BodySide s) { return bindOf(sided(J::ThighL, s)); }
vec3 knee(BodySide s) { return bindOf(sided(J::ShinL, s)); }
vec3 ankle(BodySide s) { return bindOf(sided(J::FootL, s)); }

void leg(Sculpt& s, BodySide side) {
    const Bind thigh = to(sided(J::ThighL, side)), shin = to(sided(J::ShinL, side));
    const vec3 h = hip(side), k = knee(side), a = ankle(side);
    s.cone(h - vec3(0, 0.12f, 0), k, 0.066f, 0.049f, thigh, 0.02f);
    s.cone(k, glm::mix(k, a, 0.38f) + vec3(0, 0, -0.012f), 0.047f, 0.050f, shin, 0.02f); // the calf
    s.cone(glm::mix(k, a, 0.38f) + vec3(0, 0, -0.012f), a, 0.050f, 0.034f, shin, 0.03f);
}

void foot(Sculpt& s, BodySide side) {
    const Bind bone = to(sided(J::FootL, side)), toes = to(sided(J::ToesL, side)), shin = to(sided(J::ShinL, side));
    const vec3 a = ankle(side);
    const float in = -sign(side);
    s.cone(a + vec3(0, 0.05f, 0), a, 0.035f, 0.034f, shin, 0.0f);
    s.ball({a.x, 0.036f, -0.026f}, {0.034f, 0.036f, 0.036f}, bone, 0.03f);                                       // heel
    s.cone({a.x, 0.055f, 0.01f}, {a.x + 0.003f * in, 0.030f, 0.085f}, 0.036f, 0.030f, bone, 0.03f);
    s.ball({a.x, 0.024f, 0.098f}, {0.045f, 0.024f, 0.036f}, toes, 0.03f);                                        // the ball of it
    for (int i = 0; i < 5; ++i) {
        const float x = a.x + in * (0.030f - 0.0155f * static_cast<float>(i)), z = 0.142f - 0.0070f * static_cast<float>(i * i) * 0.45f, r = i == 0 ? 0.0145f : 0.0105f - 0.0005f * static_cast<float>(i);
        s.cone({x, r + 0.002f, 0.105f}, {x, r, z}, r, r, toes, 0.008f);
    }
    s.cut([](vec3 p) { return p.y - 0.001f; }, 0.004f);
}

} // namespace

void addBodies(PartList& list) {
    list.push_back({"hands", [](PartBuilder& b) {
        for (const BodySide side : kBothSides) {
            Sculpt s(P::Skin, W::Skin);
            hand(s, ArmSpace(side));
            b.sculpt(s, 0.0066f);
        }
    }});
    list.push_back({"arms/fore", [](PartBuilder& b) {
        for (const BodySide side : kBothSides) {
            Sculpt s(P::Skin, W::Skin);
            const ArmSpace a(side);
            s.cone(a.upper(0.72f), a.upper(1.0f), 0.042f, 0.040f, a.upperArm(), 0.0f);
            foreArm(s, a);
            b.sculpt(s, 0.012f);
        }
    }});
    list.push_back({"arms/bare", [](PartBuilder& b) {
        for (const BodySide side : kBothSides) {
            Sculpt s(P::Skin, W::Skin);
            const ArmSpace a(side);
            s.ball(a.shoulder + vec3(0.004f * sign(side), -0.006f, 0), vec3(0.055f, 0.055f, 0.052f), a.upperArm(), 0.0f);
            s.cone(a.shoulder - vec3(0.06f * sign(side), 0.0f, 0.0f), a.shoulder, 0.050f, 0.050f, a.clavicle(), 0.03f);
            s.cone(a.upper(0.1f), a.upper(0.5f), 0.048f, 0.046f, a.upperArm(), 0.03f);
            s.cone(a.upper(0.5f), a.upper(1.0f), 0.046f, 0.039f, a.upperArm(), 0.03f);
            foreArm(s, a);
            b.sculpt(s, 0.012f);
        }
    }});
    auto legs = [](PartBuilder& b, bool both, Paint paint, Weave weave) {
        for (const BodySide side : kBothSides) {
            if (!both && side == BodySide::Right) continue;
            Sculpt s(paint, weave);
            leg(s, side);
            b.sculpt(s, 0.013f);
        }
    };
    list.push_back({"legs/both", [=](PartBuilder& b) { legs(b, true, P::Skin, W::Skin); }});
    list.push_back({"legs/left", [=](PartBuilder& b) { legs(b, false, P::Skin, W::Skin); }});
    list.push_back({"legs/stockings", [=](PartBuilder& b) { legs(b, true, P::White, W::Knit); }});
    auto feet = [](PartBuilder& b, bool both) {
        for (const BodySide side : kBothSides) {
            if (!both && side == BodySide::Right) continue;
            Sculpt s(P::Skin, W::Skin);
            foot(s, side);
            b.sculpt(s, 0.0085f);
        }
    };
    list.push_back({"feet", [=](PartBuilder& b) { feet(b, true); }});
    list.push_back({"feet/left", [=](PartBuilder& b) { feet(b, false); }});
}

} // namespace ocean
