#include "engine/boats/BoatType.hpp"
#include "engine/world/meshes/MeshBuilder.hpp"
#include "engine/world/meshes/Meshes.hpp"
#include "engine/world/meshes/ShipParts.hpp"

// Ships and their crew. Boat space as in BoatType.hpp: +Z bow, +X port, y = 0 waterline.
namespace ocean {

using namespace ship;

void meshSloopHull(MeshBuilder& b) {
    static const BoatType type = sloop();
    const HullShape& hull = type.hull;
    constexpr float kDeck = 1.25f, kQuarter = 1.85f, kBreak = -3.2f;
    hullShell(b, hull, {{-7.2f, kBreak, kQuarter}, {kBreak, 7.9f, kDeck}}, {{-2.0f, -0.9f}}, {.seams = true});
    b.grainWood(0, {1.0f, 1.0f, 3.0f}, true); // planks run fore and aft
    const uint32_t rest = b.indexCount();
    for (float y = 0.4f; y < hull.at(hull.zMin()).rim - 0.1f; y += 0.35f) // seams across the stern
        b.box({0, y, hull.zMin()}, {hull.halfWidth(hull.zMin(), y) - 0.02f, 0.010f, 0.008f}, kDark * 0.35f, kStd);
    // Front of the quarterdeck, with a step
    const float w = hull.halfWidth(kBreak, kQuarter) - 0.05f;
    b.box({0, 0.5f * (kDeck + kQuarter), kBreak + 0.02f}, {w, 0.5f * (kQuarter - kDeck), 0.05f}, kOak * 0.9f, kStd);
    b.box({0, kDeck + 0.15f, kBreak + 0.2f}, {0.95f, 0.15f, 0.22f}, kPlank * 0.8f, kStd);
    for (const float x : {-0.95f, -w + 0.12f, 0.95f, w - 0.12f}) b.box({x, kQuarter + 0.4f, kBreak}, {0.045f, 0.4f, 0.045f}, kDark * 1.6f, kStd);
    for (const float side : {1.0f, -1.0f}) b.box({side * 0.5f * (0.95f + w - 0.12f), kQuarter + 0.82f, kBreak}, {0.5f * (w - 1.0f), 0.04f, 0.07f}, kDark * 1.6f, kStd);

    // Mast with a crow's nest hoop, bowsprit and rigging
    rod(b, {0, 0.2f, 1.0f}, {0, 6.0f, 1.0f}, 0.19f, 0.165f, kOak * 1.25f, 10);
    rod(b, {0, 6.0f, 1.0f}, {0, 11.4f, 1.0f}, 0.165f, 0.08f, kOak * 1.25f, 10);
    b.box({0, 11.4f, 1.0f}, {0.11f, 0.05f, 0.11f}, kDark, kStd);
    for (const float y : {1.6f, 2.6f, 5.0f, 9.3f}) rod(b, {0, y, 1.0f}, {0, y + 0.12f, 1.0f}, 0.2f, 0.2f, kIron, 10);
    rod(b, {0, 2.6f, 6.4f}, {0, 3.9f, 10.6f}, 0.13f, 0.07f, kOak * 1.2f, 8);
    const vec3 top{0, 9.4f, 1.0f};
    rod(b, top, {0, 3.85f, 10.4f}, 0.022f, 0.022f, kRope * 0.7f, 4);           // forestay
    rod(b, top + vec3(0, 0.9f, 0), {0, 2.9f, -7.1f}, 0.022f, 0.022f, kRope * 0.7f, 4); // backstay
    for (const float side : {1.0f, -1.0f}) {
        const vec3 high = top + vec3(side * 0.12f, -0.3f, 0);
        std::array<vec3, 3> feet;
        for (size_t i = 0; i < 3; ++i) {
            const float z = 0.1f + 0.75f * static_cast<float>(i);
            feet[i] = {side * (hull.halfWidth(z, hull.at(z).rim - 0.02f) + 0.05f), hull.at(z).rim + 0.05f, z};
            rod(b, feet[i], high, 0.02f, 0.016f, kRope * 0.6f, 4);
            b.box(feet[i] - vec3(0, 0.12f, 0), {0.05f, 0.14f, 0.05f}, kIron, kStd);
        }
        for (int i = 1; i < 15; ++i) { // ratlines
            const float t = static_cast<float>(i) * 0.06f;
            rod(b, glm::mix(feet[0], high, t), glm::mix(feet[2], high, t), 0.012f, 0.012f, kRope * 0.75f, 3);
        }
        // Boarding ladder below the gate
        for (const LadderSpec& l : type.ladders) {
            if (l.foot.x * side < 0) continue;
            for (int i = 0; i < 8; ++i) {
                const float y = kDeck - 0.1f - 0.3f * static_cast<float>(i);
                b.box({side * (hull.halfWidth(l.foot.z, y) + 0.08f), y, l.foot.z}, {0.1f, 0.03f, 0.28f}, kPlank * 0.7f, kStd);
            }
        }
    }
    // Hatch, wheel stand, lantern posts
    b.box({0, kDeck + 0.03f, -1.45f}, {0.55f, 0.05f, 0.55f}, kDark * 1.2f, kStd);
    for (int i = 0; i < 4; ++i) b.box({-0.36f + 0.24f * static_cast<float>(i), kDeck + 0.09f, -1.45f}, {0.045f, 0.025f, 0.5f}, kPlank * 0.7f, kStd);
    for (const float z : {-4.62f, -4.88f}) b.box({0, kQuarter + 0.45f, z}, {0.07f, 0.55f, 0.04f}, kDark * 1.5f, kStd);
    b.box({0, kQuarter + 1.02f, -4.75f}, {0.1f, 0.05f, 0.19f}, kDark * 1.5f, kStd);
    for (const vec3 lantern : type.lanterns) {
        b.box(lantern, {0.085f, 0.13f, 0.085f}, {1.0f, 0.72f, 0.36f}, MeshMaterial::Lamp);
        for (const float y : {-0.16f, 0.15f}) b.box(lantern + vec3(0, y, 0), {0.12f, 0.03f, 0.12f}, kIron, kStd);
        b.cone(lantern + vec3(0, 0.17f, 0), lantern + vec3(0, 0.32f, 0), 0.12f, 6, kIron, kStd);
        for (int i = 0; i < 4; ++i) b.box(lantern + vec3(i & 1 ? 0.095f : -0.095f, 0, i & 2 ? 0.095f : -0.095f), {0.013f, 0.15f, 0.013f}, kIron, kStd);
    }
    b.box({0, 3.08f, -7.3f}, {0.04f, 0.32f, 0.04f}, kIron, kStd);
    b.box({0, 3.42f, 0.82f}, {0.03f, 0.03f, 0.16f}, kIron, kStd);
    // Stern windows glow at night
    for (const float x : {-0.85f, 0.0f, 0.85f}) {
        b.box({x, 1.25f, -7.22f}, {0.3f, 0.26f, 0.03f}, kDark, kStd);
        b.box({x, 1.25f, -7.25f}, {0.23f, 0.19f, 0.02f}, {0.95f, 0.66f, 0.30f}, MeshMaterial::Lamp);
        b.box({x, 1.25f, -7.275f}, {0.02f, 0.2f, 0.01f}, kDark, kStd);
    }
    b.grainWood(rest, vec3(1.0f), true);
}

void meshShipWheel(MeshBuilder& b) { // hub at the origin, turns about Z
    constexpr int kSpokes = 8;
    constexpr float kRadius = 0.46f;
    std::vector<vec3> rim;
    for (int i = 0; i <= 24; ++i) {
        const float a = static_cast<float>(i) / 24.0f * 2.0f * kPi;
        rim.emplace_back(std::cos(a) * kRadius, std::sin(a) * kRadius, 0.0f);
    }
    b.tube(rim, std::vector<float>(rim.size(), 0.035f), 6, [](int, int k) { return kOak * (k % 2 ? 1.1f : 1.4f); }, kStd, false);
    for (int i = 0; i < kSpokes; ++i) {
        const float a = static_cast<float>(i) / kSpokes * 2.0f * kPi;
        const vec3 d{std::cos(a), std::sin(a), 0};
        rod(b, d * 0.05f, d * (kRadius + 0.17f), 0.02f, i == 2 ? 0.032f : 0.022f, i == 2 ? kBrass : kOak * 1.3f, 5); // king spoke: up = rudder amidships
    }
    rod(b, {0, 0, -0.08f}, {0, 0, 0.08f}, 0.09f, 0.09f, kBrass, 8);
    b.grainWood(0, vec3(1.0f), true);
}

void meshRudder(MeshBuilder& b) { // hinge at the origin
    b.box({0, -0.35f, -0.32f}, {0.05f, 0.85f, 0.3f}, kOak * 0.8f, kStd);
    b.box({0, 0.75f, -0.1f}, {0.06f, 0.6f, 0.1f}, kDark, kStd);
    for (const float y : {-0.8f, 0.2f}) b.box({0, y, -0.2f}, {0.065f, 0.04f, 0.25f}, kIron, kStd);
    b.grainWood(0, vec3(1.0f), true);
}

namespace {
constexpr float kYardHalf = 3.5f, kSailDrop = 5.0f;
}

void meshYard(MeshBuilder& b) {
    b.tube({{-kYardHalf - 0.3f, 0, 0}, {-1.5f, 0, 0}, {0, 0, 0}, {1.5f, 0, 0}, {kYardHalf + 0.3f, 0, 0}}, {0.05f, 0.095f, 0.11f, 0.095f, 0.05f}, 8,
           [](int, int k) { return kOak * (k % 2 ? 1.0f : 1.2f); }, kStd);
    b.tube({{-kYardHalf, -0.13f, 0.05f}, {-1.2f, -0.17f, 0.06f}, {1.2f, -0.17f, 0.06f}, {kYardHalf, -0.13f, 0.05f}}, {0.06f, 0.11f, 0.11f, 0.06f}, 7, // the furled part
           [](int, int k) { return kCanvas * (k % 2 ? 0.85f : 0.95f); }, kStd);
    for (int i = -4; i <= 4; ++i) b.box({static_cast<float>(i) * 0.78f, -0.09f, 0.03f}, {0.02f, 0.17f, 0.14f}, kRope * 0.8f, kStd);
    for (const float side : {1.0f, -1.0f}) rod(b, {side * kYardHalf * 0.9f, 0, 0}, {0, 1.7f, -0.25f}, 0.016f, 0.016f, kRope * 0.7f, 4); // lifts
    b.grainWood(0, vec3(1.0f), true);
}

void meshSail(MeshBuilder& b) {
    constexpr int kX = 16, kY = 12;
    auto point = [](int i, int j) {
        const float u = static_cast<float>(i) / kX * 2.0f - 1.0f, v = static_cast<float>(j) / kY;
        const float drop = kSailDrop * (1.0f - 0.10f * (1.0f - u * u) * v); // the foot arches up in the middle
        return vec3(u * (kYardHalf - 0.15f + 0.25f * v), -0.1f - v * drop, 0.14f + 1.25f * (1.0f - u * u * 0.8f) * std::sin(std::min(v * 1.15f, 1.0f) * kPi * 0.62f));
    };
    // Every strip of cloth has its own vertices, so the colours meet in a crisp seam.
    for (int i = 0; i < kX; ++i) {
        const vec3 cloth = (i / 4) % 2 == 1 ? vec3(0.50f, 0.10f, 0.07f) : kCanvas;
        std::vector<uint32_t> id;
        for (int j = 0; j <= kY; ++j)
            for (int x = i; x <= i + 1; ++x) {
                const vec3 dx = point(x + 1, j) - point(x - 1, j), dy = point(x, j + 1) - point(x, j - 1);
                const vec3 color = cloth * (x % 4 == 0 ? 0.90f : 1.0f) * (j == kY ? 0.85f : 1.0f);
                id.push_back(b.vertex(point(x, j), glm::cross(dy, dx), color, MeshMaterial::Sail, static_cast<float>(j) / kY));
            }
        for (size_t j = 0; j < kY; ++j) b.quad(id[2 * j], id[2 * j + 2], id[2 * j + 3], id[2 * j + 1]);
    }
    // Sheets from the lower corners run down out of sight below the rail.
    for (const float side : {1.0f, -1.0f}) {
        const vec3 corner = point(side > 0 ? kX : 0, kY);
        b.flatQuad(corner + vec3(-0.03f, 0, 0), corner + vec3(0.03f, 0, 0), {side * 2.3f + 0.03f, -7.0f, -0.6f}, {side * 2.3f - 0.03f, -7.0f, -0.6f}, kRope * 0.7f, MeshMaterial::Sail);
    }
}

void meshCapstan(MeshBuilder& b) {
    b.tube({{0, 0, 0}, {0, 0.1f, 0}, {0, 0.35f, 0}, {0, 0.62f, 0}, {0, 0.66f, 0}, {0, 0.88f, 0}}, {0.34f, 0.3f, 0.2f, 0.24f, 0.33f, 0.33f}, 10,
           [](int r, int k) { return (r >= 4 ? kDark * 1.6f : kOak) * (k % 2 ? 0.85f : 1.1f); }, kStd);
    for (int i = 0; i < 4; ++i) {
        const float a = static_cast<float>(i) * kPi / 2.0f;
        rod(b, aroundY(a, 0.25f, 0.78f), aroundY(a, 0.95f, 0.8f), 0.03f, 0.026f, kPlank, 5);
    }
    b.grainWood(0, vec3(1.0f), true);
}

void meshAnchor(MeshBuilder& b) { // ring at the origin
    rod(b, {0, -0.12f, 0}, {0, -1.25f, 0}, 0.045f, 0.06f, kIron * 1.5f);
    b.box({0, -0.25f, 0}, {0.045f, 0.045f, 0.45f}, kDark * 1.5f, kStd); // stock
    std::vector<vec3> arms;
    for (int i = 0; i <= 10; ++i) {
        const float a = kPi * (1.18f + 0.64f * static_cast<float>(i) / 10.0f);
        arms.emplace_back(std::cos(a) * 0.55f, -0.75f + std::sin(a) * 0.55f, 0);
    }
    b.tube(arms, std::vector<float>(arms.size(), 0.05f), 6, [](int, int) { return kIron * 1.5f; }, kStd);
    for (const float side : {1.0f, -1.0f}) b.box({side * 0.48f, -0.98f, 0}, {0.03f, 0.13f, 0.1f}, kIron * 1.5f, kStd, {1.0f, side * 0.5f, 0});
    std::vector<vec3> ring;
    for (int i = 0; i <= 12; ++i) {
        const float a = static_cast<float>(i) / 12.0f * 2.0f * kPi;
        ring.emplace_back(std::cos(a) * 0.11f, -0.05f + std::sin(a) * 0.11f, 0);
    }
    b.tube(ring, std::vector<float>(ring.size(), 0.022f), 5, [](int, int) { return kIron * 1.5f; }, kStd, false);
}

void meshAnchorCable(MeshBuilder& b) { // one metre along +Z
    for (int i = 0; i < 8; ++i) {
        const float z = 0.0625f + 0.125f * static_cast<float>(i);
        b.box({0, 0, z}, i % 2 ? vec3(0.035f, 0.014f, 0.075f) : vec3(0.014f, 0.035f, 0.075f), kIron * 1.7f, kStd);
    }
}

void meshShipFlag(MeshBuilder& b) { // streams along +Z
    constexpr int kSteps = 12;
    std::vector<uint32_t> id;
    for (int i = 0; i <= kSteps; ++i) {
        const float t = static_cast<float>(i) / kSteps, z = 0.05f + 1.7f * t, half = 0.42f * (1.0f - 0.55f * t);
        for (const float side : {1.0f, -1.0f})
            id.push_back(b.vertex({0, side * half - 0.05f * t, z}, {1, 0, 0}, i % 6 < 3 ? vec3(0.55f, 0.06f, 0.05f) : vec3(0.78f, 0.72f, 0.6f), MeshMaterial::FishBody, 1.4f * t));
    }
    for (size_t i = 0; i < kSteps; ++i) b.quad(id[2 * i], id[2 * i + 1], id[2 * i + 3], id[2 * i + 2]);
}

} // namespace ocean
