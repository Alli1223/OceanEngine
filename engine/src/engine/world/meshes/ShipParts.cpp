#include "engine/world/meshes/ShipParts.hpp"

namespace ocean::ship {

void rod(MeshBuilder& b, vec3 from, vec3 to, float r0, float r1, vec3 color, int segments) {
    b.tube({from, 0.5f * (from + to), to}, {r0, 0.5f * (r0 + r1), r1}, segments, [&](int, int k) { return color * (k % 2 ? 0.9f : 1.05f); }, kStd);
}

void shipLantern(MeshBuilder& b, vec3 at, float s, vec3 metal) {
    b.box(at, vec3(0.085f, 0.13f, 0.085f) * s, {1.0f, 0.72f, 0.36f}, MeshMaterial::Lamp);
    for (const float y : {-0.16f, 0.15f}) b.box(at + vec3(0, y * s, 0), vec3(0.12f, 0.03f, 0.12f) * s, metal, kStd);
    b.cone(at + vec3(0, 0.17f * s, 0), at + vec3(0, 0.32f * s, 0), 0.12f * s, 6, metal, kStd);
    for (int i = 0; i < 4; ++i) b.box(at + vec3(i & 1 ? 0.095f : -0.095f, 0, i & 2 ? 0.095f : -0.095f) * s, vec3(0.013f, 0.15f, 0.013f) * s, metal, kStd);
}

void hullShell(MeshBuilder& b, const HullShape& hull, const std::vector<DeckLevel>& decks, const std::vector<HullGate>& gates, const ShellStyle& style) {
    constexpr int kBelow = 5; // strakes under water; the last ends exactly at the painted waterline
    constexpr float kThick = 0.12f;
    const int rings = style.rings, rows = kBelow + (style.levels.empty() ? 6 : static_cast<int>(style.levels.size()));
    const float length = hull.zMax() - hull.zMin();
    auto ringZ = [&](int i) { return hull.zMin() + length * static_cast<float>(i) / static_cast<float>(rings); };
    auto levelsAt = [&](float z) { // decks at z, lowest first
        std::vector<const DeckLevel*> out;
        for (const DeckLevel& d : decks)
            if (z >= d.zMin && z <= d.zMax) out.push_back(&d);
        return out;
    };
    auto isGate = [&](float z) { return std::any_of(gates.begin(), gates.end(), [&](const HullGate& g) { return z > g.zMin && z < g.zMax; }); };
    auto skin = [&](const HullSection& s, float t, float side, float inset) {
        return vec3(side * std::max(s.halfBeam * std::pow(t, hull.fullness) - inset, 0.0f), glm::mix(s.keel, s.rim, t), s.z);
    };
    auto heightT = [](const HullSection& s, float y) { return std::clamp((y - s.keel) / (s.rim - s.keel), 0.0f, 1.0f); };
    auto rowT = [&](const HullSection& s, int k) {
        const float water = std::clamp((0.15f - s.keel) / (s.rim - s.keel), 0.02f, 0.9f);
        if (k <= kBelow) return water * std::pow(static_cast<float>(k) / kBelow, 1.5f);
        if (k == rows) return 1.0f;
        if (style.levels.empty()) return glm::mix(water, 1.0f, static_cast<float>(k - kBelow) / static_cast<float>(rows - kBelow));
        return std::max(heightT(s, style.levels[static_cast<size_t>(k - kBelow - 1)]), water);
    };
    std::vector<float> tints; // every plank its own shade
    for (int i = 0; i < 7 * rows; ++i) tints.push_back(b.rng().range(0.84f, 1.12f));
    auto tint = [&](int plank) { return tints[static_cast<size_t>(plank) % tints.size()]; };
    auto sideColor = [&](int k, float y, float z) {
        if (k < kBelow) return style.bottom;
        if (style.side) return style.side(k - kBelow, y, z);
        return k == rows - 2 ? vec3(0.055f, 0.13f, 0.17f) : kOak;
    };

    for (int i = 0; i < rings; ++i) {
        const HullSection s0 = hull.at(ringZ(i)), s1 = hull.at(ringZ(i + 1));
        const float zc = 0.5f * (s0.z + s1.z);
        std::vector<const DeckLevel*> levels = levelsAt(zc);
        const float deck = levels.empty() ? decks.back().y : levels.back()->y, lowest = levels.empty() ? deck : levels.front()->y;
        const bool gate = isGate(zc);
        for (const float side : {1.0f, -1.0f}) {
            auto quad = [&](vec3 p, vec3 q, vec3 r, vec3 s, vec3 c, MeshMaterial mat = kStd) { // wound to face outwards on either side
                if (side > 0) b.flatQuad(p, q, r, s, c, mat);
                else b.flatQuad(p, s, r, q, c, mat);
            };
            for (int k = 0; k < rows; ++k) {
                float a0 = rowT(s0, k), a1 = rowT(s0, k + 1), b0 = rowT(s1, k), b1 = rowT(s1, k + 1);
                if (gate) { // open above the deck
                    const float g0 = (deck - s0.keel) / (s0.rim - s0.keel), g1 = (deck - s1.keel) / (s1.rim - s1.keel);
                    if (a0 >= g0 || b0 >= g1) continue;
                    a1 = std::min(a1, g0);
                    b1 = std::min(b1, g1);
                }
                const vec3 base = sideColor(k, glm::mix(s0.keel, s0.rim, 0.5f * (a0 + a1)), zc);
                quad(skin(s0, a0, side, 0), skin(s0, a1, side, 0), skin(s1, b1, side, 0), skin(s1, b0, side, 0), base * tint(k + rows * ((i + 3 * k) / 8)), style.skin);
            }
            if (style.seams)
                for (int k = kBelow; k < rows; ++k) {
                    const float a = rowT(s0, k), c = rowT(s1, k), h0 = 0.022f / (s0.rim - s0.keel), h1 = 0.022f / (s1.rim - s1.keel);
                    if (a + h0 > 1.0f || c + h1 > 1.0f || (gate && glm::mix(s0.keel, s0.rim, a) > deck - 0.03f)) continue;
                    quad(skin(s0, a, side, -0.008f), skin(s0, a + h0, side, -0.008f), skin(s1, c + h1, side, -0.008f), skin(s1, c, side, -0.008f), kDark * 0.35f);
                }
            // Lining of the rooms below, then the inner face of the bulwark and the rail on top.
            auto lining = [&](float from, float to, int steps) {
                for (int k = 0; k < steps; ++k) {
                    const float ya = glm::mix(from, to, static_cast<float>(k) / static_cast<float>(steps)), yb = glm::mix(from, to, static_cast<float>(k + 1) / static_cast<float>(steps));
                    const vec3 c = style.lining ? style.lining(0.5f * (ya + yb), zc) : kPlank;
                    quad(skin(s0, heightT(s0, ya), side, kThick), skin(s1, heightT(s1, ya), side, kThick), skin(s1, heightT(s1, yb), side, kThick), skin(s0, heightT(s0, yb), side, kThick),
                         c * (i % 2 ? 0.80f : 0.72f));
                }
            };
            if (lowest < deck - 0.5f) lining(lowest - 0.05f, deck - 0.05f, std::max(static_cast<int>((deck - lowest) / 0.4f), 1));
            if (!gate) {
                const float d0 = heightT(s0, deck - 0.05f), d1 = heightT(s1, deck - 0.05f);
                quad(skin(s0, d0, side, kThick), skin(s1, d1, side, kThick), skin(s1, 1, side, kThick), skin(s0, 1, side, kThick), (style.lining ? style.lining(deck + 0.3f, zc) : kPlank) * (i % 2 ? 0.80f : 0.72f));
                const vec3 up{0, 0.07f, 0}, out{side * 0.06f, 0, 0};
                const vec3 a = skin(s0, 1, side, 0) + out, c = skin(s1, 1, side, 0) + out, e = skin(s0, 1, side, kThick) - out, g = skin(s1, 1, side, kThick) - out;
                quad(a + up, e + up, g + up, c + up, style.rail * 1.07f);
                quad(a, a + up, c + up, c, style.rail * 0.93f);
                quad(e, g, g + up, e + up, style.rail * 0.93f);
            }
        }
        // Deck planks run along the boat.
        for (const DeckLevel* d : levels) {
            // At the bow the hull narrows to a point, so the far end's width can fall below zero.
            const float w0 = hull.halfWidth(s0.z, d->y) - 0.05f, w1 = std::max(hull.halfWidth(s1.z, d->y) - 0.05f, 0.0f);
            if (w0 <= 0.05f) continue;
            const float widest = std::max(w0, w1), plank = 0.26f, columns = std::ceil(widest / plank);
            const bool roof = d->thickness < 0.3f && d != levels.front();
            deckPieces(*d, s0.z, s1.z, widest, [&](float xa, float xb, float za, float zb) {
                const float wa = glm::mix(w0, w1, (za - s0.z) / (s1.z - s0.z)), wb = glm::mix(w0, w1, (zb - s0.z) / (s1.z - s0.z));
                for (float n = -columns; n < columns; n += 1.0f) {
                    const float x = n * plank, left = std::max(x, xa), right = std::min(x + plank - 0.015f, xb);
                    if (right - left < 1e-3f) continue;
                    const float a0 = std::clamp(left, -wa, wa), a1 = std::clamp(right, -wa, wa), c0 = std::clamp(left, -wb, wb), c1 = std::clamp(right, -wb, wb);
                    if (a1 - a0 < 1e-3f && c1 - c0 < 1e-3f) continue;
                    const int id = static_cast<int>(n + columns);
                    vec3 c = kPlank * tint(id * 5 + (i + id * 3) / 9 * 11);
                    if (style.deck) c = style.deck(*d, x + 0.5f * plank, zc, c);
                    b.flatQuad({a0, d->y, za}, {c0, d->y, zb}, {c1, d->y, zb}, {a1, d->y, za}, c, kStd);
                }
                const float l0 = std::max(xa, -wa), r0 = std::min(xb, wa), l1 = std::max(xa, -wb), r1 = std::min(xb, wb);
                b.flatQuad({l0, d->y - 0.035f, za}, {l1, d->y - 0.035f, zb}, {r1, d->y - 0.035f, zb}, {r0, d->y - 0.035f, za}, kDark * 0.6f, kStd); // seams
                if (!roof) return;
                const float y = d->y - d->thickness;
                const vec3 c = style.ceiling ? style.ceiling(*d, zc) : kPlank;
                b.flatQuad({l0, y, za}, {r0, y, za}, {r1, y, zb}, {l1, y, zb}, c * (i % 2 ? 0.95f : 0.86f), kStd);
                if (i % 4 == 1) b.box({0.5f * (l0 + r0), y - 0.05f, 0.5f * (za + zb)}, {0.5f * (r0 - l0) - 0.05f, 0.06f, 0.09f}, style.beams, kStd); // beam
            });
        }
        // Frames against the bulwark
        const float w0 = hull.halfWidth(s0.z, deck) - 0.05f;
        const bool port = std::ranges::any_of(style.clear, [&](const HullGate& g) { return s0.z > g.zMin && s0.z < g.zMax; });
        if (i % 4 == 2 && !gate && !port && w0 > 0.4f)
            for (const float side : {1.0f, -1.0f}) {
                const vec3 foot{side * (hull.halfWidth(s0.z, deck) - 0.2f), deck, s0.z}, head{side * (s0.halfBeam - 0.17f), s0.rim, s0.z};
                b.box(0.5f * (foot + head), {0.05f, 0.5f * glm::length(head - foot), 0.07f}, style.frames, kStd, glm::cross(head - foot, vec3(0, 0, 1)), head - foot);
            }
    }
    for (const DeckLevel& d : decks) // edges of the openings
        for (const DeckHole& h : d.holes) {
            const vec3 c{0.5f * (h.xMin + h.xMax), d.y - 0.5f * d.thickness + 0.01f, 0.5f * (h.zMin + h.zMax)};
            for (const float side : {1.0f, -1.0f}) {
                const float end = side > 0.0f ? h.zMax : h.zMin;
                b.box(c + vec3(side * 0.5f * (h.xMax - h.xMin), 0, 0), {0.04f, 0.5f * d.thickness + 0.02f, 0.5f * (h.zMax - h.zMin) + 0.04f}, kDark * 1.7f, kStd);
                if (end > d.zMin && end < d.zMax) b.box(c + vec3(0, 0, side * 0.5f * (h.zMax - h.zMin)), {0.5f * (h.xMax - h.xMin), 0.5f * d.thickness + 0.02f, 0.04f}, kDark * 1.7f, kStd);
            }
        }
    if (style.transom) {
        const HullSection s = hull.at(hull.zMin());
        for (int k = 0; k < rows; ++k)
            b.flatQuad(skin(s, rowT(s, k), -1, 0), skin(s, rowT(s, k + 1), -1, 0), skin(s, rowT(s, k + 1), 1, 0), skin(s, rowT(s, k), 1, 0), (k < kBelow ? style.bottom : kOak) * tint(k), kStd);
        b.flatQuad(skin(s, 0.6f, 1, kThick) + vec3(0, 0, kThick), skin(s, 1, 1, kThick) + vec3(0, 0, kThick), skin(s, 1, -1, kThick) + vec3(0, 0, kThick), skin(s, 0.6f, -1, kThick) + vec3(0, 0, kThick), kPlank * 0.75f, kStd);
        b.box({0, s.rim + 0.04f, s.z + 0.05f}, {s.halfBeam + 0.08f, 0.05f, 0.13f}, kDark * 1.5f, kStd);
    }
    // Keel and stem
    for (int i = 0; i < rings; ++i) {
        const HullSection p = hull.at(ringZ(i)), q = hull.at(ringZ(i + 1));
        const vec3 from{0, p.keel, p.z}, to{0, q.keel, q.z}, axis = glm::normalize(to - from);
        b.box(0.5f * (from + to), {0.07f, 0.12f, 0.5f * glm::length(to - from) + 0.02f}, style.keel, kStd, {1, 0, 0}, glm::cross(axis, vec3(1, 0, 0)));
    }
    if (!style.stem) return;
    const HullSection stem = hull.at(hull.zMax());
    b.box({0, 0.5f * (stem.keel + stem.rim) + 0.1f, stem.z + 0.03f}, {0.09f, 0.5f * (stem.rim - stem.keel) + 0.2f, 0.12f}, style.keel, kStd);
}

void crowsNest(MeshBuilder& b, const HullShape& hull, const CrowsNest& nest, vec3 wood, vec3 rail, vec3 rope) {
    const vec3 c = nest.floor;
    const float r = nest.radius;
    constexpr int kStaves = 16;
    auto out = [](int i, float radius) { const float a = 2.0f * kPi * static_cast<float>(i) / kStaves; return vec3(std::sin(a) * radius, 0.0f, std::cos(a) * radius); };
    // Brackets below, boards, staves, and a hoop to hold on to
    b.tube({c - vec3(0, 0.75f, 0), c - vec3(0, 0.13f, 0)}, {nest.mast + 0.05f, 0.62f * r}, 10, [&](int, int k) { return wood * (k % 2 ? 0.75f : 0.85f); }, kStd, false);
    for (int i = 0; i < kStaves; ++i) {
        const vec3 p = out(i, r), q = out(i + 1, r), up{0, 0.02f, 0}, down{0, -0.12f, 0}, tone = wood * (i % 3 == 0 ? 0.9f : i % 3 == 1 ? 1.05f : 1.0f);
        b.flatTri(c + up, c + p + up, c + q + up, tone, kStd);
        b.flatTri(c + down, c + q + down, c + p + down, tone * 0.6f, kStd);
        b.flatQuad(c + p + down, c + q + down, c + q + up, c + p + up, tone * 0.8f, kStd);
        rod(b, c + p * 0.97f, c + p * 0.97f + vec3(0, nest.rail, 0), 0.028f, 0.024f, tone, 6);
    }
    for (const auto& [y, thick, tone] : {std::tuple(nest.rail, 0.045f, 1.0f), std::tuple(0.45f * nest.rail, 0.022f, 0.8f)}) {
        std::vector<vec3> hoop;
        for (int i = 0; i <= 2 * kStaves; ++i) { const float a = kPi * static_cast<float>(i) / kStaves; hoop.push_back(c + vec3(std::sin(a) * r * 0.97f, y, std::cos(a) * r * 0.97f)); }
        b.tube(hoop, std::vector<float>(hoop.size(), thick), 7, [&](int, int k) { return rail * tone * (k % 2 ? 0.92f : 1.05f); }, kStd, false);
    }
    for (const float side : {1.0f, -1.0f}) {
        std::vector<Shroud> lines;
        for (const float z : nest.shrouds) lines.push_back(shroudOf(hull, nest, side, z));
        for (const Shroud& s : lines) {
            rod(b, s.foot, s.head, 0.026f, 0.020f, rope, 5);
            b.box(s.foot + 0.02f * (s.head - s.foot), {0.06f, 0.10f, 0.06f}, wood * 0.5f, kStd);
        }
        const int rungs = static_cast<int>((lines[0].head.y - lines[0].foot.y) / 0.42f);
        for (int i = 1; i < rungs; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(rungs);
            for (size_t k = 0; k + 1 < lines.size(); ++k) rod(b, glm::mix(lines[k].foot, lines[k].head, t), glm::mix(lines[k + 1].foot, lines[k + 1].head, t), 0.015f, 0.015f, rope * 1.25f, 4);
        }
    }
}

} // namespace ocean::ship
