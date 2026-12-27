#include "engine/characters/parts/Shapes.hpp"

// Clothes, from the skin outwards: each layer lies a little further off the body than the one below.
namespace ocean {

using namespace parts;

namespace {

const Bind kTrunk = [](vec3 p) { return trunk(p); };
const Bind kSkirt = [](vec3 p) { return skirt(p); };

float sleeveFolds(vec3 p, float depth) {
    float d = 0.0f;
    for (const BodySide s : kBothSides) {
        const ArmSpace a(s);
        d += folds(p, a.shoulder, a.elbow, 0.86f, 0.075f, depth) + folds(p, a.elbow, a.wrist, 0.20f, 0.070f, depth) + folds(p, a.elbow, a.wrist, 0.86f, 0.050f, 0.8f * depth);
    }
    return d;
}

// The sleeves belong to the trunk of a garment, so the shoulder is one piece with it
void shoulders(Sculpt& s, float out) {
    for (const BodySide side : kBothSides) {
        const ArmSpace a(side);
        s.cone(a.shoulder - vec3(0.075f * sign(side), 0.004f, 0), a.shoulder - vec3(0.02f * sign(side), 0.0f, 0), 0.050f + out, 0.049f + out, a.clavicle(), 0.03f);
        s.cone(a.shoulder, a.upper(0.42f), 0.049f + out, 0.047f + out, a.upperArm(), 0.025f);
    }
}
void upperSleeve(Sculpt& s, const ArmSpace& a, float out, float to_) {
    s.cone(a.upper(0.10f), a.upper(0.55f), 0.0482f + out, 0.0468f + out, a.upperArm(), 0.0f);
    s.cone(a.upper(0.55f), a.upper(to_), 0.0468f + out, 0.0435f + out, a.upperArm(), 0.02f);
}
void hollow(Sculpt& s, vec3 end, vec3 inwards, float r) { // an opening the hand or foot comes out of: walls would be too thin to model, so it is only dark in there
    s.shade = [=, before = s.shade](vec3 p) {
        const vec3 q = p - end;
        const float h = glm::dot(q, inwards), side = glm::length(q - inwards * h);
        return (before ? before(p) : 1.0f) * glm::mix(0.35f, 1.0f, std::max(glm::smoothstep(0.80f * r, 1.02f * r, side), glm::smoothstep(0.006f, 0.012f, std::abs(h))));
    };
}
void longSleeves(PartBuilder& b, Paint paint, Weave weave, float out, float wide, bool cuffs, Look cuff) { // wide: at the wrist
    for (const BodySide side : kBothSides) {
        const ArmSpace a(side);
        Sculpt s(paint, weave);
        upperSleeve(s, a, out, 1.0f);
        s.cone(a.fore(0.0f), a.fore(0.50f), 0.0435f + out, 0.0425f + out, a.forearm(), 0.02f);
        s.cone(a.fore(0.50f), a.fore(0.93f), 0.0425f + out, 0.0300f + out + wide, a.forearm(), 0.03f);
        s.cut([&, end = a.fore(0.965f), way = a.along](vec3 p) { return -glm::dot(p - end, way); }, 0.004f);
        hollow(s, a.fore(0.965f), -a.along, 0.0290f + out + wide);
        s.relief = [](vec3 p) { return sleeveFolds(p, 0.0017f); };
        b.sculpt(s, 0.0118f);
        if (cuffs) b.lathe(a.fore(0.955f), {{0.0285f, 0.012f}, {0.0305f + out, 0.012f}, {0.0325f + out, 0.008f}, {0.0325f + out, -0.016f}, {0.0300f + out, -0.020f}}, a.forearm(), cuff, 20, a.axes);
    }
}
void buttons(PartBuilder& b, float x, float from, float to_, int count, float out, Look look, float r = 0.0075f) {
    const std::vector<Sculpt::Ring> rings = trunkRings(out, 0.72f, 1.17f);
    for (int i = 0; i < count; ++i) {
        const float y = glm::mix(from, to_, count > 1 ? static_cast<float>(i) / static_cast<float>(count - 1) : 0.0f);
        size_t k = 0;
        while (k + 2 < rings.size() && rings[k + 1].y < y) ++k;
        const float t = glm::clamp((y - rings[k].y) / (rings[k + 1].y - rings[k].y), 0.0f, 1.0f), rx = glm::mix(rings[k].rx, rings[k + 1].rx, t), rz = glm::mix(rings[k].rz, rings[k + 1].rz, t), z = glm::mix(rings[k].z, rings[k + 1].z, t);
        b.ball({x, y, z + rz * std::sqrt(std::max(1.0f - x * x / (rx * rx), 0.0f))}, {r, r, 0.5f * r}, kTrunk, look, 5);
    }
}

// --- Shirts
Sculpt shirtBody(Paint paint, Weave weave, float out, float hem, float loose, float open) { // open: how far down the neck
    Sculpt s(paint, weave);
    s.loft(trunkRings(out, hem, 1.187f, loose), kTrunk, 0.0f);
    shoulders(s, out);
    s.cut([=](vec3 p) { // the neck
        const vec3 q = (p - vec3(0, 1.215f, -0.004f)) / vec3(0.066f, 0.050f, 0.064f);
        return (glm::length(q) - 1.0f) * 0.05f;
    }, 0.006f);
    if (open > 0.0f) s.cut([=](vec3 p) { return std::max((std::abs(p.x) - 0.052f * glm::clamp((p.y - (1.175f - open)) / open, -1.0f, 1.0f)) * 0.8f, 0.03f - p.z); }, 0.004f);
    s.relief = [=](vec3 p) { return 0.0018f * std::sin(34.0f * p.x + 20.0f * std::sin(9.0f * p.y)) * glm::smoothstep(1.02f, 0.90f, p.y) + sleeveFolds(p, 0.0017f); };
    return s;
}
void collar(PartBuilder& b, Look look, float spread) { // two leaves, folded down
    for (const float x : {-1.0f, 1.0f})
        b.sheet(12, 4, [=](float u, float v) {
            const float a = glm::mix(0.42f + 0.25f * spread, kPi, u), point = 0.055f * std::pow(1.0f - u, 4.0f);
            const float r = 0.064f + 0.030f * v, y = 1.222f - 0.004f * (1.0f - u) - (0.040f + point) * v;
            return vec3(x * r * std::sin(a), y, -0.006f + r * 0.98f * std::cos(a) + 0.018f * v * (1.0f - u));
        }, [](vec3 p) { return Weights::mix(trunk(p), Weights::to(J::Chest), 0.6f); }, look);
}
void shirt(PartBuilder& b) {
    b.sculpt(shirtBody(P::Top, W::Cloth, 0.010f, 0.84f, 0.012f, 0.085f), 0.0125f);
    collar(b, {P::Top, W::Cloth, 1.08f}, 1.0f);
    buttons(b, 0.0f, 0.93f, 1.06f, 3, 0.012f, {P::Leather, W::Plain, 1.7f}, 0.0065f);
}
void jersey(PartBuilder& b, Weave weave) {
    b.sculpt(shirtBody(P::Top, weave, 0.012f, 0.80f, 0.013f, 0.0f), 0.0125f);
    b.lathe({0, 1.180f, -0.006f}, {{0.070f, -0.010f}, {0.075f, 0.0f}, {0.069f, 0.016f}, {0.062f, 0.018f}}, kTrunk, {P::Top, W::Knit, 0.86f}, 26);
}
void jumper(PartBuilder& b) {
    b.sculpt(shirtBody(P::Top, W::Knit, 0.019f, 0.775f, 0.010f, 0.0f), 0.0125f);
    b.lathe({0, 1.185f, -0.006f}, {{0.080f, -0.018f}, {0.086f, -0.004f}, {0.076f, 0.040f}, {0.066f, 0.044f}, {0.062f, 0.030f}}, [](vec3 p) { return Weights::mix(trunk(p), Weights::to(J::Chest), 0.5f); }, {P::Top, W::Knit, 0.90f}, 26);
    const auto hem = trunkRings(0.021f, 0.782f, 0.90f, 0.010f).front();
    b.lathe({0, 0.785f, hem.z}, {{hem.rx - 0.004f, -0.018f}, {hem.rx + 0.004f, -0.014f}, {hem.rx + 0.004f, 0.016f}, {hem.rx - 0.003f, 0.020f}}, kTrunk, {P::Top, W::Knit, 0.84f}, 30, glm::mat3(1.0f), {1.0f, hem.rz / hem.rx});
}
void sleeveless(PartBuilder& b) {
    Sculpt s(P::Top, W::Cloth);
    s.loft(trunkRings(0.010f, 0.80f, 1.187f, 0.010f), kTrunk, 0.0f);
    for (const BodySide side : kBothSides) {
        const ArmSpace a(side);
        s.cone(a.shoulder - vec3(0.085f * sign(side), 0.002f, 0), a.shoulder - vec3(0.045f * sign(side), 0.0f, 0), 0.056f, 0.057f, a.clavicle(), 0.03f);
        s.cut([=](vec3 p) { return (0.146f - std::abs(p.x) * (p.x * sign(side) > 0 ? 1.0f : 0.0f)) + 0.12f * std::max(1.10f - p.y, 0.0f); }, 0.006f);
    }
    s.cut([](vec3 p) { return (glm::length((p - vec3(0, 1.215f, 0.012f)) / vec3(0.074f, 0.085f, 0.082f)) - 1.0f) * 0.07f; }, 0.006f);
    b.sculpt(s, 0.0122f);
}
void ruffled(PartBuilder& b) {
    b.sculpt(shirtBody(P::Top, W::Cloth, 0.011f, 0.84f, 0.018f, 0.0f), 0.0125f);
    b.lathe({0, 1.190f, -0.006f}, {{0.070f, -0.012f}, {0.071f, 0.020f}, {0.064f, 0.024f}}, kTrunk, {P::Top, W::Cloth, 1.05f}, 26);
    for (const float x : {-1.0f, 1.0f}) // the frill down the front
        b.sheet(26, 3, [=](float u, float v) { return vec3(x * (0.006f + 0.034f * v), 1.180f - 0.250f * u - 0.012f * v, 0.090f + 0.028f * std::sin(kPi * u) + 0.010f * v * std::sin(46.0f * u)); }, kTrunk, {P::Top, W::Cloth, 1.12f});
}
void rolled(PartBuilder& b) { // up to above the elbow
    for (const BodySide side : kBothSides) {
        const ArmSpace a(side);
        Sculpt s(P::Top, W::Cloth);
        upperSleeve(s, a, 0.011f, 0.88f);
        s.cut([end = a.upper(0.86f), way = glm::normalize(a.elbow - a.shoulder)](vec3 p) { return -glm::dot(p - end, way); }, 0.004f);
        s.relief = [](vec3 p) { return sleeveFolds(p, 0.0014f); };
        b.sculpt(s, 0.0118f);
        const vec3 way = glm::normalize(a.elbow - a.shoulder), side1 = glm::normalize(glm::cross(way, vec3(0, 0, 1)));
        b.lathe(a.upper(0.82f), {{0.042f, 0.022f}, {0.058f, 0.020f}, {0.0615f, 0.012f}, {0.0615f, -0.012f}, {0.057f, -0.018f}}, a.upperArm(), {P::Top, W::Cloth, 1.08f}, 20, glm::mat3(side1, way, glm::cross(side1, way)));
    }
}

// --- What goes over a shirt
void openFront(Sculpt& s, float gap, float spread, float below) { // spread: how much wider it gets above and below the closed part
    s.cut([=](vec3 p) {
        const float up = std::max(p.y - 1.02f, 0.0f), down = std::max(below - p.y, 0.0f);
        return std::max(std::abs(p.x) - gap - spread * up - 0.32f * down, 0.0f - p.z) * 0.85f;
    }, 0.004f);
}
void neckline(Sculpt& s, float r) {
    s.cut([=](vec3 p) { return (glm::length((p - vec3(0, 1.225f, 0.0f)) / vec3(r, 0.060f, r)) - 1.0f) * 0.055f; }, 0.005f);
}
void waistcoat(PartBuilder& b) {
    Sculpt s(P::Over, W::Cloth);
    s.loft(trunkRings(0.024f, 0.795f, 1.180f, 0.012f), kTrunk, 0.0f, 0.012f);
    for (const BodySide side : kBothSides) {
        const ArmSpace a(side);
        s.cone(a.shoulder - vec3(0.085f * sign(side), -0.004f, 0), a.shoulder - vec3(0.052f * sign(side), -0.002f, 0), 0.062f, 0.063f, a.clavicle(), 0.02f);
        s.cut([=](vec3 p) { return 0.142f - p.x * sign(side) + 0.10f * std::max(1.08f - p.y, 0.0f); }, 0.005f);
    }
    neckline(s, 0.080f);
    openFront(s, 0.004f, 0.42f, 0.845f);
    b.sculpt(s, 0.0118f);
    for (const float x : {-1.0f, 1.0f}) buttons(b, 0.024f * x, 0.865f, 1.01f, 4, 0.024f, {P::Metal, W::Metal}, 0.0072f);
}
void jacketSleeves(PartBuilder& b, bool turned) {
    longSleeves(b, P::Over, W::Cloth, 0.021f, 0.008f, false, {});
    if (!turned) return;
    for (const BodySide side : kBothSides) { // broad cuffs with buttons
        const ArmSpace a(side);
        b.lathe(a.fore(0.86f), {{0.050f, 0.030f}, {0.0665f, 0.031f}, {0.0705f, 0.022f}, {0.0660f, -0.024f}, {0.0600f, -0.030f}}, a.forearm(), {P::Over, W::Cloth, 0.72f}, 22, a.axes);
        for (const float t : {-0.012f, 0.012f}) b.ball(a.fore(0.86f) + a.back * 0.0685f + a.along * t, vec3(0.0075f), a.forearm(), {P::Metal, W::Metal}, 5);
    }
}
void lapels(PartBuilder& b, float low, Look look) {
    for (const float x : {-1.0f, 1.0f}) {
        b.sheet(14, 4, [=](float u, float v) { // from behind the neck down to where it closes
            const float a = glm::mix(kPi, 0.52f, glm::min(u * 2.0f, 1.0f)), t = glm::max(u * 2.0f - 1.0f, 0.0f);
            if (u <= 0.5f) {
                const float r = 0.078f + 0.038f * v;
                return vec3(x * r * std::sin(a), 1.232f - 0.050f * v - 0.018f * u, -0.006f + r * std::cos(a));
            }
            const float y = glm::mix(1.223f, low, t), wide = 0.042f * std::sin(kPi * (0.35f + 0.65f * t)) + 0.004f;
            const vec3 from = glm::mix(vec3(0.0388f, 1.223f, 0.0617f), vec3(0.012f, low, 0.126f), t), bulge = vec3(0.0f, 0.0f, 0.034f * std::sin(kPi * t));
            return vec3(x * (from.x + (wide + 0.019f * (1.0f - t)) * v), y - 0.048f * v * (1.0f - t), from.z + bulge.z + 0.006f * v - 0.012f * v * v);
        }, [](vec3 p) { return Weights::mix(trunk(p), Weights::to(J::Chest), glm::smoothstep(1.05f, 1.15f, p.y)); }, look);
    }
}
void jacket(PartBuilder& b) {
    Sculpt s(P::Over, W::Cloth);
    s.loft(trunkRings(0.025f, 0.80f, 1.186f, 0.012f), kTrunk, 0.0f, 0.013f);
    shoulders(s, 0.021f);
    neckline(s, 0.078f);
    openFront(s, 0.010f, 0.36f, 0.86f);
    s.relief = [](vec3 p) { return sleeveFolds(p, 0.0017f); };
    b.sculpt(s, 0.0122f);
    jacketSleeves(b, false);
    lapels(b, 1.02f, {P::Over, W::Cloth, 0.80f});
    for (const float x : {-1.0f, 1.0f}) buttons(b, 0.034f * x, 0.875f, 1.00f, 3, 0.027f, {P::Metal, W::Metal}, 0.0085f);
}
void longCoat(PartBuilder& b) {
    Sculpt s(P::Over, W::Cloth);
    std::vector<Sculpt::Ring> rings = trunkRings(0.026f, 0.86f, 1.186f, 0.008f);
    for (const Sculpt::Ring& r : {Sculpt::Ring{0.44f, 0.222f, 0.196f, -0.012f}, {0.58f, 0.202f, 0.170f, -0.010f}, {0.72f, 0.180f, 0.143f, -0.006f}, {0.81f, 0.167f, 0.130f, -0.004f}}) rings.push_back(r);
    s.loft(rings, kSkirt, 0.0f, 0.012f, [](vec3 p) { return 0.0060f * std::cos(9.0f * std::atan2(p.x, p.z)) * glm::smoothstep(0.80f, 0.48f, p.y); });
    shoulders(s, 0.021f);
    neckline(s, 0.078f);
    openFront(s, 0.014f, 0.34f, 0.86f);
    s.cut([](vec3 p) { return std::max(std::max(std::abs(p.x) - 0.006f - 0.06f * (0.72f - p.y), p.z + 0.02f), p.y - 0.72f); }, 0.004f); // the slit behind
    s.relief = [](vec3 p) { return sleeveFolds(p, 0.0017f); };
    b.sculpt(s, 0.0128f);
    jacketSleeves(b, true);
    lapels(b, 0.99f, {P::Over, W::Cloth, 0.70f});
    for (const float x : {-1.0f, 1.0f}) buttons(b, 0.044f * x, 0.875f, 1.03f, 4, 0.029f, {P::Metal, W::Metal}, 0.0088f);
}
void belt(PartBuilder& b, float y, float out, Look look, bool buckle) {
    const auto ring = trunkRings(out, y, y + 0.05f).front();
    b.lathe({0, y, ring.z}, {{ring.rx - 0.006f, -0.020f}, {ring.rx, -0.018f}, {ring.rx, 0.018f}, {ring.rx - 0.006f, 0.020f}}, kTrunk, look, 34, glm::mat3(1.0f), {1.0f, ring.rz / ring.rx});
    if (!buckle) return;
    const float z = ring.z + ring.rz + 0.003f;
    const std::vector<vec3> frame{{-0.022f, y - 0.021f, z}, {0.022f, y - 0.021f, z}, {0.022f, y + 0.021f, z}, {-0.022f, y + 0.021f, z}};
    b.tube(frame, {0.0050f}, kTrunk, {P::Metal, W::Metal}, 6, 1.0f, {0, 0, 1}, true);
    b.tube({{-0.022f, y, z}, {0.020f, y, z + 0.004f}}, {0.0035f}, kTrunk, {P::Metal, W::Metal}, 5);
}
void strap(PartBuilder& b, const std::function<vec3(float)>& way, float wide, Look look) { // wide band lying on the body
    b.sheet(26, 1, [=](float u, float v) {
        const vec3 p = way(u), d = way(std::min(u + 0.01f, 1.0f)) - way(std::max(u - 0.01f, 0.0f)), out = glm::normalize(vec3(p.x, 0.0f, 1.4f * p.z) + vec3(0, 1.6f * glm::smoothstep(1.13f, 1.21f, p.y), 0));
        return p + glm::normalize(glm::cross(d, out)) * wide * (v - 0.5f);
    }, [](vec3 p) { return Weights::mix(trunk(p), Weights::to(J::Chest), glm::smoothstep(1.02f, 1.12f, p.y)); }, look);
}
vec3 overShoulder(float u, float x0, float x1, float low, float out) { // from the front of the waist over the shoulder to the back
    const float a = kPi * u, y = low + (1.207f + out - low) * std::pow(std::sin(a), 0.52f), front = std::cos(a);
    const float deep = glm::mix(0.112f, 0.074f, glm::smoothstep(1.06f, 1.20f, y)) + out;
    return {glm::mix(x0, x1, u) + 0.012f * std::sin(a), y, std::copysign(std::pow(std::abs(front), 0.45f), front) * deep};
}
void braces(PartBuilder& b) {
    for (const float x : {-1.0f, 1.0f}) strap(b, [=](float u) { const vec3 p = overShoulder(u, 0.070f, 0.045f, 0.895f, 0.020f); return vec3(p.x * x, p.y, p.z); }, 0.026f, {P::Over, W::Leather});
    for (const float x : {-1.0f, 1.0f}) b.ball({0.070f * x, 0.905f, 0.121f}, {0.009f, 0.009f, 0.005f}, kTrunk, {P::Metal, W::Metal}, 5);
}
void apron(PartBuilder& b, bool overSkirt) {
    const float deep = overSkirt ? 0.27f : 0.16f, wide = overSkirt ? 0.23f : 0.12f;
    const auto front = [=](float x, float y, float out) {
        const auto r = trunkRings(out + (overSkirt ? 0.010f * glm::smoothstep(0.88f, 0.80f, y) : 0.0f), std::max(y, 0.86f), std::max(y, 0.86f) + 0.03f).front();
        const float flare = std::max(0.86f - y, 0.0f);
        return r.z + (r.rz + deep * flare) * std::sqrt(std::max(1.0f - x * x / ((r.rx + wide * flare) * (r.rx + wide * flare)), 0.02f));
    };
    b.sheet(18, 14, [=](float u, float v) { // the skirt of it
        const float y = glm::mix(0.895f, 0.44f, v), x = (2.0f * u - 1.0f) * glm::mix(0.118f, overSkirt ? 0.195f : 0.165f, v);
        return vec3(x, y, front(x, y, 0.030f) + 0.006f * v * std::cos(26.0f * u));
    }, kSkirt, {P::Over, W::Cloth});
    b.sheet(10, 6, [=](float u, float v) { const float y = glm::mix(1.115f, 0.89f, v), x = (2.0f * u - 1.0f) * glm::mix(0.070f, 0.105f, v); return vec3(x, y, front(x, y, 0.026f)); }, kTrunk, {P::Over, W::Cloth, 1.05f});
    b.sheet(8, 4, [=](float u, float v) { const float y = glm::mix(0.76f, 0.655f, v), x = (2.0f * u - 1.0f) * 0.066f; return vec3(x, y, front(x, y, 0.036f)); }, kSkirt, {P::Over, W::Cloth, 0.84f});
    belt(b, 0.892f, 0.030f, {P::Over, W::Cloth, 0.86f}, false);
    std::vector<vec3> neck;
    for (int i = 0; i <= 14; ++i) {
        const float a = kPi * static_cast<float>(i) / 14.0f;
        neck.push_back({0.068f * std::cos(a) * 1.05f, 1.112f + 0.095f * std::sin(a), 0.112f - 0.185f * std::sin(a)});
    }
    b.tube(neck, {0.0085f}, [](vec3) { return Weights::to(J::Chest); }, {P::Over, W::Cloth, 0.9f}, 6, 0.4f);
}
void shawl(PartBuilder& b) {
    Sculpt s(P::Over, W::Knit);
    const Bind upper = [](vec3 p) { // over the shoulders, a little with the arms
        const float arm = 0.55f * glm::smoothstep(0.11f, 0.20f, std::abs(p.x)) * glm::smoothstep(1.17f, 1.05f, p.y);
        return Weights::mix(Weights::to(J::Chest), Weights::to(p.x > 0.0f ? J::UpperArmL : J::UpperArmR), arm);
    };
    s.loft({{0.93f, 0.285f, 0.156f, -0.022f}, {1.00f, 0.284f, 0.148f, -0.012f}, {1.10f, 0.262f, 0.130f, -0.004f}, {1.170f, 0.200f, 0.110f, -0.004f}, {1.215f, 0.092f, 0.082f, -0.008f}}, upper, 0.0f, 0.013f);
    s.cut([](vec3 p) { return std::max(std::abs(p.x) - 0.012f - 0.75f * std::max(1.06f - p.y, 0.0f) - 0.45f * std::max(p.y - 1.11f, 0.0f), -p.z); }, 0.006f);
    s.cut([](vec3 p) { return p.y - 0.93f - 0.42f * std::abs(p.x) - 0.10f * glm::smoothstep(-0.05f, 0.08f, p.z); }, 0.006f); // to a point behind
    s.relief = [](vec3 p) { return 0.0030f * std::sin(50.0f * p.y + 14.0f * std::abs(p.x)); };
    b.sculpt(s, 0.0130f);
    b.ball({0, 1.085f, 0.126f}, {0.020f, 0.017f, 0.012f}, to(J::Chest), {P::Metal, W::Metal}, 6);
}

// --- Round the neck
void kerchief(PartBuilder& b) {
    Sculpt s(P::Neck, W::Cloth);
    s.loft({{1.170f, 0.094f, 0.080f, 0.004f}, {1.195f, 0.080f, 0.074f, 0.0f}, {1.222f, 0.068f, 0.066f, -0.004f}, {1.238f, 0.062f, 0.061f, -0.006f}}, [](vec3 p) { return Weights::mix(trunk(p), Weights::to(J::Chest), 0.45f); }, 0.0f, 0.010f);
    s.ball({0, 1.172f, 0.088f}, {0.019f, 0.017f, 0.015f}, to(J::Chest), 0.008f);
    s.relief = [](vec3 p) { return 0.0022f * std::sin(210.0f * p.y + 12.0f * p.x); };
    b.sculpt(s, 0.0098f);
    for (const float x : {-1.0f, 1.0f}) b.sheet(4, 5, [=](float u, float v) { return vec3(x * (0.008f + 0.034f * v) + 0.030f * (u - 0.5f) * (0.35f + v), 1.168f - 0.085f * v, 0.100f + 0.020f * v); }, to(J::Chest), {P::Neck, W::Cloth, 0.95f});
}
void scarf(PartBuilder& b) {
    Sculpt s(P::Neck, W::Knit);
    s.loft({{1.165f, 0.092f, 0.086f, 0.002f}, {1.190f, 0.100f, 0.094f, 0.004f}, {1.222f, 0.094f, 0.088f, 0.002f}, {1.250f, 0.080f, 0.076f, -0.002f}, {1.262f, 0.068f, 0.066f, -0.004f}}, [](vec3 p) { return Weights::mix(trunk(p), Weights::to(J::Chest), 0.4f); }, 0.0f, 0.020f);
    s.relief = [](vec3 p) { return 0.0050f * std::sin(130.0f * p.y + 3.0f * std::sin(2.0f * std::atan2(p.x, p.z))); };
    b.sculpt(s, 0.0108f);
    b.sheet(5, 14, [](float u, float v) { return vec3(0.040f + 0.056f * (u - 0.5f), 1.190f - 0.270f * v, 0.100f + 0.028f * std::sin(kPi * std::min(1.2f * v, 1.0f)) - 0.004f * std::abs(u - 0.5f)); }, kTrunk, {P::Neck, W::Stripes});
}
void beads(PartBuilder& b) {
    for (int i = 0; i < 22; ++i) {
        const float a = kTau * static_cast<float>(i) / 22.0f, front = 0.5f + 0.5f * std::cos(a);
        b.ball({0.096f * std::sin(a), 1.206f - 0.090f * front * front, -0.004f + glm::mix(0.080f, 0.124f, front) * std::cos(a)}, vec3(i == 0 ? 0.013f : 0.0085f), to(J::Chest), {i == 0 ? P::Metal : P::Neck, W::Metal, i % 2 ? 1.2f : 1.0f}, 5);
    }
}
void cravat(PartBuilder& b) {
    Sculpt s(P::Neck, W::Cloth);
    s.loft({{1.182f, 0.074f, 0.070f, 0.0f}, {1.215f, 0.070f, 0.068f, -0.002f}, {1.245f, 0.064f, 0.063f, -0.004f}}, [](vec3 p) { return trunk(p); }, 0.0f, 0.010f);
    s.ball({0, 1.198f, 0.078f}, {0.024f, 0.020f, 0.016f}, to(J::Chest), 0.008f);
    s.cone({0, 1.180f, 0.094f}, {0, 1.090f, 0.122f}, 0.018f, 0.030f, to(J::Chest), 0.01f);
    s.relief = [](vec3 p) { return 0.0040f * std::sin(150.0f * p.x + 20.0f * p.y) * glm::smoothstep(0.07f, 0.09f, p.z); };
    b.sculpt(s, 0.0092f);
}

// --- Legs
void trouserLegs(PartBuilder& b, float out, float hem, float wide, Weave weave, bool hollowed, float waist = 0.905f) { // wide: more at the hem
    Sculpt s(P::Bottom, weave);
    auto rings = trunkRings(out, 0.735f, waist);
    s.loft(rings, [](vec3 p) { // the seat goes along with the legs
        const float low = 0.55f * glm::smoothstep(0.79f, 0.72f, p.y), left = glm::smoothstep(-0.03f, 0.03f, p.x);
        return Weights{}.add(trunk(p), 1.0f - low).add(Weights::to(J::ThighL), low * left).add(Weights::to(J::ThighR), low * (1.0f - left));
    }, 0.0f);
    for (const BodySide side : kBothSides) {
        const Bind thigh = to(sided(J::ThighL, side)), shin = to(sided(J::ShinL, side));
        const vec3 h = bindOf(sided(J::ThighL, side)), k = bindOf(sided(J::ShinL, side)), a = bindOf(sided(J::FootL, side));
        const float x = sign(side), kneeOut = out + 0.30f * wide;
        s.cone(h + vec3(-0.012f * x, -0.020f, 0), glm::mix(h, k, 0.55f), 0.072f + out, 0.060f + kneeOut, thigh, 0.035f);
        s.cone(glm::mix(h, k, 0.55f), k, 0.060f + kneeOut, 0.050f + kneeOut, thigh, 0.02f);
        const float t = glm::clamp((k.y - hem) / (k.y - a.y), 0.0f, 1.0f);
        if (t > 0.02f) s.cone(k, glm::mix(k, a, t) + vec3(0, 0, -0.004f), 0.050f + kneeOut, glm::mix(0.050f, 0.040f, t) + out + wide, shin, 0.02f);
        if (hollowed) hollow(s, {k.x, hem, k.z - 0.004f * t}, vec3(0, 1, 0), glm::mix(0.050f, 0.040f, t) + 0.9f * out + wide);
    }
    s.cut([=](vec3 p) { return p.y - hem; }, 0.004f);
    s.cut([](vec3 p) { return std::max(std::abs(p.x) - 0.006f, p.y - 0.70f); }, 0.010f);
    s.relief = [=](vec3 p) {
        float d = 0.0f;
        for (const float x : {-1.0f, 1.0f}) {
            if (p.x * x < 0.0f) continue;
            const vec3 k{0.085f * x, 0.425f, 0.0f};
            d += folds(p, k + vec3(0, 0.3f, 0), k, 0.27f, 0.075f, 0.0019f) + folds(p, k, k - vec3(0, 0.34f, 0), k.y - hem - 0.05f, 0.065f, 0.0022f);
        }
        return d;
    };
    b.sculpt(s, 0.0128f);
}
void waistband(PartBuilder& b, Look look, float out = 0.0165f) {
    const auto ring = trunkRings(out, 0.895f, 0.93f).front();
    b.lathe({0, 0.895f, ring.z}, {{ring.rx - 0.004f, -0.014f}, {ring.rx, -0.012f}, {ring.rx, 0.010f}, {ring.rx - 0.008f, 0.013f}}, kTrunk, look, 30, glm::mat3(1.0f), {1.0f, ring.rz / ring.rx});
}
void trousers(PartBuilder& b, bool tucked) { // into boots
    tucked ? trouserLegs(b, 0.012f, 0.255f, -0.016f, W::Cloth, false) : trouserLegs(b, 0.012f, 0.085f, 0.014f, W::Cloth, true);
    waistband(b, {P::Bottom, W::Cloth, 0.85f});
}
void breeches(PartBuilder& b) {
    trouserLegs(b, 0.018f, 0.385f, 0.004f, W::Cloth, false), waistband(b, {P::Bottom, W::Cloth, 0.85f}, 0.0215f);
    for (const BodySide side : kBothSides) {
        const vec3 k = bindOf(sided(J::ShinL, side));
        b.lathe({k.x, 0.385f, k.z - 0.002f}, {{0.050f, 0.016f}, {0.061f, 0.013f}, {0.061f, -0.013f}, {0.050f, -0.016f}}, to(sided(J::ShinL, side)), {P::Bottom, W::Cloth, 0.75f}, 20);
        b.ball({k.x + 0.058f * sign(side), 0.385f, k.z}, {0.006f, 0.010f, 0.010f}, to(sided(J::ShinL, side)), {P::Metal, W::Metal}, 5);
    }
}
void slops(PartBuilder& b) { trouserLegs(b, 0.018f, 0.250f, 0.038f, W::Stripes, true), waistband(b, {P::Bottom, W::Cloth, 0.8f}, 0.0215f); }
void shorts(PartBuilder& b) { trouserLegs(b, 0.014f, 0.455f, 0.016f, W::Cloth, true), waistband(b, {P::Leather, W::Leather, 1.4f}, 0.0185f); }
void patched(PartBuilder& b, bool tucked) {
    trousers(b, tucked);
    const auto patch = [&](BodySide side, float y, float turn, float w, float h, Look look) {
        const vec3 h0 = bindOf(sided(J::ThighL, side)), k = bindOf(sided(J::ShinL, side));
        const float r = (y > k.y ? glm::mix(0.074f, 0.0865f, glm::clamp((y - k.y) / (h0.y - k.y), 0.0f, 1.0f)) : 0.072f) + 0.0005f;
        b.sheet(6, 5, [=](float u, float v) { const float a = turn + (u - 0.5f) * w / r; return vec3(k.x + r * std::sin(a), y + (v - 0.5f) * h + 0.006f * (u - 0.5f), k.z + r * std::cos(a)); },
                [=](vec3 p) { return Weights::mix(Weights::to(sided(J::ShinL, side)), Weights::to(sided(J::ThighL, side)), glm::smoothstep(0.40f, 0.455f, p.y)); }, look);
    };
    patch(BodySide::Left, 0.455f, 0.15f, 0.075f, 0.085f, {P::Leather, W::Cloth, 2.0f});
    patch(BodySide::Right, 0.560f, -0.55f, 0.060f, 0.060f, {P::Neck, W::Checks});
}
void skirtOf(PartBuilder& b, float hem, float flare, float pleats, float depth) {
    Sculpt s(P::Bottom, W::Cloth);
    std::vector<Sculpt::Ring> rings = trunkRings(0.013f, 0.82f, 0.905f);
    const float t = (0.82f - hem) / 0.68f;
    rings.push_back({hem, 0.152f + flare * t, 0.118f + flare * t, -0.006f});
    rings.push_back({glm::mix(hem, 0.82f, 0.45f), 0.152f + 0.66f * flare * t, 0.118f + 0.66f * flare * t, -0.005f});
    rings.push_back({glm::mix(hem, 0.82f, 0.80f), 0.152f + 0.26f * flare * t, 0.118f + 0.26f * flare * t, -0.004f});
    s.loft(rings, kSkirt, 0.0f, 0.012f, [=](vec3 p) { return depth * std::cos(pleats * std::atan2(p.x, p.z) + 1.5f * std::sin(3.0f * p.y)) * glm::smoothstep(0.86f, hem + 0.12f, p.y); });
    b.sculpt(s, 0.0135f);
    waistband(b, {P::Bottom, W::Cloth, 0.82f});
}

// --- Feet
void soleOf(PartBuilder& b, BodySide side, float out, float heel, Look look) {
    const float x = bindOf(sided(J::FootL, side)).x;
    Sculpt s(look.paint, look.weave);
    s.shade = [k = look.shade](vec3) { return k; };
    s.ball({x, 0.004f, -0.028f}, {0.035f + out, 0.022f, 0.036f + out}, to(sided(J::FootL, side)), 0.0f);
    s.cone({x, 0.0f, -0.02f}, {x, 0.0f, 0.085f}, 0.034f + 0.4f * out, 0.040f + 0.6f * out, to(sided(J::FootL, side)), 0.02f);
    s.ball({x, 0.002f, 0.104f}, {0.044f + out, 0.020f, 0.044f + out}, to(sided(J::ToesL, side)), 0.02f);
    s.cut([](vec3 p) { return p.y - 0.0005f; }, 0.002f);
    s.cutAbove({0, 0.015f + heel, 0}, {0, 1, 0}, 0.002f);
    b.sculpt(s, 0.0098f);
}
Sculpt upperOf(BodySide side, Weave weave, float out, float ankle) { // of a shoe
    const vec3 a = bindOf(sided(J::FootL, side));
    const Bind foot = to(sided(J::FootL, side)), toes = to(sided(J::ToesL, side)), shin = to(sided(J::ShinL, side));
    Sculpt s(P::Shoes, weave);
    s.ball({a.x, 0.040f, -0.026f}, vec3(0.034f, 0.042f, 0.036f) + out, foot, 0.0f);
    s.cone({a.x, 0.064f, 0.004f}, {a.x, 0.036f, 0.090f}, 0.036f + out, 0.031f + out, foot, 0.03f);
    s.ball({a.x, 0.031f, 0.106f}, vec3(0.043f, 0.030f, 0.042f) + out, toes, 0.035f);
    if (ankle > 0.0f) s.cone({a.x, 0.085f, 0}, {a.x, ankle, -0.002f}, 0.036f + out, 0.040f + out, shin, 0.03f);
    s.cut([](vec3 p) { return p.y - 0.010f; }, 0.003f);
    return s;
}
void shoes(PartBuilder& b) {
    for (const BodySide side : kBothSides) {
        const float x = bindOf(sided(J::FootL, side)).x;
        Sculpt s = upperOf(side, W::Leather, 0.004f, 0.0f);
        s.cutAbove({0, 0.076f, 0}, {0, 1, 0.25f}, 0.004f);
        b.sculpt(s, 0.0092f);
        soleOf(b, side, 0.006f, 0.0f, {P::Leather, W::Leather, 0.7f});
        b.tube({{x - 0.017f, 0.073f, 0.060f}, {x + 0.017f, 0.073f, 0.060f}, {x + 0.017f, 0.060f, 0.080f}, {x - 0.017f, 0.060f, 0.080f}}, {0.0036f}, to(sided(J::FootL, side)), {P::Metal, W::Metal}, 5, 1.0f, {0, 1, 0}, true);
        // stockings
        Sculpt sock(P::White, W::Knit);
        sock.cone({x, 0.060f, 0.0f}, {x, 0.150f, -0.004f}, 0.0365f, 0.0385f, to(sided(J::ShinL, side)), 0.0f);
        sock.cone({x, 0.060f, 0.0f}, {x, 0.050f, 0.05f}, 0.036f, 0.028f, to(sided(J::FootL, side)), 0.02f);
        b.sculpt(sock, 0.0110f);
    }
}
void bootOf(PartBuilder& b, BodySide side, float top, bool turned) {
    const float x = bindOf(sided(J::FootL, side)).x;
    const Bind shin = to(sided(J::ShinL, side));
    Sculpt s = upperOf(side, W::Leather, 0.006f, 0.20f);
    s.cone({x, 0.19f, -0.007f}, {x, top - 0.02f, -0.007f}, 0.053f, turned ? 0.067f : 0.066f, shin, 0.02f);
    s.cutAbove({0, top - 0.02f, 0}, {0, 1, 0}, 0.003f);
    hollow(s, {x, top - 0.02f, -0.007f}, {0, -1, 0}, turned ? 0.065f : 0.064f);
    s.relief = [=](vec3 p) { return folds(p, {x, 0.30f, 0}, {x, 0.08f, 0}, 0.165f, 0.050f, 0.0032f); };
    b.sculpt(s, 0.0102f);
    soleOf(b, side, 0.008f, 0.0f, {P::Shoes, W::Leather, 0.45f});
    if (turned) b.lathe({x, top - 0.035f, -0.007f}, {{0.058f, 0.022f}, {0.072f, 0.024f}, {0.078f, 0.016f}, {0.073f, -0.040f}, {0.067f, -0.044f}}, shin, {P::Shoes, W::Leather, 1.35f}, 22);
    else b.lathe({x, top - 0.028f, -0.007f}, {{0.060f, 0.012f}, {0.0705f, 0.010f}, {0.0705f, -0.012f}, {0.065f, -0.015f}}, shin, {P::Shoes, W::Leather, 0.75f}, 22);
}
void sandals(PartBuilder& b) {
    for (const BodySide side : kBothSides) {
        const float x = bindOf(sided(J::FootL, side)).x;
        soleOf(b, side, 0.007f, -0.006f, {P::Leather, W::Leather, 1.5f});
        auto across = [&](float z, float high, float half, const Bind& bind) {
            std::vector<vec3> line;
            for (int i = 0; i <= 10; ++i) {
                const float a = kPi * static_cast<float>(i) / 10.0f;
                line.push_back({x + half * std::cos(a), 0.006f + high * std::pow(std::sin(a), 0.7f), z});
            }
            b.tube(line, {0.0090f}, bind, {P::Shoes, W::Leather}, 6, 0.40f, {0, 0, 1});
        };
        across(0.092f, 0.048f, 0.047f, to(sided(J::ToesL, side))), across(0.040f, 0.074f, 0.041f, to(sided(J::FootL, side)));
        b.lathe({x, 0.094f, -0.004f}, {{0.0355f, -0.007f}, {0.0385f, -0.006f}, {0.0385f, 0.006f}, {0.0355f, 0.007f}}, to(sided(J::ShinL, side)), {P::Shoes, W::Leather}, 18);
    }
}
void pegLeg(PartBuilder& b) {
    bootOf(b, BodySide::Left, 0.30f, true);
    const vec3 k = bindOf(J::ShinR);
    b.lathe({k.x, 0.0f, k.z}, {{0.0f, 0.0f}, {0.017f, 0.0f}, {0.019f, 0.012f}, {0.017f, 0.05f}, {0.021f, 0.17f}, {0.034f, 0.255f}, {0.052f, 0.300f}, {0.058f, 0.345f}, {0.056f, 0.40f}, {0.04f, 0.41f}}, to(J::ShinR), {P::Leather, W::Leather, 1.9f}, 18);
    b.lathe({k.x, 0.33f, k.z}, {{0.050f, -0.012f}, {0.0595f, -0.010f}, {0.0605f, 0.010f}, {0.050f, 0.012f}}, to(J::ShinR), {P::Metal, W::Metal}, 18);
}

} // namespace

void addClothes(PartList& list) {
    auto put = [&](const char* id, std::function<void(PartBuilder&)> make) { list.push_back({id, std::move(make)}); };
    put("top/0", shirt), put("top/1", shirt), put("top/2", [](PartBuilder& b) { jersey(b, W::Stripes); }), put("top/3", jumper), put("top/4", sleeveless), put("top/5", ruffled);
    put("sleeves/0", [](PartBuilder& b) { longSleeves(b, P::Top, W::Cloth, 0.011f, 0.006f, true, {P::Top, W::Cloth, 1.08f}); });
    put("sleeves/1", rolled);
    put("sleeves/2", [](PartBuilder& b) { longSleeves(b, P::Top, W::Stripes, 0.011f, 0.002f, false, {}); });
    put("sleeves/3", [](PartBuilder& b) { longSleeves(b, P::Top, W::Knit, 0.018f, 0.002f, true, {P::Top, W::Knit, 0.84f}); });
    put("sleeves/5", [](PartBuilder& b) {
        longSleeves(b, P::Top, W::Cloth, 0.014f, 0.012f, false, {});
        for (const BodySide side : kBothSides) { // a frill at the wrist
            const ArmSpace a(side);
            b.sheet(30, 3, [&](float u, float v) { const float t = kTau * u, r = 0.034f + 0.022f * v + 0.006f * v * std::sin(9.0f * t); return a.fore(0.93f) + a.along * (0.050f * v) + r * (a.thumb * std::cos(t) + a.back * std::sin(t)); }, a.forearm(), {P::Top, W::Cloth, 1.12f});
        }
    });
    put("over/1", waistcoat), put("over/2", jacket), put("over/3", longCoat), put("over/4", braces), put("over/5", [](PartBuilder& b) { apron(b, false); }), put("over/5+skirt", [](PartBuilder& b) { apron(b, true); }), put("over/6", shawl);
    put("over/7", [](PartBuilder& b) { belt(b, 0.885f, 0.0235f, {P::Over, W::Leather}, true); }), put("over/7+jumper", [](PartBuilder& b) { belt(b, 0.885f, 0.036f, {P::Over, W::Leather}, true); });
    put("neck/1", kerchief), put("neck/2", scarf), put("neck/3", beads), put("neck/4", cravat);
    put("bottom/0", [](PartBuilder& b) { trousers(b, false); }), put("bottom/0+boots", [](PartBuilder& b) { trousers(b, true); }), put("bottom/1", breeches), put("bottom/2", slops), put("bottom/3", shorts);
    put("bottom/4", [](PartBuilder& b) { skirtOf(b, 0.115f, 0.135f, 11.0f, 0.0085f); }), put("bottom/5", [](PartBuilder& b) { skirtOf(b, 0.40f, 0.150f, 13.0f, 0.0070f); });
    put("bottom/6", [](PartBuilder& b) { patched(b, false); }), put("bottom/6+boots", [](PartBuilder& b) { patched(b, true); });
    put("shoes/1", shoes);
    put("shoes/2", [](PartBuilder& b) { for (const BodySide s : kBothSides) bootOf(b, s, 0.30f, true); });
    put("shoes/3", [](PartBuilder& b) { for (const BodySide s : kBothSides) bootOf(b, s, 0.375f, false); });
    put("shoes/4", sandals), put("shoes/5", pegLeg);
}

} // namespace ocean
