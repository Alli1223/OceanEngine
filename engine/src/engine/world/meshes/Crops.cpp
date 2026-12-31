#include "engine/homestead/Crop.hpp"
#include "engine/world/meshes/MeshBuilder.hpp"
#include "engine/world/meshes/Meshes.hpp"

// Fields, and what grows in them: one plant each, rooted at y = 0.
namespace ocean {

namespace {
constexpr MeshMaterial kStd = MeshMaterial::Standard, kLeafy = MeshMaterial::Foliage;
const vec3 kSoil{0.112f, 0.064f, 0.036f}, kWetSoil{0.046f, 0.026f, 0.017f}, kBoard{0.33f, 0.20f, 0.10f}, kGreen{0.13f, 0.30f, 0.060f}, kStick{0.42f, 0.28f, 0.14f};

// A leaf folded along its middle, from `foot` out to `tip`; droops: how far its middle stands above the straight line
void leaf(MeshBuilder& b, vec3 foot, vec3 tip, float width, float bulge, vec3 color) {
    const vec3 along = tip - foot, side = glm::normalize(glm::cross(along, vec3(0.03f, 1.0f, 0.02f))) * width, middle = foot + 0.52f * along + vec3(0.0f, bulge, 0.0f), rim = vec3(0.0f, 0.35f * width, 0.0f);
    b.flatTri(foot, middle, middle + side + rim, color, kLeafy), b.flatTri(middle, tip, middle + side + rim, color * 1.12f, kLeafy);
    b.flatTri(foot, middle - side + rim, middle, color * 0.84f, kLeafy), b.flatTri(middle, middle - side + rim, tip, color * 0.94f, kLeafy);
}
void stem(MeshBuilder& b, std::vector<vec3> line, float from, float to, vec3 color) {
    std::vector<float> r;
    for (size_t i = 0; i < line.size(); ++i) r.push_back(glm::mix(from, to, static_cast<float>(i) / static_cast<float>(line.size() - 1)));
    b.tube(line, r, 5, [=](int, int s) { return color * (s % 2 ? 0.88f : 1.08f); }, kLeafy, true, true);
}
void fruit(MeshBuilder& b, vec3 at, vec3 r, vec3 color, int detail = 2) {
    b.sphere(at, r, detail, [=](vec3 d) { return color * (0.80f + 0.26f * d.y); }, kStd);
}

void soil(MeshBuilder& b, vec3 color, float lift, float patchy) {
    constexpr int kAlong = 14;
    const uint32_t first = b.vertexCount();
    const auto bump = [](float x, float z) { return 0.5f * std::sin(5.1f * x + 2.0f * z) * std::cos(3.7f * z - 1.3f * x) + 0.5f * std::sin(11.3f * x + 7.7f * z); };
    const auto at = [&](int i, float z, float y) {
        const float x = -1.93f + 3.86f * static_cast<float>(i) / kAlong;
        return vec3(x, y + 0.018f * bump(x, z) + lift + patchy * bump(2.3f * x + 1.0f, 1.9f * z), z);
    };
    for (int row = 0; row < kFieldRows; ++row) {
        const float z = kFieldRowApart * (static_cast<float>(row) - 0.5f * (kFieldRows - 1));
        const std::array<glm::vec2, 5> across{{{-0.352f, 0.100f}, {-0.17f, 0.170f}, {0.0f, kFieldRidge}, {0.17f, 0.170f}, {0.352f, 0.100f}}};
        for (int i = 0; i < kAlong; ++i)
            for (size_t k = 0; k + 1 < across.size(); ++k) {
                const float shade = 0.90f + 0.14f * bump(static_cast<float>(i) + 0.4f * z, static_cast<float>(k)) + (across[k].y > 0.16f && across[k + 1].y > 0.16f ? 0.12f : 0.0f);
                b.flatQuad(at(i, z + across[k].x, across[k].y), at(i, z + across[k + 1].x, across[k + 1].y), at(i + 1, z + across[k + 1].x, across[k + 1].y), at(i + 1, z + across[k].x, across[k].y), color * shade, kStd);
            }
    }
    b.markBed(first, kStd, [](vec3) { return -1.0f; }); // earth does not shine (mesh.frag)
}

void carrots(MeshBuilder& b, bool ripe) {
    for (int k = 0; k < 7; ++k) { // feathery
        const float a = 0.898f * static_cast<float>(k), h = b.rng().range(0.26f, 0.36f), r = k == 0 ? 0.02f : 0.13f;
        const vec3 tip = aroundY(a, r, h);
        stem(b, {{0, 0, 0}, 0.55f * tip + vec3(0, 0.05f, 0), tip}, 0.008f, 0.004f, kGreen * 1.1f);
        for (int i = 1; i <= 4; ++i) {
            const vec3 p = tip * (0.35f + 0.16f * static_cast<float>(i)) + vec3(0, 0.03f, 0);
            for (const float s : {-1.0f, 1.0f}) leaf(b, p, p + aroundY(a + s * 1.1f, 0.075f, 0.035f), 0.018f, 0.0f, jitterColor(b.rng(), kGreen * 1.25f, 0.15f));
        }
    }
    if (ripe) fruit(b, {0, 0.005f, 0}, {0.050f, 0.055f, 0.050f}, {0.78f, 0.27f, 0.03f});
}
void cabbages(MeshBuilder& b, bool ripe) {
    const vec3 c{0.20f, 0.36f, 0.16f};
    for (int ring = 0; ring < 2; ++ring)
        for (int k = 0; k < 6; ++k) {
            const float a = 1.047f * (static_cast<float>(k) + 0.5f * static_cast<float>(ring)), out = ring ? 0.17f : 0.25f, up = ring ? 0.17f : 0.09f;
            leaf(b, aroundY(a, 0.03f, 0.01f), aroundY(a, out, up), 0.105f, 0.02f, jitterColor(b.rng(), c * (ring ? 1.25f : 0.95f), 0.1f));
        }
    if (!ripe) return;
    b.sphere({0, 0.125f, 0}, {0.135f, 0.115f, 0.135f}, 2, [=](vec3 d) { return vec3(0.38f, 0.56f, 0.24f) * (0.82f + 0.22f * d.y + 0.10f * std::sin(5.0f * std::atan2(d.z, d.x) + 3.0f * d.y)); }, kStd,
             [](vec3 d) { return 1.0f + 0.05f * std::sin(5.0f * std::atan2(d.z, d.x) + 3.0f * d.y); }, true);
}
void wheat(MeshBuilder& b, bool ripe) {
    const vec3 straw = ripe ? vec3(0.72f, 0.50f, 0.14f) : vec3(0.24f, 0.38f, 0.09f);
    for (int k = 0; k < 9; ++k) {
        const float a = 2.4f * static_cast<float>(k), r = 0.030f + 0.013f * static_cast<float>(k), h = b.rng().range(0.70f, 0.90f);
        const vec3 foot = aroundY(a, r), top = foot + aroundY(a + 0.6f, 0.06f, h), color = jitterColor(b.rng(), straw, 0.14f);
        const vec3 side = aroundY(a + 1.3f, 0.007f);
        b.flatTri(foot - side, foot + side, top, color * 0.85f, kLeafy);
        leaf(b, foot + 0.3f * (top - foot), foot + aroundY(a + 1.9f, 0.13f, 0.50f * h), 0.012f, 0.05f, color);
        const vec3 bow = aroundY(a + 0.6f, ripe ? 0.055f : 0.015f, ripe ? 0.075f : 0.12f); // ripe ears hang over
        for (int i = 0; i < 4; ++i) {
            const vec3 p = top + bow * (static_cast<float>(i) / 3.2f);
            for (const float s : {0.0f, 2.09f, 4.19f}) b.flatTri(p + aroundY(a + s, 0.017f), p + aroundY(a + s + 1.05f, 0.006f), p + 0.55f * bow + aroundY(a + s, 0.010f), color * (ripe ? 1.2f : 1.1f), kLeafy);
        }
    }
}
void sunflowers(MeshBuilder& b, bool ripe) {
    const float h = 1.62f;
    stem(b, {{0, 0, 0}, {0.02f, 0.6f, 0.01f}, {0.0f, 1.2f, 0.0f}, {0.0f, h, 0.05f}}, 0.026f, 0.017f, kGreen * 0.95f);
    for (int k = 0; k < 7; ++k) {
        const float a = 2.4f * static_cast<float>(k), y = 0.22f + 0.17f * static_cast<float>(k);
        leaf(b, {0, y, 0}, aroundY(a, 0.30f - 0.012f * static_cast<float>(k), y + 0.03f), 0.085f, 0.07f, jitterColor(b.rng(), kGreen * 1.15f, 0.12f));
    }
    const vec3 middle{0.0f, h + 0.01f, 0.075f}, out = glm::normalize(vec3(0.0f, 0.28f, 1.0f)), x{1, 0, 0}, y = glm::cross(out, x);
    if (!ripe) {
        b.sphere(middle, {0.065f, 0.075f, 0.065f}, 1, [](vec3) { return kGreen * 1.3f; }, kStd, nullptr, true);
        return;
    }
    for (int ring = 0; ring < 2; ++ring)
        for (int k = 0; k < 14; ++k) {
            const float a = 0.4488f * (static_cast<float>(k) + 0.5f * static_cast<float>(ring)), half = 0.17f, r = ring ? 0.215f : 0.235f;
            const auto on = [&](float angle, float reach, float up) { return middle + x * (reach * std::cos(angle)) + y * (reach * std::sin(angle)) + out * up; };
            b.flatTri(on(a - half, 0.10f, 0.012f), on(a + half, 0.10f, 0.012f), on(a, r, ring ? 0.045f : 0.015f), jitterColor(b.rng(), ring ? vec3(0.92f, 0.58f, 0.04f) : vec3(0.85f, 0.46f, 0.03f), 0.08f), kLeafy);
        }
    const uint32_t first = b.vertexCount();
    b.sphere({0, 0, 0}, {0.118f, 0.030f, 0.118f}, 2, [](vec3 d) { const float r = std::hypot(d.x, d.z); return glm::mix(vec3(0.13f, 0.060f, 0.022f), vec3(0.30f, 0.15f, 0.035f), r) * (0.85f + 0.3f * std::sin(26.0f * d.x) * std::sin(26.0f * d.z)); }, kStd);
    b.transform(first, [&](vec3 v) { return x * v.x + out * v.y - y * v.z; }, middle + 0.02f * out);
}
void tomatoes(MeshBuilder& b, bool ripe) {
    b.tube({{0.03f, -0.1f, 0}, {0.03f, 1.12f, 0.01f}}, {0.014f, 0.012f}, 5, [](int, int s) { return kStick * (s % 2 ? 0.85f : 1.1f); }, kStd, true, true);
    stem(b, {{0, 0, 0}, {-0.02f, 0.35f, 0.02f}, {0.05f, 0.65f, -0.02f}, {0.02f, 1.0f, 0.02f}}, 0.013f, 0.007f, kGreen);
    for (int k = 0; k < 13; ++k) {
        const float a = 2.4f * static_cast<float>(k), y = 0.10f + 0.072f * static_cast<float>(k), r = 0.23f - 0.006f * static_cast<float>(k);
        leaf(b, {0.02f, y, 0}, aroundY(a, r, y - 0.02f), 0.062f, 0.055f, jitterColor(b.rng(), kGreen * 1.05f, 0.16f));
    }
    for (int k = 0; k < 7; ++k) {
        const float a = 2.4f * static_cast<float>(k) + 0.9f, y = 0.24f + 0.11f * static_cast<float>(k), r = ripe ? 0.048f : 0.026f;
        fruit(b, aroundY(a, 0.135f, y), {r, 0.88f * r, r}, ripe ? (k % 4 == 3 ? vec3(0.74f, 0.24f, 0.03f) : vec3(0.68f, 0.045f, 0.022f)) : vec3(0.30f, 0.44f, 0.10f), ripe ? 2 : 1);
    }
}
void peppers(MeshBuilder& b, bool ripe) {
    for (int k = 0; k < 3; ++k) stem(b, {{0, 0, 0}, aroundY(2.09f * static_cast<float>(k), 0.05f, 0.22f), aroundY(2.09f * static_cast<float>(k) + 0.3f, 0.13f, 0.46f)}, 0.012f, 0.006f, kGreen * 0.9f);
    for (int k = 0; k < 18; ++k) {
        const float a = 2.4f * static_cast<float>(k), y = 0.16f + 0.021f * static_cast<float>(k), r = 0.21f - 0.004f * static_cast<float>(k);
        leaf(b, aroundY(a, 0.05f, y), aroundY(a, r, y + 0.05f), 0.040f, 0.02f, jitterColor(b.rng(), kGreen * vec3(0.8f, 1.0f, 0.9f), 0.16f));
    }
    if (!ripe) return;
    for (int k = 0; k < 9; ++k) {
        const float a = 2.4f * static_cast<float>(k) + 0.5f, y = 0.24f + 0.028f * static_cast<float>(k);
        const vec3 top = aroundY(a, 0.17f, y);
        b.tube({top, top + aroundY(a, 0.016f, -0.045f), top + aroundY(a, 0.010f, -0.095f), top + aroundY(a, 0.022f, -0.13f)}, {0.012f, 0.019f, 0.013f, 0.002f}, 6, [k](int, int) { return k % 4 ? vec3(0.74f, 0.045f, 0.015f) : vec3(0.84f, 0.32f, 0.02f); }, kStd, true, true);
    }
}
void pumpkins(MeshBuilder& b, bool ripe) {
    for (int k = 0; k < 9; ++k) { // the vine, and big leaves on stalks
        const float a = 2.4f * static_cast<float>(k), r = 0.16f + 0.045f * static_cast<float>(k), y = 0.17f + 0.05f * static_cast<float>(k % 3);
        stem(b, {{0, 0.01f, 0}, aroundY(a, 0.7f * r, 0.03f), aroundY(a, r, y)}, 0.012f, 0.007f, kGreen * 1.1f);
        const vec3 c = jitterColor(b.rng(), kGreen * 1.0f, 0.14f), m = aroundY(a, r, y);
        for (int i = 0; i < 6; ++i) { // five lobes and the notch at the stalk
            const float p = a + 3.14f + 1.047f * (static_cast<float>(i) - 0.5f), q = p + 1.047f, w = 0.135f;
            b.flatTri(m, m + aroundY(q, i == 0 ? 0.6f * w : w, -0.025f), m + aroundY(p, i == 0 ? 0.6f * w : w, -0.025f), c * (i % 2 ? 0.92f : 1.08f), kLeafy);
        }
    }
    if (!ripe) {
        for (const float a : {0.8f, 3.4f}) fruit(b, aroundY(a, 0.25f, 0.05f), {0.06f, 0.05f, 0.06f}, {0.42f, 0.50f, 0.10f}, 1);
        return;
    }
    const auto pumpkin = [&](vec3 at, float r) {
        b.sphere(at + vec3(0, 0.76f * r, 0), {r, 0.78f * r, r}, 3, [](vec3 d) { return vec3(0.76f, 0.27f, 0.025f) * (0.72f + 0.20f * d.y + 0.16f * std::abs(std::cos(4.5f * std::atan2(d.z, d.x)))); }, kStd,
                 [](vec3 d) { return (0.90f + 0.12f * std::abs(std::cos(4.5f * std::atan2(d.z, d.x)))) * (1.0f - 0.16f * std::pow(std::abs(d.y), 6.0f)); });
        b.tube({at + vec3(0, 1.36f * r, 0), at + vec3(0.02f, 1.62f * r, 0.01f), at + vec3(0.07f, 1.80f * r, 0.03f)}, {0.13f * r, 0.09f * r, 0.10f * r}, 6, [](int, int s) { return kGreen * (s % 2 ? 0.7f : 1.0f); }, kStd, true, true);
    };
    pumpkin(aroundY(0.8f, 0.24f), 0.235f), pumpkin(aroundY(3.6f, 0.30f), 0.165f);
}
void tea(MeshBuilder& b, bool ripe) {
    for (int k = 0; k < 5; ++k) stem(b, {{0, 0, 0}, aroundY(1.257f * static_cast<float>(k), 0.10f, 0.20f), aroundY(1.257f * static_cast<float>(k) + 0.2f, 0.22f, 0.44f)}, 0.018f, 0.008f, vec3(0.22f, 0.13f, 0.07f));
    constexpr int kLeaves = 74;
    for (int k = 0; k < kLeaves; ++k) { // clipped flat on top, as they do for the pickers
        const float t = (static_cast<float>(k) + 0.5f) / kLeaves, a = 2.39996f * static_cast<float>(k), dome = std::acos(1.0f - 1.15f * t);
        const vec3 out = aroundY(a, std::sin(dome), std::cos(dome)), p = vec3(0, 0.27f, 0) + out * vec3(0.33f, 0.28f, 0.33f);
        const bool tip = ripe && t < 0.55f && k % 2 == 0;
        leaf(b, p - 0.05f * out, p + out * vec3(0.05f) + aroundY(a + 1.0f, 0.045f, tip ? 0.085f : 0.035f), 0.034f, 0.012f, jitterColor(b.rng(), tip ? vec3(0.42f, 0.62f, 0.13f) : vec3(0.055f, 0.19f, 0.055f) * (1.35f - 0.6f * t), 0.12f));
    }
    if (ripe)
        for (const float a : {0.4f, 2.7f, 4.6f}) { // in flower, here and there
            const vec3 p = aroundY(a, 0.27f, 0.40f);
            for (int i = 0; i < 5; ++i) b.flatTri(p, p + aroundY(1.257f * static_cast<float>(i) + 0.5f, 0.042f, 0.018f), p + aroundY(1.257f * static_cast<float>(i) - 0.3f, 0.042f, 0.018f), {0.88f, 0.86f, 0.76f}, kLeafy);
            fruit(b, p + vec3(0, 0.012f, 0), vec3(0.012f), {0.85f, 0.55f, 0.06f}, 1);
        }
}
} // namespace

// Four metres by three, in a frame of boards. Its rows run along X.
void meshField(MeshBuilder& b) {
    const uint32_t index = b.indexCount();
    for (const float s : {-1.0f, 1.0f}) {
        b.box({0, -0.02f, s * 1.455f}, {1.99f, 0.18f, 0.032f}, jitterColor(b.rng(), kBoard, 0.12f), kStd);
        b.box({s * 1.955f, -0.02f, 0}, {0.032f, 0.18f, 1.42f}, jitterColor(b.rng(), kBoard, 0.12f), kStd);
        for (const float x : {-1.955f, 1.955f}) b.box({x, 0.01f, s * 1.455f}, {0.045f, 0.20f, 0.045f}, kBoard * 0.8f, kStd);
    }
    b.grainWood(index);
    soil(b, kSoil, 0.0f, 0.0f);
}
void meshFieldWet(MeshBuilder& b) { soil(b, kWetSoil, 0.013f, 0.007f); } // over the other; sinks into it while it dries

void meshSprout(MeshBuilder& b) {
    const uint32_t first = b.vertexCount();
    stem(b, {{0, 0, 0}, {0.004f, 0.05f, 0}, {0, 0.085f, 0}}, 0.007f, 0.005f, kGreen * 1.5f);
    for (const float a : {0.0f, 3.14f, 1.4f}) leaf(b, {0, 0.08f, 0}, aroundY(a, 0.075f, 0.115f), 0.026f, 0.018f, kGreen * vec3(1.7f, 1.6f, 1.4f));
    b.markBed(first, kLeafy, [](vec3 p) { return 0.25f * p.y; });
}

void meshCrop(MeshBuilder& b, int crop, bool ripe) {
    const uint32_t first = b.vertexCount();
    switch (crop) {
    case 0: carrots(b, ripe); break;
    case 1: cabbages(b, ripe); break;
    case 2: wheat(b, ripe); break;
    case 3: sunflowers(b, ripe); break;
    case 4: tomatoes(b, ripe); break;
    case 5: peppers(b, ripe); break;
    case 6: pumpkins(b, ripe); break;
    default: tea(b, ripe); break;
    }
    const float bends = crop == 2 ? 0.30f : crop == 3 ? 0.0f : 0.10f; // a flower must not leave its head behind
    b.markBed(first, kLeafy, [=](vec3 p) { return bends * std::max(p.y, 0.0f); });
}

// To fill the can from
void meshRainBarrel(MeshBuilder& b) {
    const uint32_t index = b.indexCount();
    constexpr int kStaves = 16;
    const std::vector<float> radii{0.33f, 0.385f, 0.40f, 0.385f, 0.345f};
    b.tube({{0, -0.05f, 0}, {0, 0.24f, 0}, {0, 0.48f, 0}, {0, 0.72f, 0}, {0, 0.96f, 0}}, radii, kStaves, [](int, int s) { return kBoard * (s % 2 ? 0.82f : 1.12f); }, kStd, false, true);
    b.tube({{0, 0.96f, 0}, {0, 0.70f, 0}}, {0.315f, 0.345f}, kStaves, [](int, int) { return kBoard * 0.5f; }, kStd, false);
    for (int i = 0; i < kStaves; ++i) { // the rim
        const float a = 2.0f * kPi * static_cast<float>(i) / kStaves, c = a + 2.0f * kPi / kStaves;
        b.flatQuad(aroundY(a, 0.345f, 0.96f), aroundY(a, 0.315f, 0.96f), aroundY(c, 0.315f, 0.96f), aroundY(c, 0.345f, 0.96f), kBoard * 1.25f, kStd);
        b.flatTri(vec3(0, 0.85f, 0), aroundY(c, 0.335f, 0.85f), aroundY(a, 0.335f, 0.85f), i % 5 == 0 ? vec3(0.20f, 0.46f, 0.52f) : vec3(0.075f, 0.27f, 0.34f), kStd);
    }
    b.grainWood(index);
    for (const auto& [y, r] : {std::pair(0.16f, 0.374f), {0.34f, 0.400f}, {0.62f, 0.402f}, {0.82f, 0.374f}})
        b.tube({{0, y - 0.022f, 0}, {0, y + 0.022f, 0}}, {r, r}, 20, [](int, int) { return vec3(0.085f, 0.088f, 0.098f); }, kStd, false, true);
    leaf(b, {0.10f, 0.856f, 0.05f}, {0.24f, 0.858f, 0.12f}, 0.04f, 0.0f, kGreen * 1.4f); // one has fallen in
}

} // namespace ocean
