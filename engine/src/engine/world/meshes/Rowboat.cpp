#include "engine/boats/Tender.hpp"
#include "engine/world/meshes/Meshes.hpp"
#include "engine/world/meshes/ShipParts.hpp"

namespace ocean {

using namespace ship;

void meshRowboatHull(MeshBuilder& b) {
    const HullShape& hull = boatTypes()[tenderType()].hull;
    const vec3 white{0.74f, 0.71f, 0.63f}, inside{0.42f, 0.27f, 0.14f};
    constexpr int kLong = 26, kHigh = 6;
    const auto skin = [&](int i, int k, float side, float in) {
        const HullSection s = hull.at(glm::mix(hull.zMin(), hull.zMax(), static_cast<float>(i) / kLong));
        const float t = static_cast<float>(k) / kHigh;
        return vec3(side * std::max(s.halfBeam * std::pow(t, hull.fullness) - in, 0.0f), glm::mix(s.keel, s.rim, t) + (k == 0 ? in : 0.0f), s.z);
    };
    for (int i = 0; i < kLong; ++i)
        for (int k = 0; k < kHigh; ++k)
            for (const float side : {1.0f, -1.0f})
                for (const float in : {0.0f, 0.035f}) {
                    const vec3 p = skin(i, k, side, in), q = skin(i + 1, k, side, in), r = skin(i + 1, k + 1, side, in), s = skin(i, k + 1, side, in);
                    const vec3 color = in > 0.0f ? inside * (k % 2 ? 0.92f : 1.05f) : k + 1 == kHigh ? kOak * 1.3f : white * (k % 2 ? 0.94f : 1.0f);
                    if ((side > 0.0f) == (in == 0.0f)) b.flatQuad(p, s, r, q, color, kStd);
                    else b.flatQuad(p, q, r, s, color, kStd);
                }
    for (const float side : {1.0f, -1.0f})
        for (int i = 0; i < kLong; ++i) rod(b, skin(i, kHigh, side, 0.015f), skin(i + 1, kHigh, side, 0.015f), 0.035f, 0.035f, kOak);
    for (int k = 0; k < kHigh; ++k) { // the transom, seen from both sides
        const vec3 p = skin(0, k, 1, 0), q = skin(0, k, -1, 0), r = skin(0, k + 1, -1, 0), t = skin(0, k + 1, 1, 0), in{0, 0, 0.03f};
        b.flatQuad(p, q, r, t, kOak * (k % 2 ? 1.2f : 1.35f), kStd);
        b.flatQuad(p + in, t + in, r + in, q + in, kOak * 1.2f, kStd);
    }
    rod(b, skin(0, kHigh, 1, 0), skin(0, kHigh, -1, 0), 0.03f, 0.03f, kOak);
    { // stem and the ring for the rope
        const vec3 foot = skin(kLong - 2, 0, 1, 0), top = skin(kLong, kHigh, 1, 0) * vec3(0, 1, 1), knee = skin(kLong, 0, 1, 0);
        rod(b, foot, knee, 0.03f, 0.045f, kOak), rod(b, knee, top + vec3(0, 0.07f, 0), 0.055f, 0.05f, kOak);
        const vec3 ring = boatTypes()[tenderType()].ring;
        for (int i = 0; i < 10; ++i) {
            const auto at = [&](int n) { const float a = 0.628318f * static_cast<float>(n); return ring + vec3(0.06f * std::cos(a), 0.06f * std::sin(a), 0.07f); };
            rod(b, at(i), at(i + 1), 0.011f, 0.011f, kIron, 5);
        }
    }
    b.box({0, -0.13f, -0.1f}, {0.42f, 0.02f, 2.0f}, inside * 0.8f, kStd); // bottom boards
    for (const float z : {-1.9f, -0.95f, 0.15f, 1.3f}) b.box({0, 0.24f, z}, {hull.halfWidth(z, 0.24f) - 0.03f, 0.022f, 0.13f}, inside * 1.2f, kStd);
    for (const float z : {-0.53f, 0.57f})
        for (const float side : {1.0f, -1.0f})
            for (const float d : {-0.05f, 0.05f}) rod(b, {side * hull.at(z).halfBeam, hull.at(z).rim, z + d}, {side * hull.at(z).halfBeam, hull.at(z).rim + 0.13f, z + d}, 0.012f, 0.012f, kIron);
}

void meshOar(MeshBuilder& b) { // rowlock at the origin, the blade towards +X
    rod(b, {-kOarIn, 0, 0}, {kOarOut - 0.5f, 0, 0}, 0.022f, 0.026f, kPlank * 1.2f, 8);
    b.box({kOarOut - 0.27f, 0, 0}, {0.27f, 0.075f, 0.012f}, kPlank * 1.3f, kStd);
}

} // namespace ocean
