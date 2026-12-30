#pragma once

#include "engine/world/HouseType.hpp"
#include "engine/world/meshes/Decor.hpp"

#include <functional>

// What the meshes of all houses are put together with (Houses.cpp, JapaneseHouses.cpp).
namespace ocean::housing {

using namespace decor;

inline const vec3 kUp{0, 1, 0};
inline constexpr float kWall = HouseType::kWall, kPlate = 0.07f; // walls end in the thickness of the roof

// A flat piece whose front is on the side of `out`.
inline void face(MeshBuilder& b, vec3 p, vec3 q, vec3 r, vec3 s, vec3 out, vec3 color, MeshMaterial mat = kStd) {
    if (glm::dot(glm::cross(q - p, r - p) + glm::cross(r - p, s - p), out) >= 0.0f) b.flatQuad(p, q, r, s, color, mat);
    else b.flatQuad(s, r, q, p, color, mat);
}

// One outer wall: `t` runs along it, `y` up, `d` outwards from its outer face.
struct Wall {
    Side side;
    vec3 along, out;
    float reach, off; // half length, distance of the outer face from the middle
    bool gable;
    vec3 at(float t, float y, float d) const { return along * t + kUp * y + out * (off + d); }
};
inline std::array<Wall, 4> wallsOf(const HouseType& h) {
    auto make = [&](Side s) {
        const bool ends = s == Side::Front || s == Side::Back;
        const float sign = s == Side::Front || s == Side::Right ? 1.0f : -1.0f;
        return Wall{s, ends ? vec3(1, 0, 0) : vec3(0, 0, 1), ends ? vec3(0, 0, sign) : vec3(sign, 0, 0), ends ? h.half.x : h.half.y, ends ? h.half.y : h.half.x,
                    ends ? h.roof.shape == RoofShape::GableZ : h.roof.shape == RoofShape::GableX};
    };
    return {make(Side::Front), make(Side::Back), make(Side::Left), make(Side::Right)};
}

struct Cell {
    float t0, t1, y0, y1;
};

// Works on a wall with its windows, doors and gable cut out.
class WallBuilder {
public:
    MeshMaterial coat = kStd, inner = kStd; // what the slabs are finished with, outside and towards the room
    WallBuilder(Painter& b, const HouseType& h, const Wall& w) : m_b(b), m_h(h), m_w(w) {
        for (const HouseOpening& o : h.openings)
            if (o.side == w.side) m_holes.push_back({o.at - 0.5f * o.width, o.at + 0.5f * o.width, h.level(o.storey) + o.sill, h.level(o.storey) + o.sill + o.height});
    }
    // Slab of the wall between two depths, minus the openings.
    void piece(Cell c, float d0, float d1, vec3 color, size_t hole = 0) {
        if (c.t1 - c.t0 < 1e-3f || c.y1 - c.y0 < 1e-3f) return;
        for (; hole < m_holes.size(); ++hole) {
            const Cell& o = m_holes[hole];
            if (o.t1 <= c.t0 || o.t0 >= c.t1 || o.y1 <= c.y0 || o.y0 >= c.y1) continue;
            const float lo = std::max(c.y0, o.y0), hi = std::min(c.y1, o.y1);
            piece({c.t0, c.t1, c.y0, o.y0}, d0, d1, color, hole + 1);
            piece({c.t0, c.t1, o.y1, c.y1}, d0, d1, color, hole + 1);
            piece({c.t0, o.t0, lo, hi}, d0, d1, color, hole + 1);
            piece({o.t1, c.t1, lo, hi}, d0, d1, color, hole + 1);
            return;
        }
        if (m_w.gable && c.t0 < 0.0f && c.t1 > 0.0f && c.y1 > m_h.eaves()) {
            piece({c.t0, 0.0f, c.y0, c.y1}, d0, d1, color, hole);
            piece({0.0f, c.t1, c.y0, c.y1}, d0, d1, color, hole);
            return;
        }
        if (m_w.gable && c.y1 > m_h.eaves()) { // follow the slope of the roof exactly
            const float edge = m_w.reach * (1.0f - (c.y1 - m_h.eaves() - 0.03f) / m_h.roof.rise), end = m_w.reach * (1.0f - (c.y0 - m_h.eaves() - 0.03f) / m_h.roof.rise);
            c.t0 = std::max(c.t0, -end), c.t1 = std::min(c.t1, end);
            if (c.t1 - c.t0 < 1e-3f) return;
            for (const float cut : {-edge, edge})
                if (cut > c.t0 + 2e-3f && cut < c.t1 - 2e-3f) {
                    piece({c.t0, cut, c.y0, c.y1}, d0, d1, color, hole);
                    piece({cut, c.t1, c.y0, c.y1}, d0, d1, color, hole);
                    return;
                }
        }
        const float a = std::clamp(roofAt(c.t0), c.y0, c.y1), z = std::clamp(roofAt(c.t1), c.y0, c.y1);
        if (a - c.y0 < 1e-3f && z - c.y0 < 1e-3f) return;
        const vec3 lo0 = m_w.at(c.t0, c.y0, d0), lo1 = m_w.at(c.t0, c.y0, d1), hi0 = m_w.at(c.t0, a, d0), hi1 = m_w.at(c.t0, a, d1);
        const vec3 ro0 = m_w.at(c.t1, c.y0, d0), ro1 = m_w.at(c.t1, c.y0, d1), rh0 = m_w.at(c.t1, z, d0), rh1 = m_w.at(c.t1, z, d1);
        face(m_b, lo1, ro1, rh1, hi1, m_w.out, color, coat);
        face(m_b, lo0, ro0, rh0, hi0, -m_w.out, color, inner);
        if (d1 - d0 < 0.075f) { // boards and stones: their edges take the light of the wall, or a lamp round the corner would pick them all out
            auto edge = [&](vec3 p, vec3 q, vec3 r, vec3 s) {
                const vec3 n = d1 > -0.5f * kWall + 1e-3f ? m_w.out : -m_w.out, dark = color * 0.6f;
                m_b.quad(m_b.vertex(p, n, dark, coat), m_b.vertex(q, n, dark, coat), m_b.vertex(r, n, dark, coat), m_b.vertex(s, n, dark, coat));
            };
            const bool turned = glm::dot(glm::cross(m_w.along, kUp), m_w.out) < 0.0f; // which way round shows its front
            auto wound = [&](vec3 p, vec3 q, vec3 r, vec3 s) { if (turned) edge(s, r, q, p); else edge(p, q, r, s); };
            wound(lo0, lo1, hi1, hi0);
            wound(ro1, ro0, rh0, rh1);
            wound(hi1, rh1, rh0, hi0);
            wound(lo0, ro0, ro1, lo1);
            return;
        }
        face(m_b, lo0, lo1, hi1, hi0, -m_w.along, color);
        face(m_b, ro0, ro1, rh1, rh0, m_w.along, color);
        face(m_b, hi0, hi1, rh1, rh0, kUp, color);
        face(m_b, lo0, lo1, ro1, ro0, -kUp, color);
    }
    float roofAt(float t) const { return m_h.eaves() + (m_w.gable ? m_h.roof.rise * (1.0f - std::abs(t) / m_w.reach) + 0.03f : kPlate); }
    float peak() const { return m_h.eaves() + (m_w.gable ? m_h.roof.rise + 0.03f : kPlate); }
    void timber(float t0, float y0, float t1, float y1, float half, vec3 color) { // a beam in the face of the wall
        const vec3 a = m_w.at(t0, y0, 0.02f), z = m_w.at(t1, y1, 0.02f);
        const vec3 dir = glm::normalize(z - a);
        m_b.box(0.5f * (a + z), {0.5f * glm::length(z - a), half, 0.035f}, color, kStd, dir, glm::normalize(glm::cross(m_w.out, dir)));
    }

private:
    Painter& m_b;
    const HouseType& m_h;
    Wall m_w;
    std::vector<Cell> m_holes;
};

// --- Japanese houses (JapaneseHouses.cpp): dark timber, sliding screens of paper, roofs of grey tiles that curve up
void paperWall(Painter& b, const HouseType& h, const Wall& w, bool detailed);
void paperWallInside(Painter& b, const HouseType& h, const Wall& w);
void paperOpening(Painter& b, const HouseType& h, const Wall& w, const HouseOpening& o, bool detailed);
void kawaraRoof(Painter& b, const HouseType& h, bool detailed);
void skirtRoofs(Painter& b, const HouseType& h, bool detailed); // over the ground floor, all round
void engawa(Painter& b, const HouseType& h, bool detailed);     // an open veranda
void noren(Painter& b, const HouseType& h);                     // the cloth over the door of a shop
void tatami(Painter& b, const HouseType& h, int storey);
// A small roof on its own: ridge along X, `half` out to the edges
void tiledGable(Painter& b, vec3 eaves, glm::vec2 half, float rise, float curve, vec3 color, float tile = 0.22f);

} // namespace ocean::housing
