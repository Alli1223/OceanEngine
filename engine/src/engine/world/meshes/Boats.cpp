#include "engine/boats/BoatType.hpp"
#include "engine/world/meshes/MeshBuilder.hpp"
#include "engine/world/meshes/Meshes.hpp"

// Ships and their crew. Boat space as in BoatType.hpp: +Z bow, +X port, y = 0 waterline.
namespace ocean {

namespace {

constexpr MeshMaterial kStd = MeshMaterial::Standard;
const vec3 kOak{0.30f, 0.185f, 0.095f}, kDark{0.13f, 0.075f, 0.04f}, kPlank{0.44f, 0.31f, 0.18f}, kIron{0.045f, 0.047f, 0.05f},
    kRope{0.42f, 0.33f, 0.20f}, kCanvas{0.76f, 0.70f, 0.58f}, kBrass{0.55f, 0.36f, 0.10f};

void rod(MeshBuilder& b, vec3 from, vec3 to, float r0, float r1, vec3 color, int segments = 6) {
    b.tube({from, 0.5f * (from + to), to}, {r0, 0.5f * (r0 + r1), r1}, segments, [&](int, int k) { return color * (k % 2 ? 0.9f : 1.05f); }, kStd);
}

// Planked skin from the hull's shape, bulwarks with a cap rail, and decks.
void hullShell(MeshBuilder& b, const HullShape& hull, const std::vector<DeckLevel>& decks, const std::vector<HullGate>& gates) {
    constexpr int kRings = 44, kRows = 11;
    constexpr float kThick = 0.12f;
    const float length = hull.zMax() - hull.zMin();
    auto ringZ = [&](int i) { return hull.zMin() + length * static_cast<float>(i) / kRings; };
    auto deckAt = [&](float z) {
        for (const DeckLevel& d : decks)
            if (z >= d.zMin && z <= d.zMax) return d.y;
        return decks.back().y;
    };
    auto isGate = [&](float z) { return std::any_of(gates.begin(), gates.end(), [&](const HullGate& g) { return z > g.zMin && z < g.zMax; }); };
    auto skin = [&](const HullSection& s, float t, float side, float inset) {
        return vec3(side * std::max(s.halfBeam * std::pow(t, hull.fullness) - inset, 0.0f), glm::mix(s.keel, s.rim, t), s.z);
    };
    // Rows of planking; the first kBelow end exactly at the painted waterline.
    constexpr int kBelow = 5;
    auto rowT = [](const HullSection& s, int k) {
        const float water = std::clamp((0.15f - s.keel) / (s.rim - s.keel), 0.02f, 0.9f);
        if (k <= kBelow) return water * std::pow(static_cast<float>(k) / kBelow, 1.5f);
        return glm::mix(water, 1.0f, static_cast<float>(k - kBelow) / (kRows - kBelow));
    };
    std::vector<float> tints; // every plank its own shade
    for (int i = 0; i < 7 * kRows; ++i) tints.push_back(b.rng().range(0.84f, 1.12f));
    auto tint = [&](int plank) { return tints[static_cast<size_t>(plank) % tints.size()]; };

    for (int i = 0; i < kRings; ++i) {
        const HullSection s0 = hull.at(ringZ(i)), s1 = hull.at(ringZ(i + 1));
        const float zc = 0.5f * (s0.z + s1.z), deck = deckAt(zc);
        const bool gate = isGate(zc);
        for (const float side : {1.0f, -1.0f}) {
            auto quad = [&](vec3 p, vec3 q, vec3 r, vec3 s, vec3 c) { // wound to face outwards on either side
                if (side > 0) b.flatQuad(p, q, r, s, c, kStd);
                else b.flatQuad(p, s, r, q, c, kStd);
            };
            for (int k = 0; k < kRows; ++k) {
                float a0 = rowT(s0, k), a1 = rowT(s0, k + 1), b0 = rowT(s1, k), b1 = rowT(s1, k + 1);
                if (gate) { // open above the deck
                    const float g0 = (deck - s0.keel) / (s0.rim - s0.keel), g1 = (deck - s1.keel) / (s1.rim - s1.keel);
                    if (a0 >= g0 || b0 >= g1) continue;
                    a1 = std::min(a1, g0);
                    b1 = std::min(b1, g1);
                }
                const vec3 base = k < kBelow ? vec3(0.16f, 0.055f, 0.04f) : k == kRows - 2 ? vec3(0.055f, 0.13f, 0.17f) : kOak;
                quad(skin(s0, a0, side, 0), skin(s0, a1, side, 0), skin(s1, b1, side, 0), skin(s1, b0, side, 0), base * tint(k + kRows * ((i + 3 * k) / 8)));
            }
            if (!gate) {
                // Inner face of the bulwark and the rail on top.
                const float d0 = std::clamp((deck - 0.05f - s0.keel) / (s0.rim - s0.keel), 0.0f, 1.0f), d1 = std::clamp((deck - 0.05f - s1.keel) / (s1.rim - s1.keel), 0.0f, 1.0f);
                quad(skin(s0, d0, side, kThick), skin(s1, d1, side, kThick), skin(s1, 1, side, kThick), skin(s0, 1, side, kThick), kPlank * (i % 2 ? 0.80f : 0.72f));
                const vec3 up{0, 0.07f, 0}, out{side * 0.06f, 0, 0};
                const vec3 a = skin(s0, 1, side, 0) + out, c = skin(s1, 1, side, 0) + out, e = skin(s0, 1, side, kThick) - out, g = skin(s1, 1, side, kThick) - out;
                quad(a + up, e + up, g + up, c + up, kDark * 1.5f);
                quad(a, a + up, c + up, c, kDark * 1.3f);
                quad(e, g, g + up, e + up, kDark * 1.3f);
            }
        }
        // Deck planks run along the boat.
        const float w0 = hull.halfWidth(s0.z, deck) - 0.05f, w1 = hull.halfWidth(s1.z, deck) - 0.05f;
        if (w0 > 0.05f) {
            const float widest = 2.6f, plank = 0.26f;
            for (float x = -widest; x < widest; x += plank) {
                const float a0 = std::clamp(x, -w0, w0), a1 = std::clamp(x + plank - 0.015f, -w0, w0), c0 = std::clamp(x, -w1, w1), c1 = std::clamp(x + plank - 0.015f, -w1, w1);
                if (a1 - a0 < 1e-3f && c1 - c0 < 1e-3f) continue;
                const int id = static_cast<int>((x + widest) / plank);
                b.flatQuad({a0, deck, s0.z}, {c0, deck, s1.z}, {c1, deck, s1.z}, {a1, deck, s0.z}, kPlank * tint(id * 5 + (i + id * 3) / 9 * 11), kStd);
            }
            b.flatQuad({-w0, deck - 0.035f, s0.z}, {-w1, deck - 0.035f, s1.z}, {w1, deck - 0.035f, s1.z}, {w0, deck - 0.035f, s0.z}, kDark * 0.6f, kStd); // seams
        }
        // Frames against the bulwark
        if (i % 4 == 2 && !gate && w0 > 0.4f)
            for (const float side : {1.0f, -1.0f})
{
                const vec3 foot{side * (hull.halfWidth(s0.z, deck) - 0.2f), deck, s0.z}, head{side * (s0.halfBeam - 0.17f), s0.rim, s0.z};
                b.box(0.5f * (foot + head), {0.05f, 0.5f * glm::length(head - foot), 0.07f}, kDark * 1.6f, kStd, glm::cross(head - foot, vec3(0, 0, 1)), head - foot);
            }
    }
    // Transom
    const HullSection s = hull.at(hull.zMin());
    for (int k = 0; k < kRows; ++k)
        b.flatQuad(skin(s, rowT(s, k), -1, 0), skin(s, rowT(s, k + 1), -1, 0), skin(s, rowT(s, k + 1), 1, 0), skin(s, rowT(s, k), 1, 0), (k < kBelow ? vec3(0.16f, 0.055f, 0.04f) : kOak) * tint(k), kStd);
    b.flatQuad(skin(s, 0.6f, 1, kThick) + vec3(0, 0, kThick), skin(s, 1, 1, kThick) + vec3(0, 0, kThick), skin(s, 1, -1, kThick) + vec3(0, 0, kThick), skin(s, 0.6f, -1, kThick) + vec3(0, 0, kThick), kPlank * 0.75f, kStd);
    b.box({0, s.rim + 0.04f, s.z + 0.05f}, {s.halfBeam + 0.08f, 0.05f, 0.13f}, kDark * 1.5f, kStd);
    // Keel and stem
    for (int i = 0; i < kRings; ++i) {
        const HullSection p = hull.at(ringZ(i)), q = hull.at(ringZ(i + 1));
        const vec3 from{0, p.keel, p.z}, to{0, q.keel, q.z}, axis = glm::normalize(to - from);
        b.box(0.5f * (from + to), {0.07f, 0.12f, 0.5f * glm::length(to - from) + 0.02f}, kDark, kStd, {1, 0, 0}, glm::cross(axis, vec3(1, 0, 0)));
    }
    const HullSection stem = hull.at(hull.zMax());
    b.box({0, 0.5f * (stem.keel + stem.rim) + 0.1f, stem.z + 0.03f}, {0.09f, 0.5f * (stem.rim - stem.keel) + 0.2f, 0.12f}, kDark, kStd);
}

} // namespace

void meshSloopHull(MeshBuilder& b) {
    static const BoatType type = sloop();
    const HullShape& hull = type.hull;
    constexpr float kDeck = 1.25f, kQuarter = 1.85f, kBreak = -3.2f;
    hullShell(b, hull, {{-7.2f, kBreak, kQuarter}, {kBreak, 7.9f, kDeck}}, {{-2.0f, -0.9f}});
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
}

void meshRudder(MeshBuilder& b) { // hinge at the origin
    b.box({0, -0.35f, -0.32f}, {0.05f, 0.85f, 0.3f}, kOak * 0.8f, kStd);
    b.box({0, 0.75f, -0.1f}, {0.06f, 0.6f, 0.1f}, kDark, kStd);
    for (const float y : {-0.8f, 0.2f}) b.box({0, y, -0.2f}, {0.065f, 0.04f, 0.25f}, kIron, kStd);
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
}

void meshSail(MeshBuilder& b) {
    constexpr int kX = 16, kY = 12;
    auto point = [](int i, int j) {
        const float u = static_cast<float>(i) / kX * 2.0f - 1.0f, v = static_cast<float>(j) / kY;
        const float drop = kSailDrop * (1.0f - 0.10f * (1.0f - u * u) * v); // the foot arches up in the middle
        return vec3(u * (kYardHalf - 0.15f + 0.25f * v), -0.1f - v * drop, 0.14f + 1.25f * (1.0f - u * u * 0.8f) * std::sin(std::min(v * 1.15f, 1.0f) * kPi * 0.62f));
    };
    std::vector<uint32_t> id;
    for (int j = 0; j <= kY; ++j)
        for (int i = 0; i <= kX; ++i) {
            const vec3 dx = point(i + 1, j) - point(i - 1, j), dy = point(i, j + 1) - point(i, j - 1);
            const bool seam = i % 4 == 0, stripe = (i / 4) % 2 == 1;
            const vec3 color = (stripe ? vec3(0.50f, 0.10f, 0.07f) : kCanvas) * (seam ? 0.86f : 1.0f) * (j == kY ? 0.85f : 1.0f);
            const float v = static_cast<float>(j) / kY;
            id.push_back(b.vertex(point(i, j), glm::cross(dy, dx), color, MeshMaterial::Sail, v));
        }
    for (int j = 0; j < kY; ++j)
        for (int i = 0; i < kX; ++i) {
            const auto at = [&](int x, int y) { return id[static_cast<size_t>(y * (kX + 1) + x)]; };
            b.quad(at(i, j), at(i, j + 1), at(i + 1, j + 1), at(i + 1, j));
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

void meshSailor(MeshBuilder& b) { // feet at the origin, facing +Z, 1.75 m tall
    const vec3 skin{0.52f, 0.33f, 0.22f}, trousers{0.12f, 0.10f, 0.085f}, boots{0.05f, 0.032f, 0.02f}, shirt{0.85f, 0.85f, 0.85f}, hat{0.07f, 0.05f, 0.04f};
    const MeshMaterial leg = MeshMaterial::Leg, cloth = MeshMaterial::Cloth;
    for (const float side : {1.0f, -1.0f}) {
        uint32_t first = b.vertexCount();
        b.box({side * 0.1f, 0.62f, 0}, {0.082f, 0.27f, 0.09f}, trousers, leg);
        b.box({side * 0.1f, 0.22f, 0}, {0.072f, 0.20f, 0.08f}, boots * 1.5f, leg);
        b.box({side * 0.1f, 0.05f, 0.05f}, {0.075f, 0.05f, 0.14f}, boots, leg);
        b.setSway(first, [&](vec3 p) { return side * std::max(0.88f - p.y, 0.0f); });
        first = b.vertexCount();
        const vec3 slope{side * 0.12f, 1, 0}; // the arms hang slightly outwards
        b.box({side * 0.262f, 1.2f, 0}, {0.052f, 0.19f, 0.062f}, shirt * 0.92f, cloth, {1, side * -0.12f, 0}, slope);
        b.box({side * 0.302f, 0.96f, 0.03f}, {0.042f, 0.15f, 0.048f}, skin, leg, {1, side * -0.12f, 0}, slope);
        b.box({side * 0.315f, 0.79f, 0.05f}, {0.036f, 0.055f, 0.05f}, skin, leg);
        b.setSway(first, [&](vec3 p) { return -side * 0.75f * std::max(1.38f - p.y, 0.0f); });
    }
    b.box({0, 0.90f, 0}, {0.175f, 0.08f, 0.105f}, trousers, kStd);
    b.box({0, 0.985f, 0}, {0.182f, 0.03f, 0.112f}, boots * 1.2f, kStd);
    b.box({0, 0.985f, 0.112f}, {0.035f, 0.028f, 0.01f}, kBrass, kStd);
    b.box({0, 1.15f, 0}, {0.18f, 0.15f, 0.105f}, shirt, cloth);
    b.box({0, 1.34f, 0}, {0.205f, 0.075f, 0.112f}, shirt, cloth);
    b.box({0, 1.44f, 0.005f}, {0.055f, 0.05f, 0.055f}, skin * 0.9f, kStd);
    b.box({0, 1.57f, 0.015f}, {0.078f, 0.105f, 0.092f}, skin, kStd);
    b.box({0, 1.56f, 0.115f}, {0.015f, 0.025f, 0.018f}, skin * 0.95f, kStd);
    for (const float side : {1.0f, -1.0f}) b.box({side * 0.034f, 1.592f, 0.107f}, {0.012f, 0.011f, 0.003f}, {0.02f, 0.015f, 0.01f}, kStd);
    b.box({0, 1.585f, -0.02f}, {0.086f, 0.095f, 0.085f}, {0.06f, 0.035f, 0.018f}, kStd); // hair
    b.tube({{0, 1.655f, 0}, {0, 1.675f, 0}}, {0.2f, 0.19f}, 12, [&](int, int) { return hat; }, kStd);
    b.tube({{0, 1.67f, 0}, {0, 1.78f, 0}}, {0.108f, 0.09f}, 10, [&](int, int) { return hat * 1.4f; }, kStd);
}

} // namespace ocean
