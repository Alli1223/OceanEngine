#include "engine/boats/BoatType.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace ocean {

const std::vector<BoatType>& boatTypes() {
    static const std::vector<BoatType> types{sloop(), galleon(ShipStyle::Wooden), galleon(ShipStyle::Cute80s), barge(), junk(), warGalleon(), greatBritain(), royalClipper(), royalClipper(false), rowboat()};
    return types;
}
std::span<const BoatType> shipTypes() {
    static const auto count = static_cast<size_t>(std::ranges::count(boatTypes(), false, &BoatType::tender));
    return std::span(boatTypes()).first(count);
}
uint16_t tenderType() { return static_cast<uint16_t>(shipTypes().size()); }

HullSection HullShape::at(float z) const {
    const size_t n = sections.size();
    size_t i = 0;
    while (i + 2 < n && z > sections[i + 1].z) ++i;
    const HullSection &a = sections[i > 0 ? i - 1 : 0], &b = sections[i], &c = sections[i + 1], &d = sections[std::min(i + 2, n - 1)];
    const float t = std::clamp((z - b.z) / (c.z - b.z), 0.0f, 1.0f);
    auto curve = [&](float p0, float p1, float p2, float p3) { // Catmull-Rom, kept between its neighbours
        const float v = 0.5f * (2.0f * p1 + (p2 - p0) * t + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t * t + (3.0f * p1 - p0 - 3.0f * p2 + p3) * t * t * t);
        const float slack = 0.1f * std::abs(p2 - p1);
        return std::clamp(v, std::min(p1, p2) - slack, std::max(p1, p2) + slack);
    };
    return {z, std::max(curve(a.halfBeam, b.halfBeam, c.halfBeam, d.halfBeam), 0.0f), curve(a.keel, b.keel, c.keel, d.keel),
            curve(a.rim, b.rim, c.rim, d.rim)};
}

float HullShape::halfWidth(float z, float y) const {
    if (z < zMin() || z > zMax()) return 0.0f;
    const HullSection s = at(z);
    if (y < s.keel || y > s.rim) return 0.0f;
    return s.halfBeam * std::pow((y - s.keel) / (s.rim - s.keel), fullness);
}

void addHullSolids(BoatType& type, const std::vector<DeckLevel>& decks, const std::vector<HullGate>& gates) {
    const HullShape& hull = type.hull;
    constexpr float kSkin = 0.09f;
    const float slice = hull.zMax() - hull.zMin() > 60.0f ? 1.0f : 0.5f; // the lines of a long hull are gentler
    const int slices = static_cast<int>(std::ceil((hull.zMax() - hull.zMin()) / slice));
    const float dz = (hull.zMax() - hull.zMin()) / static_cast<float>(slices);
    for (int i = 0; i < slices; ++i) {
        const float z0 = hull.zMin() + dz * static_cast<float>(i), z1 = z0 + dz, z = 0.5f * (z0 + z1);
        const HullSection s = hull.at(z);
        std::vector<const DeckLevel*> levels;
        for (const DeckLevel& d : decks)
            if (z >= d.zMin && z <= d.zMax) levels.push_back(&d);
        for (const DeckLevel* deck : levels) {
            const float w = hull.halfWidth(z, deck->y), h = 0.5f * deck->thickness;
            if (w > 0.1f)
                deckPieces(*deck, z0, z1, w, [&](float xa, float xb, float za, float zb) {
                    type.solids.push_back({{0.5f * (xa + xb), deck->y - h, 0.5f * (za + zb)}, {0.5f * (xb - xa), h, 0.5f * (zb - za) + 0.01f}});
                });
        }
        const bool gate = std::any_of(gates.begin(), gates.end(), [&](const HullGate& g) { return z > g.zMin && z < g.zMax; });
        // The skin, one piece per deck: the hull is narrower further down.
        for (size_t k = 0; k < std::max<size_t>(levels.size(), 1); ++k) {
            const DeckLevel* deck = levels.empty() ? nullptr : levels[k];
            const bool highest = k + 1 >= levels.size();
            const float bottom = k == 0 ? s.keel : deck->y, top = !highest ? levels[k + 1]->y : gate && deck ? deck->y : s.rim;
            const float level = deck ? deck->y + 0.45f : 0.5f * (s.keel + s.rim);
            const float w0 = hull.halfWidth(z0 + 1e-3f, std::min(level, hull.at(z0).rim)), w1 = hull.halfWidth(z1 - 1e-3f, std::min(level, hull.at(z1).rim));
            for (const float side : {1.0f, -1.0f})
                type.solids.push_back({{side * 0.5f * (w0 + w1), 0.5f * (top + bottom), z},
                                       {kSkin, 0.5f * (top - bottom), 0.5f * std::hypot(dz, w1 - w0) + 0.03f},
                                       side * std::atan2(w1 - w0, dz)});
        }
    }
    // Transom
    const HullSection stern = hull.at(hull.zMin());
    type.solids.push_back({{0.0f, 0.5f * (stern.rim + stern.keel), hull.zMin()}, {stern.halfBeam, 0.5f * (stern.rim - stern.keel), kSkin}});
}

LeakSite leakInSide(const HullShape& hull, float z, float y, float side) {
    constexpr float kLining = 0.21f, kStep = 0.2f;
    const float width = hull.halfWidth(z, y);
    const glm::vec3 up{side * (hull.halfWidth(z, y + kStep) - hull.halfWidth(z, y - kStep)), 2.0f * kStep, 0.0f}, along{side * (hull.halfWidth(z + kStep, y) - hull.halfWidth(z - kStep, y)), 0.0f, 2.0f * kStep};
    glm::vec3 n = glm::normalize(glm::cross(up, along));
    if (n.x * side > 0.0f) n = -n;
    return {{side * (width - kLining), y, z}, n};
}

} // namespace ocean
