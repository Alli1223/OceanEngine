#include "engine/world/meshes/MeshBuilder.hpp"
#include "engine/world/meshes/Meshes.hpp"

#include <array>

// The crew: small, round and big-headed. Feet at the origin, facing +Z, 1.6 m to the top of the
// head. Clothes marked Cloth take the player's own colour; everything else depends on the look.
namespace ocean {

namespace {

constexpr MeshMaterial kStd = MeshMaterial::Standard, kLeg = MeshMaterial::Leg, kCloth = MeshMaterial::Cloth;
const vec3 kGold{0.80f, 0.50f, 0.10f}, kCream{0.84f, 0.76f, 0.60f}, kCoral{0.74f, 0.15f, 0.11f}, kInk{0.012f, 0.010f, 0.012f}, kLeather{0.17f, 0.075f, 0.030f};

struct Look {
    vec3 skin, hair, trousers, scarf;
};
const std::array<Look, 4> kLooks{{
    {{0.76f, 0.46f, 0.30f}, {0.16f, 0.060f, 0.022f}, {0.075f, 0.095f, 0.18f}, kCream},
    {{0.30f, 0.145f, 0.075f}, {0.060f, 0.034f, 0.028f}, {0.62f, 0.52f, 0.36f}, kCoral},
    {{0.82f, 0.55f, 0.40f}, {0.62f, 0.20f, 0.045f}, {0.11f, 0.20f, 0.11f}, {0.80f, 0.56f, 0.13f}},
    {{0.58f, 0.32f, 0.18f}, {0.66f, 0.63f, 0.58f}, {0.20f, 0.12f, 0.07f}, {0.09f, 0.25f, 0.30f}},
}};

void blob(MeshBuilder& b, vec3 centre, vec3 radii, vec3 color, MeshMaterial mat = kStd, int detail = 2) {
    b.sphere(centre, radii, detail, [&](vec3) { return color; }, mat);
}
void pipe(MeshBuilder& b, const std::vector<vec3>& spine, const std::vector<float>& radius, vec3 color, MeshMaterial mat = kStd, int segments = 12) {
    b.tube(spine, radius, segments, [&](int, int) { return color; }, mat);
}

void legs(MeshBuilder& b, const Look& look) {
    for (const float side : {1.0f, -1.0f}) {
        const uint32_t first = b.vertexCount();
        const float x = side * 0.108f;
        pipe(b, {{x, 0.26f, 0}, {x, 0.36f, 0}, {x * 0.98f, 0.52f, 0}, {x * 0.92f, 0.64f, 0}}, {0.088f, 0.112f, 0.115f, 0.105f}, look.trousers, kLeg);
        pipe(b, {{x, 0.05f, 0}, {x, 0.16f, 0}, {x, 0.27f, 0}}, {0.080f, 0.080f, 0.092f}, kLeather, kLeg);
        pipe(b, {{x, 0.245f, 0}, {x, 0.26f, 0}, {x, 0.315f, 0}, {x, 0.33f, 0}}, {0.095f, 0.112f, 0.118f, 0.100f}, kLeather * 1.9f, kLeg); // turned-down top
        blob(b, {x, 0.072f, 0.045f}, {0.088f, 0.074f, 0.145f}, kLeather, kLeg);
        blob(b, {x, 0.020f, 0.045f}, {0.093f, 0.020f, 0.150f}, kLeather * 0.45f, kLeg);
        b.setSway(first, [&](vec3 p) { return side * std::max(0.80f - p.y, 0.0f); });
    }
}

void arms(MeshBuilder& b, const Look& look, bool rolledUp) {
    for (const float side : {1.0f, -1.0f}) {
        const uint32_t first = b.vertexCount();
        const vec3 shoulder{side * 0.175f, 1.00f, 0}, elbow{side * 0.265f, 0.83f, 0.0f}, wrist{side * 0.300f, 0.67f, 0.025f};
        blob(b, shoulder, {0.085f, 0.080f, 0.085f}, vec3(0.92f), kCloth);
        if (rolledUp) {
            pipe(b, {shoulder, glm::mix(shoulder, elbow, 0.6f), elbow}, {0.078f, 0.080f, 0.082f}, vec3(0.92f), kCloth, 10);
            pipe(b, {elbow, glm::mix(elbow, wrist, 0.5f), wrist}, {0.056f, 0.054f, 0.048f}, look.skin, kLeg, 10);
        } else {
            pipe(b, {shoulder, elbow, glm::mix(elbow, wrist, 0.8f)}, {0.076f, 0.078f, 0.090f}, vec3(0.92f), kCloth, 10);
            pipe(b, {glm::mix(elbow, wrist, 0.58f), glm::mix(elbow, wrist, 0.92f)}, {0.099f, 0.104f}, kCream, kLeg, 10);
            blob(b, glm::mix(elbow, wrist, 0.75f) + vec3(side * 0.095f, 0, 0), vec3(0.018f), kGold, kLeg, 1);
        }
        blob(b, wrist + vec3(side * 0.006f, -0.045f, 0.008f), {0.058f, 0.066f, 0.062f}, look.skin, kLeg);
        blob(b, wrist + vec3(-side * 0.030f, -0.035f, 0.050f), {0.022f, 0.034f, 0.024f}, look.skin, kLeg, 1); // thumb
        b.setSway(first, [&](vec3 p) { return side * (10.0f + std::max(1.02f - p.y, 0.0f)); });
    }
}

void body(MeshBuilder& b, const Look& look) {
    pipe(b, {{0, 0.56f, 0}, {0, 0.62f, 0}, {0, 0.72f, 0.006f}, {0, 0.84f, 0.008f}, {0, 0.96f, 0}, {0, 1.05f, 0}, {0, 1.11f, 0}}, {0.150f, 0.198f, 0.218f, 0.212f, 0.186f, 0.150f, 0.090f}, vec3(0.92f), kCloth, 18);
    blob(b, {0, 0.885f, 0.075f}, {0.112f, 0.190f, 0.142f}, kCream); // shirt showing between the lapels
    for (const float y : {0.80f, 0.89f, 0.98f}) blob(b, {0, y, 0.213f - 1.7f * (y - 0.86f) * (y - 0.86f)}, vec3(0.014f), kGold, kStd, 1);
    pipe(b, {{0, 0.655f, 0.003f}, {0, 0.665f, 0.003f}, {0, 0.715f, 0.005f}, {0, 0.725f, 0.005f}}, {0.206f, 0.226f, 0.231f, 0.212f}, kLeather * 1.1f, kStd, 18);
    b.box({0, 0.69f, 0.232f}, {0.050f, 0.040f, 0.014f}, kGold, kStd);
    b.box({0, 0.69f, 0.245f}, {0.028f, 0.020f, 0.006f}, kLeather, kStd);
    blob(b, {0.19f, 0.645f, 0.10f}, {0.060f, 0.065f, 0.050f}, kLeather * 1.7f); // purse
    // Scarf with two loose ends
    blob(b, {0, 1.095f, 0.005f}, {0.158f, 0.062f, 0.148f}, look.scarf);
    blob(b, {0.055f, 1.070f, 0.140f}, {0.042f, 0.038f, 0.034f}, look.scarf * 0.85f, kStd, 1);
    b.box({0.085f, 0.985f, 0.180f}, {0.030f, 0.075f, 0.012f}, look.scarf * 0.92f, kStd, {1, -0.25f, 0}, {0.25f, 1, 0.25f});
    b.box({0.030f, 0.995f, 0.190f}, {0.026f, 0.065f, 0.012f}, look.scarf, kStd, {1, 0.15f, 0}, {-0.15f, 1, 0.25f});
}

void head(MeshBuilder& b, const Look& look, bool beard) {
    const vec3 c{0, 1.345f, 0.01f};
    blob(b, c, {0.252f, 0.238f, 0.235f}, look.skin, kStd, 3);
    for (const float side : {1.0f, -1.0f}) {
        blob(b, c + vec3(side * 0.245f, -0.015f, -0.01f), {0.035f, 0.052f, 0.040f}, look.skin * 0.95f); // ears
        const vec3 eye = c + vec3(side * 0.088f, 0.012f, 0.213f);
        blob(b, eye, {0.033f, 0.050f, 0.020f}, kInk);
        blob(b, eye + vec3(side * 0.004f + 0.009f, 0.020f, 0.017f), {0.0115f, 0.0145f, 0.006f}, vec3(0.95f), kStd, 1);
        blob(b, eye + vec3(-0.010f, -0.020f, 0.016f), {0.006f, 0.007f, 0.005f}, vec3(0.75f), kStd, 1);
        blob(b, c + vec3(side * 0.150f, -0.062f, 0.172f), {0.040f, 0.025f, 0.020f}, glm::mix(look.skin, vec3(0.85f, 0.16f, 0.13f), 0.45f)); // rosy cheeks
        b.box(eye + vec3(0, 0.083f, 0.000f), {0.034f, 0.010f, 0.012f}, look.hair * 0.85f, kStd, {1, side * -0.16f, side * -0.25f});
    }
    blob(b, c + vec3(0, -0.045f, 0.236f), {0.023f, 0.019f, 0.021f}, look.skin * 0.93f);
    if (!beard) {
        std::vector<vec3> smile;
        for (int i = 0; i <= 8; ++i) {
            const float a = (static_cast<float>(i) / 8.0f - 0.5f) * 2.0f;
            smile.push_back(c + vec3(a * 0.050f, -0.108f + 0.020f * a * a, 0.212f - 0.010f * a * a));
        }
        pipe(b, smile, std::vector<float>(smile.size(), 0.0065f), look.skin * 0.22f, kStd, 6);
        return;
    }
    blob(b, c + vec3(0, -0.155f, 0.105f), {0.185f, 0.150f, 0.135f}, look.hair);
    blob(b, c + vec3(0, -0.275f, 0.150f), {0.100f, 0.090f, 0.075f}, look.hair * 0.95f);
    for (const float side : {1.0f, -1.0f}) {
        blob(b, c + vec3(side * 0.205f, -0.075f, 0.070f), {0.055f, 0.105f, 0.080f}, look.hair * 0.97f);
        blob(b, c + vec3(side * 0.055f, -0.083f, 0.228f), {0.066f, 0.027f, 0.028f}, look.hair * 1.12f); // moustache
    }
}

void hairCap(MeshBuilder& b, const Look& look, float low) { // the back and sides of the head
    blob(b, {0, 1.300f, -0.058f}, {0.238f, 0.215f, 0.216f}, look.hair);
    b.sphere({0, 1.372f, -0.028f}, {0.268f, 0.242f, 0.246f}, 3, [&](vec3) { return look.hair; }, kStd, [&](vec3 d) {
        const float face = glm::smoothstep(0.15f, 0.45f, d.z) * (1.0f - glm::smoothstep(0.45f, 0.75f, d.y)); // leave the face free
        return (1.0f - 0.35f * face) * (1.0f - 0.25f * glm::smoothstep(0.12f, -0.12f, d.y + glm::mix(0.62f, -low, glm::smoothstep(-0.35f, 0.35f, d.z))));
    });
}

// Surface of revolution whose brim can be bent: height(angle), radius(angle).
void brim(MeshBuilder& b, vec3 centre, float inner, const std::function<float(float)>& radius, const std::function<float(float)>& lift, vec3 color, vec3 edge) {
    constexpr int kSteps = 36;
    for (int i = 0; i < kSteps; ++i) {
        const float a0 = static_cast<float>(i) / kSteps * 2.0f * kPi, a1 = static_cast<float>(i + 1) / kSteps * 2.0f * kPi;
        auto at = [&](float a, float t) {
            const float r = glm::mix(inner, radius(a), t);
            return centre + vec3(std::sin(a) * r, lift(a) * t * t, std::cos(a) * r);
        };
        b.flatQuad(at(a0, 0), at(a1, 0), at(a1, 0.55f), at(a0, 0.55f), color, kStd);
        b.flatQuad(at(a0, 0.55f), at(a1, 0.55f), at(a1, 0.9f), at(a0, 0.9f), color, kStd);
        b.flatQuad(at(a0, 0.9f), at(a1, 0.9f), at(a1, 1.0f), at(a0, 1.0f), edge, kStd);
    }
}

void tricorn(MeshBuilder& b) {
    const vec3 felt{0.055f, 0.050f, 0.095f}, c{0, 1.49f, -0.012f};
    // Corners ahead and to both sides; the edges between them are folded up.
    brim(b, c, 0.22f, [](float a) { return 0.345f + 0.075f * std::cos(3.0f * a); }, [](float a) { return 0.105f - 0.085f * std::cos(3.0f * a); }, felt * 1.25f, kGold);
    b.sphere(c + vec3(0, 0.015f, 0), {0.232f, 0.185f, 0.228f}, 3, [&](vec3 d) { return d.y < 0.24f ? kCoral : felt; }, kStd);
    blob(b, c + vec3(0.12f, 0.13f, 0.215f), vec3(0.028f), kGold, kStd, 1);
    for (int i = 0; i < 7; ++i) { // feather
        const float t = static_cast<float>(i) / 6.0f;
        blob(b, c + vec3(0.235f + 0.03f * t, 0.09f + 0.20f * t, 0.02f - 0.30f * t * t), vec3(0.018f, 0.048f, 0.050f) * (1.1f - 0.6f * t), glm::mix(kCream, vec3(0.10f, 0.42f, 0.40f), t), kStd, 1);
    }
}

void bandana(MeshBuilder& b, const Look& look) {
    b.sphere({0, 1.425f, -0.012f}, {0.278f, 0.214f, 0.262f}, 3, [&](vec3 d) { return (std::sin(11.0f * d.x) * std::sin(11.0f * d.y + 0.7f) * std::sin(11.0f * d.z) > 0.55f) ? kCream : look.scarf; }, kStd, [](vec3 d) { return d.y < -0.05f ? 0.80f : 1.0f; });
    pipe(b, {{0.0f, 1.445f, -0.02f}, {0.0f, 1.475f, -0.02f}}, {0.272f, 0.266f}, look.scarf * 0.80f, kStd, 24);
    blob(b, {0.19f, 1.42f, -0.20f}, {0.045f, 0.040f, 0.045f}, look.scarf * 0.85f);
    blob(b, {0.225f, 1.35f, -0.215f}, {0.034f, 0.080f, 0.022f}, look.scarf);
    blob(b, {0.170f, 1.33f, -0.250f}, {0.032f, 0.085f, 0.022f}, look.scarf * 0.9f);
    // Pony tail, and a gold ring in one ear
    pipe(b, {{0, 1.33f, -0.22f}, {0, 1.29f, -0.33f}, {0, 1.17f, -0.36f}, {0, 1.05f, -0.32f}}, {0.045f, 0.082f, 0.070f, 0.015f}, look.hair);
    std::vector<vec3> ring;
    for (int i = 0; i <= 10; ++i) ring.emplace_back(-0.268f, 1.255f + 0.030f * std::cos(static_cast<float>(i) * 0.2f * kPi), 0.03f * std::sin(static_cast<float>(i) * 0.2f * kPi));
    b.tube(ring, std::vector<float>(ring.size(), 0.008f), 5, [](int, int) { return kGold; }, kStd, false);
}

void strawHat(MeshBuilder& b, const Look& look) {
    const vec3 straw{0.80f, 0.55f, 0.20f}, c{0, 1.50f, -0.02f};
    brim(b, c, 0.20f, [](float) { return 0.43f; }, [](float a) { return -0.050f + 0.018f * std::sin(5.0f * a); }, straw, straw * 0.75f);
    b.sphere(c + vec3(0, 0.0f, 0), {0.222f, 0.165f, 0.222f}, 3, [&](vec3 d) { return d.y < 0.42f ? kCoral : straw * 1.05f; }, kStd);
    for (int i = 0; i < 5; ++i) { // daisy in the band
        const float a = static_cast<float>(i) * 0.4f * kPi;
        blob(b, c + vec3(-0.125f + 0.034f * std::cos(a), 0.045f + 0.034f * std::sin(a), 0.190f), {0.022f, 0.022f, 0.010f}, vec3(0.92f), kStd, 1);
    }
    blob(b, c + vec3(-0.125f, 0.045f, 0.200f), vec3(0.017f), kGold, kStd, 1);
    for (const float side : {1.0f, -1.0f}) { // two braids
        for (int i = 0; i < 4; ++i) blob(b, {side * (0.225f - 0.008f * static_cast<float>(i)), 1.245f - 0.066f * static_cast<float>(i), 0.055f + 0.018f * static_cast<float>(i)}, vec3(0.052f, 0.044f, 0.052f) * (1.0f - 0.08f * static_cast<float>(i)), look.hair * (i % 2 ? 0.92f : 1.06f));
        blob(b, {side * 0.198f, 0.995f, 0.115f}, {0.030f, 0.020f, 0.030f}, kCoral, kStd, 1);
        blob(b, {side * 0.196f, 0.955f, 0.118f}, {0.034f, 0.036f, 0.034f}, look.hair, kStd, 1);
    }
    for (const float x : {-0.09f, 0.0f, 0.09f}) blob(b, {x, 1.502f - 0.4f * x * x, 0.198f - 0.9f * x * x}, {0.062f, 0.040f, 0.036f}, look.hair);
}

void woollyHat(MeshBuilder& b) {
    const vec3 wool{0.10f, 0.34f, 0.38f};
    b.sphere({0, 1.455f, -0.015f}, {0.268f, 0.232f, 0.258f}, 3, [&](vec3 d) { return static_cast<int>((d.y + 1.0f) * 9.0f) % 3 == 0 ? kCream : wool; }, kStd, [](vec3 d) { return d.y < 0.0f ? 0.78f : 1.0f; });
    b.tube({{0, 1.435f, -0.012f}, {0, 1.448f, -0.012f}, {0, 1.505f, -0.012f}, {0, 1.518f, -0.012f}}, {0.250f, 0.278f, 0.276f, 0.250f}, 28, [&](int, int k) { return kCoral * (k % 2 ? 0.80f : 1.0f); }, kStd);
    b.sphere({0, 1.71f, -0.015f}, vec3(0.068f), 2, [&](vec3) { return kCream; }, kStd, [](vec3 d) { return 1.0f + 0.12f * std::sin(17.0f * d.x) * std::sin(15.0f * d.y + 1.0f) * std::sin(16.0f * d.z); }, true);
}

} // namespace

void meshSailor(MeshBuilder& b, int look) {
    const Look& l = kLooks[static_cast<size_t>(look)];
    legs(b, l);
    body(b, l);
    arms(b, l, look == 1 || look == 3);
    head(b, l, look == 3);
    hairCap(b, l, look == 2 ? -0.1f : 0.0f);
    switch (look) {
    case 0: tricorn(b); break;
    case 1: bandana(b, l); break;
    case 2: strawHat(b, l); break;
    default: woollyHat(b); break;
    }
}

} // namespace ocean
