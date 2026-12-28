#include "engine/world/meshes/MeshBuilder.hpp"
#include "engine/world/meshes/Meshes.hpp"

// Hand weapons, and what belongs to them in the villages: the weaponsmith's stall and things to practise on.
namespace ocean {

namespace {
constexpr MeshMaterial kStd = MeshMaterial::Standard;
const vec3 kSteel{0.50f, 0.52f, 0.54f}, kDark{0.055f, 0.057f, 0.065f}, kGilt{0.62f, 0.39f, 0.10f}, kLeather{0.16f, 0.065f, 0.035f}, kWalnut{0.23f, 0.105f, 0.045f}, kYew{0.40f, 0.20f, 0.075f}, kStraw{0.52f, 0.37f, 0.14f}, kPlank{0.33f, 0.20f, 0.115f}, kFeather{0.62f, 0.58f, 0.50f};
const vec3 kY{0, 1, 0};

void stick(MeshBuilder& b, const std::vector<vec3>& way, const std::vector<float>& radius, vec3 color, int sides = 8) {
    b.tube(way, radius, sides, [&](int, int) { return color; }, kStd);
}
// A flat blade along a line, sharp on both edges: its sides catch the light differently
struct Rib {
    vec3 at;
    float width, thick; // half, along Z and X
};
void blade(MeshBuilder& b, const std::vector<Rib>& ribs, vec3 color) {
    for (size_t i = 0; i + 1 < ribs.size(); ++i)
        for (const float x : {-1.0f, 1.0f})
            for (const float z : {-1.0f, 1.0f}) {
                const Rib &p = ribs[i], &q = ribs[i + 1];
                const vec3 a = p.at + vec3(0, 0, z * p.width), c = q.at + vec3(0, 0, z * q.width), d = q.at + vec3(x * q.thick, 0, 0), e = p.at + vec3(x * p.thick, 0, 0);
                const vec3 tone = color * (z > 0.0f ? 1.18f : 0.86f);
                if (x * z > 0.0f) b.flatQuad(a, e, d, c, tone, kStd);
                else b.flatQuad(a, c, d, e, tone, kStd);
            }
}
void grip(MeshBuilder& b, float from, float to, float r, vec3 color) { // bound with cord
    std::vector<vec3> way;
    std::vector<float> radius;
    const int n = static_cast<int>((to - from) / 0.011f);
    for (int i = 0; i <= n; ++i) way.push_back({0, glm::mix(from, to, static_cast<float>(i) / static_cast<float>(n)), 0}), radius.push_back(r * (i % 2 ? 1.0f : 0.88f));
    stick(b, way, radius, color, 8);
}
void barrel(MeshBuilder& b, float y, const std::vector<std::pair<float, float>>& profile, vec3 color) { // along Z: place, radius; the last one is inside the bore
    std::vector<vec3> spine;
    std::vector<float> radius;
    for (const auto& [z, r] : profile) spine.push_back({0, y, z + 0.0004f * static_cast<float>(spine.size())}), radius.push_back(r);
    b.tube(spine, radius, 12, [&](int i, int) { return i + 1 >= static_cast<int>(spine.size()) ? vec3(0.004f) : color; }, kStd);
}
void lock(MeshBuilder& b, vec3 at, float s) { // flintlock, on the right side
    b.box(at, vec3(0.004f, 0.016f, 0.055f) * s, kSteel * 0.8f, kStd);
    const vec3 out = at + vec3(-0.010f, 0, 0) * s;
    stick(b, {out + vec3(0, 0.0f, -0.030f) * s, out + vec3(0, 0.035f, -0.040f) * s, out + vec3(0, 0.055f, -0.022f) * s, out + vec3(0, 0.050f, -0.004f) * s}, {0.007f * s, 0.006f * s, 0.006f * s, 0.008f * s}, kSteel * 0.7f, 6); // the cock with its flint
    b.box(out + vec3(0, 0.030f, 0.022f) * s, vec3(0.008f, 0.020f, 0.004f) * s, kSteel, kStd, {1, 0, 0}, glm::normalize(vec3(0, 1, 0.3f)));
    b.box(out + vec3(0, 0.008f, 0.012f) * s, vec3(0.009f, 0.004f, 0.012f) * s, kGilt, kStd);
}
void guard(MeshBuilder& b, float z, float s, vec3 color) { // about the trigger
    stick(b, {{0, -0.012f * s, z + 0.040f * s}, {0, -0.040f * s, z + 0.030f * s}, {0, -0.044f * s, z}, {0, -0.028f * s, z - 0.028f * s}}, {0.0035f * s, 0.0035f * s, 0.0035f * s, 0.0035f * s}, color, 5);
    stick(b, {{0, -0.010f * s, z + 0.006f * s}, {0, -0.030f * s, z + 0.010f * s}}, {0.003f * s, 0.002f * s}, kSteel, 4);
}
void longGun(MeshBuilder& b, float fore) { // the stock: butt, wrist and fore-end, with the hand at the wrist
    const uint32_t wood = b.indexCount();
    const std::vector<std::tuple<float, float, float, float>> ribs{{-0.36f, -0.060f, 0.020f, 0.058f}, {-0.34f, -0.058f, 0.022f, 0.062f}, {-0.20f, -0.036f, 0.020f, 0.042f}, {-0.07f, -0.008f, 0.016f, 0.021f}, {0.02f, 0.004f, 0.018f, 0.022f}, {0.08f, 0.012f, 0.021f, 0.026f}, {0.22f, 0.018f, 0.019f, 0.019f}, {fore, 0.024f, 0.013f, 0.012f}}; // z, y, half width, half height
    for (size_t i = 0; i + 1 < ribs.size(); ++i) {
        const auto [z0, y0, w0, h0] = ribs[i];
        const auto [z1, y1, w1, h1] = ribs[i + 1];
        constexpr int kSides = 10;
        for (int k = 0; k < kSides; ++k) {
            const float a = 2.0f * kPi * static_cast<float>(k) / kSides, c = 2.0f * kPi * static_cast<float>(k + 1) / kSides;
            b.flatQuad({w0 * std::cos(a), y0 + h0 * std::sin(a), z0}, {w0 * std::cos(c), y0 + h0 * std::sin(c), z0}, {w1 * std::cos(c), y1 + h1 * std::sin(c), z1}, {w1 * std::cos(a), y1 + h1 * std::sin(a), z1}, kWalnut, kStd);
        }
    }
    b.grainWood(wood);
    b.box({0, -0.060f, -0.363f}, {0.021f, 0.058f, 0.005f}, kGilt, kStd);
}
void laid(MeshBuilder& b, uint32_t first, vec3 at, vec3 x, vec3 y) { // what has been built since `first`, with its axes along these
    const vec3 z = glm::cross(x, y);
    b.transform(first, [&](vec3 v) { return x * v.x + y * v.y + z * v.z; }, at);
}
} // namespace

void meshCutlass(MeshBuilder& b) {
    blade(b, {{{0, 0.055f, 0.000f}, 0.021f, 0.0045f}, {{0, 0.25f, 0.006f}, 0.023f, 0.0045f}, {{0, 0.45f, -0.002f}, 0.026f, 0.004f}, {{0, 0.60f, -0.024f}, 0.026f, 0.0035f}, {{0, 0.72f, -0.052f}, 0.002f, 0.001f}}, kSteel);
    grip(b, -0.060f, 0.045f, 0.0155f, kLeather);
    b.sphere({0, -0.070f, 0}, vec3(0.021f, 0.016f, 0.021f), 2, [](vec3) { return kGilt; }, kStd);
    b.box({0, 0.050f, 0.005f}, {0.030f, 0.005f, 0.050f}, kGilt, kStd);
    for (int i = 0; i < 3; ++i) { // a basket before the knuckles
        const float x = 0.022f * static_cast<float>(i - 1);
        stick(b, {{x, 0.048f, 0.048f}, {1.3f * x, 0.015f, 0.068f}, {1.2f * x, -0.035f, 0.058f}, {0.3f * x, -0.066f, 0.016f}}, {0.0055f, 0.0055f, 0.0055f, 0.0045f}, kGilt, 6);
    }
}
void meshRapier(MeshBuilder& b) {
    blade(b, {{{0, 0.050f, 0}, 0.012f, 0.0042f}, {{0, 0.55f, 0}, 0.0095f, 0.0038f}, {{0, 0.98f, 0}, 0.0065f, 0.0026f}, {{0, 1.06f, 0}, 0.0005f, 0.0005f}}, kSteel * 1.1f);
    grip(b, -0.065f, 0.040f, 0.0125f, kDark * 1.6f);
    b.sphere({0, -0.080f, 0}, vec3(0.017f, 0.022f, 0.017f), 2, [](vec3) { return kSteel; }, kStd);
    stick(b, {{0, 0.048f, -0.110f}, {0, 0.050f, 0}, {0, 0.048f, 0.110f}}, {0.0045f, 0.006f, 0.0045f}, kSteel, 6);
    for (const float z : {-0.112f, 0.112f}) b.sphere({0, 0.048f, z}, vec3(0.009f), 1, [](vec3) { return kGilt; }, kStd);
    stick(b, {{0, 0.046f, 0.060f}, {0, 0.010f, 0.066f}, {0, -0.045f, 0.045f}, {0, -0.074f, 0.010f}}, {0.004f, 0.004f, 0.004f, 0.004f}, kSteel, 6);
    std::vector<vec3> round; // rings about the fingers
    for (int i = 0; i <= 14; ++i) round.push_back({0.048f * std::cos(2.0f * kPi * static_cast<float>(i) / 14.0f), 0.066f, 0.048f * std::sin(2.0f * kPi * static_cast<float>(i) / 14.0f)});
    stick(b, round, std::vector<float>(round.size(), 0.0038f), kSteel, 5);
    for (int i = 0; i < 4; ++i) stick(b, {round[static_cast<size_t>(1 + 3 * i)], {0, 0.048f, 0}}, {0.0034f, 0.0034f}, kSteel, 5);
}
void meshGreatsword(MeshBuilder& b) { // the right hand sits below the guard, the left one 0.2 m further down
    blade(b, {{{0, 0.090f, 0}, 0.030f, 0.0065f}, {{0, 0.60f, 0}, 0.027f, 0.006f}, {{0, 1.08f, 0}, 0.020f, 0.0045f}, {{0, 1.22f, 0}, 0.001f, 0.0008f}}, kSteel);
    grip(b, -0.27f, 0.070f, 0.0165f, kLeather);
    stick(b, {{0, 0.105f, -0.165f}, {0, 0.080f, -0.05f}, {0, 0.080f, 0.05f}, {0, 0.105f, 0.165f}}, {0.010f, 0.012f, 0.012f, 0.010f}, kSteel * 0.75f, 8);
    for (const float z : {-0.172f, 0.172f}) b.sphere({0, 0.107f, z}, vec3(0.015f), 1, [](vec3) { return kGilt; }, kStd);
    b.sphere({0, -0.290f, 0}, vec3(0.020f, 0.030f, 0.030f), 2, [](vec3) { return kGilt; }, kStd);
}
void meshPistol(MeshBuilder& b) {
    const uint32_t wood = b.indexCount();
    stick(b, {{0, -0.085f, -0.050f}, {0, -0.080f, -0.046f}, {0, -0.03f, -0.018f}, {0, 0.018f, 0.012f}, {0, 0.028f, 0.08f}, {0, 0.028f, 0.24f}, {0, 0.028f, 0.245f}}, {0.012f, 0.024f, 0.019f, 0.022f, 0.020f, 0.014f, 0.004f}, kWalnut, 10);
    b.grainWood(wood);
    b.sphere({0, -0.090f, -0.052f}, vec3(0.026f, 0.020f, 0.026f), 2, [](vec3) { return kGilt; }, kStd);
    barrel(b, 0.044f, {{0.0f, 0.004f}, {0.002f, 0.0165f}, {0.10f, 0.014f}, {0.30f, 0.0115f}, {0.312f, 0.0145f}, {0.335f, 0.0145f}, {0.336f, 0.008f}, {0.30f, 0.007f}}, kDark * 2.2f);
    lock(b, {-0.022f, 0.034f, 0.045f}, 1.0f);
    guard(b, 0.040f, 1.0f, kGilt);
    stick(b, {{0, 0.012f, 0.06f}, {0, 0.014f, 0.315f}}, {0.0045f, 0.0045f}, kYew, 5); // ramrod
}
void meshMusket(MeshBuilder& b) {
    longGun(b, 0.80f);
    barrel(b, 0.044f, {{0.05f, 0.004f}, {0.052f, 0.0165f}, {0.30f, 0.0135f}, {0.96f, 0.0105f}, {0.975f, 0.0105f}, {0.976f, 0.007f}, {0.94f, 0.0065f}}, kDark * 2.4f);
    for (const float z : {0.40f, 0.62f, 0.78f}) barrel(b, 0.034f, {{z, 0.010f}, {z + 0.001f, 0.0215f}, {z + 0.020f, 0.0215f}, {z + 0.021f, 0.010f}}, kGilt);
    b.box({0, 0.058f, 0.955f}, {0.002f, 0.006f, 0.006f}, kGilt, kStd);
    lock(b, {-0.024f, 0.028f, 0.075f}, 1.1f);
    guard(b, 0.060f, 1.1f, kGilt);
    stick(b, {{0, 0.008f, 0.42f}, {0, 0.012f, 0.93f}}, {0.0045f, 0.0045f}, kSteel, 5);
}
void meshBlunderbuss(MeshBuilder& b) {
    longGun(b, 0.44f);
    barrel(b, 0.050f, {{0.05f, 0.005f}, {0.052f, 0.026f}, {0.13f, 0.0235f}, {0.135f, 0.026f}, {0.15f, 0.026f}, {0.155f, 0.021f}, {0.42f, 0.0205f}, {0.52f, 0.029f}, {0.585f, 0.046f}, {0.60f, 0.047f}, {0.601f, 0.038f}, {0.50f, 0.016f}}, kGilt);
    lock(b, {-0.026f, 0.030f, 0.080f}, 1.2f);
    guard(b, 0.060f, 1.1f, kSteel);
}
void meshBow(MeshBuilder& b, bool tall) { // the arrow lies on +X of the grip; the string goes from tip to tip (bowTip in ItemView.cpp)
    const float half = tall ? 0.88f : 0.58f;
    std::vector<vec3> way;
    std::vector<float> radius;
    for (int i = -12; i <= 12; ++i) {
        const float t = static_cast<float>(i) / 12.0f, u = std::abs(t);
        const float back = tall ? 0.17f * u * u : 0.24f * u * u - 0.10f * std::pow(u, 7.0f); // a short bow curls forward again at its ends
        way.push_back({0, half * t, -back}), radius.push_back(glm::mix(0.0155f, 0.0065f, std::pow(u, 1.3f)));
    }
    const uint32_t wood = b.indexCount();
    stick(b, way, radius, tall ? kYew : kYew * 0.72f, 8);
    b.grainWood(wood);
    grip(b, -0.060f, 0.060f, 0.0185f, kLeather);
    for (const float s : {-1.0f, 1.0f}) b.sphere(way[s < 0.0f ? 0 : way.size() - 1], vec3(0.0095f, 0.016f, 0.0095f), 1, [](vec3) { return vec3(0.55f, 0.48f, 0.36f); }, kStd); // horn
    if (!tall)
        for (const float y : {-0.34f, 0.34f}) stick(b, {{0, y - 0.02f, -0.083f}, {0, y + 0.02f, -0.083f}}, {0.0165f, 0.0165f}, vec3(0.30f, 0.055f, 0.035f), 8);
}
void meshBowString(MeshBuilder& b) { stick(b, {{0, 0, 0}, {0, 0, 1.0f}}, {0.0026f, 0.0026f}, {0.55f, 0.48f, 0.34f}, 5); }
void meshArrow(MeshBuilder& b) {
    stick(b, {{0, 0, -0.76f}, {0, 0, -0.05f}}, {0.0052f, 0.0052f}, kYew * 1.4f, 6);
    for (const float a : {0.0f, 0.5f * kPi}) { // the head
        const vec3 out{std::cos(a), std::sin(a), 0};
        for (const float s : {-1.0f, 1.0f}) b.flatTri({0, 0, 0.0f}, out * (0.017f * s) + vec3(0, 0, -0.055f), {0, 0, -0.062f}, kSteel, kStd), b.flatTri({0, 0, 0.0f}, {0, 0, -0.062f}, out * (0.017f * s) + vec3(0, 0, -0.055f), kSteel * 0.8f, kStd);
    }
    for (int i = 0; i < 3; ++i) {
        const float a = 0.5f * kPi + 2.0f * kPi * static_cast<float>(i) / 3.0f;
        const vec3 out{std::cos(a), std::sin(a), 0}, color = i ? kFeather : vec3(0.42f, 0.07f, 0.045f);
        const vec3 p{0, 0, -0.60f}, q = out * 0.028f + vec3(0, 0, -0.67f), r = out * 0.028f + vec3(0, 0, -0.745f), s{0, 0, -0.73f};
        b.flatQuad(p, q, r, s, color, kStd), b.flatQuad(p, s, r, q, color * 0.85f, kStd);
    }
}
void meshMusketBall(MeshBuilder& b) { b.sphere({0, 0, 0}, vec3(0.016f), 1, [](vec3) { return kDark * 1.6f; }, kStd); }
void meshShotTrail(MeshBuilder& b) {
    b.cone({0, 0, -0.02f}, {0, 0, -1.0f}, 0.0075f, 5, {0.80f, 0.78f, 0.72f}, kStd);
    b.cone({0, 0, -0.02f}, {0, 0, 0.0f}, 0.0075f, 5, {0.80f, 0.78f, 0.72f}, kStd);
}

void meshWeaponStall(MeshBuilder& b) { // a rack of arms behind a workbench, under a red awning
    const uint32_t wood = b.indexCount();
    for (const float x : {-1.20f, 1.20f}) {
        b.box({x, 1.22f, -0.55f}, {0.05f, 1.26f, 0.05f}, kPlank, kStd);
        b.box({x, 1.02f, 0.45f}, {0.04f, 1.06f, 0.04f}, kPlank, kStd);
    }
    for (int i = 0; i < 6; ++i) b.box({-1.0f + 0.4f * static_cast<float>(i), 1.10f, -0.60f}, {0.195f, 1.02f, 0.018f}, jitterColor(b.rng(), kPlank * 0.85f, 0.12f), kStd);
    for (const float y : {0.78f, 1.62f}) b.box({0, y, -0.545f}, {1.15f, 0.035f, 0.035f}, kPlank * 1.2f, kStd);
    for (int i = 0; i < 3; ++i) b.box({0, 0.82f, 0.05f + 0.16f * static_cast<float>(i)}, {1.18f, 0.03f, 0.076f}, jitterColor(b.rng(), kPlank * 1.25f, 0.1f), kStd);
    for (const float x : {-1.0f, 1.0f}) b.box({x, 0.40f, 0.21f}, {0.05f, 0.40f, 0.18f}, kPlank, kStd);
    b.grainWood(wood);
    const auto shown = [&](void (*make)(MeshBuilder&), vec3 at, vec3 x, vec3 y) { // one of the things for sale
        const uint32_t first = b.vertexCount();
        make(b);
        laid(b, first, at, x, y);
    };
    const vec3 back{0, 0, -1};
    shown(meshCutlass, {-0.98f, 0.98f, -0.48f}, back, {0, 1, 0});
    shown(meshRapier, {-0.70f, 0.92f, -0.48f}, back, {0, 1, 0});
    shown(meshGreatsword, {-0.38f, 1.00f, -0.48f}, back, {0, 1, 0});
    shown([](MeshBuilder& m) { meshBow(m, false); }, {0.02f, 1.24f, -0.50f}, back, {0, 1, 0});
    shown([](MeshBuilder& m) { meshBow(m, true); }, {0.36f, 1.26f, -0.50f}, back, {0, 1, 0});
    shown(meshMusket, {0.72f, 1.06f, -0.49f}, {0, 0, -1}, {-1, 0, 0});  // muzzle up
    shown(meshBlunderbuss, {0.98f, 1.10f, -0.49f}, {0, 0, -1}, {-1, 0, 0});
    shown(meshPistol, {0.55f, 0.885f, 0.16f}, {0, -1, 0}, {0, 0, 1}); // on the bench
    shown(meshCutlass, {-0.75f, 0.868f, 0.18f}, {0, 1, 0}, {1, 0, 0});
    for (int i = 0; i < 7; ++i) { // a quiver of arrows beside it
        const float a = 0.9f * static_cast<float>(i);
        const vec3 at{1.02f + 0.03f * std::cos(a), 0.0f, 0.62f + 0.03f * std::sin(a)};
        stick(b, {at + vec3(0, 0.2f, 0), at + vec3(0.03f * std::cos(a), 0.92f, 0.03f * std::sin(a))}, {0.006f, 0.006f}, kYew * 1.3f, 5);
        b.box(at + vec3(0.03f * std::cos(a), 0.86f, 0.03f * std::sin(a)), {0.018f, 0.055f, 0.002f}, i % 3 ? kFeather : vec3(0.42f, 0.07f, 0.045f), kStd, {std::cos(a), 0, std::sin(a)});
    }
    stick(b, {{1.02f, 0.0f, 0.62f}, {1.02f, 0.01f, 0.62f}, {1.02f, 0.60f, 0.62f}, {1.02f, 0.605f, 0.62f}}, {0.02f, 0.085f, 0.095f, 0.07f}, kLeather, 12);
    b.sphere({-0.10f, 0.875f, 0.20f}, vec3(0.062f), 2, [](vec3) { return kDark; }, kStd);
    for (int i = 0; i < 12; ++i) b.sphere({0.12f + 0.035f * static_cast<float>(i % 4), 0.866f, 0.12f + 0.035f * static_cast<float>(i / 4)}, vec3(0.016f), 1, [](vec3) { return kDark * 2.0f; }, kStd); // lead balls
    constexpr int kStripes = 8;
    for (int i = 0; i < kStripes; ++i) {
        const float x0 = -1.38f + 2.76f * static_cast<float>(i) / kStripes, x1 = x0 + 2.76f / kStripes;
        const vec3 cloth = i % 2 ? vec3(0.055f, 0.055f, 0.065f) : vec3(0.36f, 0.055f, 0.04f);
        const auto at = [](float x, float v) { return vec3(x, 2.62f - 0.52f * v - 0.10f * std::sin(v * kPi), -0.72f + 1.55f * v); };
        for (int k = 0; k < 4; ++k) {
            const float v0 = static_cast<float>(k) / 4.0f, v1 = static_cast<float>(k + 1) / 4.0f;
            b.flatQuad(at(x0, v0), at(x0, v1), at(x1, v1), at(x1, v0), cloth, kStd);
            b.flatQuad(at(x1, v0) - kY * 0.012f, at(x1, v1) - kY * 0.012f, at(x0, v1) - kY * 0.012f, at(x0, v0) - kY * 0.012f, cloth * 0.75f, kStd);
        }
        const vec3 a = at(x0, 1.0f), c = at(x1, 1.0f), m = 0.5f * (a + c) - kY * 0.22f; // its edge in points
        b.flatTri(a, m, c, cloth, kStd), b.flatTri(c, m, a, cloth * 0.8f, kStd);
    }
    for (const float s : {-1.0f, 1.0f}) { // two crossed swords over the front
        const uint32_t first = b.vertexCount();
        meshCutlass(b);
        const vec3 up = glm::normalize(vec3(0.95f * s, 0.75f, 0));
        laid(b, first, {-0.30f * s, 2.08f, 0.92f + 0.012f * s}, {0, 0, -1}, up);
    }
}

void meshArcheryTarget(MeshBuilder& b) { // a straw butt on three legs, its middle 1.07 m up
    const uint32_t wood = b.indexCount();
    for (const float x : {-1.0f, 1.0f}) stick(b, {{0.52f * x, -0.1f, 0.10f}, {0.10f * x, 1.75f, -0.10f}}, {0.032f, 0.026f}, kPlank, 7);
    stick(b, {{0, -0.1f, -0.75f}, {0, 1.72f, -0.13f}}, {0.032f, 0.026f}, kPlank, 7);
    stick(b, {{-0.45f, 0.42f, 0.06f}, {0.45f, 0.42f, 0.06f}}, {0.026f, 0.026f}, kPlank, 7);
    b.grainWood(wood);
    constexpr int kSides = 28;
    const auto rim = [](int i, float r, float z) { const float a = 2.0f * kPi * static_cast<float>(i) / kSides; return vec3(r * std::cos(a), 1.07f + r * std::sin(a), z); };
    for (int i = 0; i < kSides; ++i) {
        const vec3 straw = jitterColor(b.rng(), kStraw, 0.18f);
        b.flatQuad(rim(i, 0.62f, -0.10f), rim(i + 1, 0.62f, -0.10f), rim(i + 1, 0.62f, 0.10f), rim(i, 0.62f, 0.10f), straw, kStd);
        b.flatTri({0, 1.07f, -0.10f}, rim(i + 1, 0.62f, -0.10f), rim(i, 0.62f, -0.10f), straw * 0.8f, kStd);
        const vec3 rings[]{{0.62f, 0.42f, 0.06f}, {0.45f, 0.055f, 0.04f}, {0.07f, 0.16f, 0.26f}, {0.055f, 0.055f, 0.06f}, {0.62f, 0.57f, 0.46f}}; // gold in the middle
        for (int k = 0; k < 5; ++k) {
            const float r0 = 0.12f * static_cast<float>(k), r1 = r0 + 0.12f;
            if (k == 0) b.flatTri({0, 1.07f, 0.112f}, rim(i, r1, 0.112f), rim(i + 1, r1, 0.112f), rings[k], kStd);
            else b.flatQuad(rim(i, r0, 0.112f), rim(i, r1, k == 4 ? 0.10f : 0.112f), rim(i + 1, r1, k == 4 ? 0.10f : 0.112f), rim(i + 1, r0, 0.112f), rings[k], kStd);
        }
    }
}
void meshTrainingDummy(MeshBuilder& b) { // sacking and straw on a post, with somebody's old helmet
    const uint32_t wood = b.indexCount();
    stick(b, {{0, -0.2f, 0}, {0, 1.70f, 0}}, {0.055f, 0.05f}, kPlank, 8);
    stick(b, {{-0.62f, 1.32f, 0}, {0.62f, 1.32f, 0}}, {0.032f, 0.032f}, kPlank * 1.1f, 7);
    b.grainWood(wood);
    const vec3 sack{0.44f, 0.33f, 0.19f};
    stick(b, {{0, 0.76f, 0}, {0, 0.78f, 0}, {0, 0.95f, 0}, {0, 1.25f, 0}, {0, 1.42f, 0}, {0, 1.47f, 0}}, {0.08f, 0.17f, 0.20f, 0.22f, 0.17f, 0.06f}, sack, 12);
    for (const float y : {0.86f, 1.10f}) stick(b, {{0, y, 0}, {0, y + 0.03f, 0}}, {0.21f, 0.215f}, kLeather * 1.4f, 12);
    b.sphere({0, 1.62f, 0}, vec3(0.135f, 0.155f, 0.135f), 2, [&](vec3) { return sack * 1.1f; }, kStd);
    for (const float x : {-0.05f, 0.05f}) // eyes of black thread
        for (const float s : {-1.0f, 1.0f}) b.box({x, 1.65f, 0.130f}, {0.022f, 0.004f, 0.006f}, kDark, kStd, glm::normalize(vec3(1, s, 0)), glm::normalize(vec3(-s, 1, 0)));
    b.box({0, 1.56f, 0.128f}, {0.035f, 0.004f, 0.006f}, kDark, kStd);
    stick(b, {{0, 1.70f, 0}, {0, 1.705f, 0}, {0, 1.74f, 0}, {0, 1.84f, 0}, {0, 1.86f, 0}}, {0.17f, 0.20f, 0.145f, 0.075f, 0.01f}, kDark * 3.0f, 14);
    for (int i = 0; i < 26; ++i) { // straw sticking out
        const float a = 2.4f * static_cast<float>(i), side = i % 2 ? 1.0f : -1.0f;
        const vec3 from = i < 14 ? vec3(0.58f * side, 1.32f, 0) : vec3(0.10f * std::cos(a), 0.80f, 0.10f * std::sin(a));
        const vec3 way = i < 14 ? vec3(0.13f * side, 0.045f * std::sin(a), 0.045f * std::cos(a)) : vec3(0.06f * std::cos(a), -0.13f, 0.06f * std::sin(a));
        b.cone(from, from + way, 0.012f, 4, jitterColor(b.rng(), kStraw, 0.2f), kStd);
    }
    b.sphere({0, 1.14f, 0.205f}, vec3(0.075f, 0.075f, 0.02f), 2, [](vec3) { return vec3(0.42f, 0.06f, 0.045f); }, kStd); // aim here
}

} // namespace ocean
