#include "engine/world/HouseType.hpp"
#include "engine/world/meshes/Decor.hpp"
#include "engine/world/meshes/Meshes.hpp"

// Builds any house from its description (HouseType.hpp).
namespace ocean {

using namespace decor;

namespace {

const vec3 kUp{0, 1, 0};
constexpr float kWall = HouseType::kWall, kPlate = 0.07f; // walls end in the thickness of the roof

// A flat piece whose front is on the side of `out`.
void face(MeshBuilder& b, vec3 p, vec3 q, vec3 r, vec3 s, vec3 out, vec3 color, MeshMaterial mat = kStd) {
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
std::array<Wall, 4> wallsOf(const HouseType& h) {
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
    MeshMaterial coat = kStd; // what the slabs are finished with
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
        face(m_b, lo0, ro0, rh0, hi0, -m_w.out, color);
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

void outerWall(Painter& b, const HouseType& h, const Wall& w, bool detailed) {
    WallBuilder wall(b, h, w);
    const float base = h.floor - 0.12f, peak = wall.peak(), reach = w.reach;
    constexpr float kCore = -0.5f * kWall; // the lining takes the inner half
    const Cell whole{-reach, reach, base, peak};
    const bool painted = h.finish == WallFinish::Timbered || h.finish == WallFinish::Plaster || h.finish == WallFinish::Clapboard;
    if (painted) wall.coat = MeshMaterial::HouseWall;
    if (!detailed) {
        wall.piece(whole, kCore, 0.0f, h.wall);
        if (h.finish == WallFinish::Timbered)
            for (const float y : {h.floor + 0.02f, h.eaves() - 0.08f}) wall.timber(-reach, y, reach, y, 0.09f, h.trim);
        return;
    }
    switch (h.finish) {
    case WallFinish::Planks: {
        wall.piece(whole, kCore, -0.03f, h.wall * 0.55f);
        const int n = static_cast<int>(2.0f * reach / 0.21f);
        for (int i = 0; i < n; ++i) {
            const float t = -reach + 2.0f * reach * static_cast<float>(i) / static_cast<float>(n), e = 2.0f * reach / static_cast<float>(n);
            wall.piece({t + 0.004f, t + e - 0.004f, base - b.rng().range(0.0f, 0.07f), peak}, -0.03f, b.rng().range(-0.006f, 0.014f), jitterColor(b.rng(), h.wall, 0.16f));
        }
        break;
    }
    case WallFinish::Clapboard: {
        wall.piece(whole, kCore, -0.03f, h.wall * 0.7f);
        constexpr float kCourse = 0.19f;
        for (float y = base; y < peak; y += kCourse) wall.piece({-reach, reach, y + 0.006f, std::min(y + kCourse, peak)}, -0.03f, 0.012f + 0.012f * static_cast<float>(static_cast<int>((y - base) / kCourse + 0.5f) % 2), jitterColor(b.rng(), h.wall, 0.07f));
        break;
    }
    case WallFinish::Bamboo: {
        wall.piece(whole, kCore, -0.05f, h.wall * 0.4f);
        const int n = static_cast<int>(2.0f * reach / 0.12f);
        for (int i = 0; i < n; ++i) {
            const float e = 2.0f * reach / static_cast<float>(n), t = -reach + e * static_cast<float>(i);
            const vec3 cane = jitterColor(b.rng(), h.wall, 0.16f);
            for (float y = base - 0.1f; y < peak;) { // canes with their knots
                const float to = std::min(y + b.rng().range(0.5f, 0.9f), peak);
                wall.piece({t + 0.008f, t + e - 0.008f, y, to - 0.022f}, -0.05f, 0.0f, cane * b.rng().range(0.95f, 1.06f));
                wall.piece({t + 0.003f, t + e - 0.003f, to - 0.022f, to}, -0.05f, 0.01f, cane * 0.72f);
                y = to;
            }
        }
        for (const float y : {h.floor + 0.55f, h.floor + 1.9f}) { // lashed rails
            wall.piece({-reach, reach, y - 0.035f, y + 0.035f}, 0.0f, 0.045f, h.trim * 1.7f);
        }
        break;
    }
    case WallFinish::Stone: {
        wall.piece(whole, kCore, -0.02f, h.wall * 0.62f);
        int row = 0;
        for (float y = base; y < peak; ++row) {
            const float course = b.rng().range(0.17f, 0.27f);
            for (float t = -reach; t < reach - 0.01f;) {
                float e = b.rng().range(0.24f, 0.52f);
                if (reach - t - e < 0.2f) e = reach - t;
                const vec3 stone = jitterColor(b.rng(), h.wall, 0.17f) * (b.rng().chance(0.12f) ? vec3(1.18f, 1.05f, 0.85f) : vec3(1.0f));
                wall.piece({t + 0.012f, t + e - 0.012f, y + 0.012f, std::min(y + course, peak) - 0.012f}, -0.02f, b.rng().range(0.004f, 0.036f), stone);
                t += e;
            }
            y += course;
        }
        break;
    }
    case WallFinish::Logs: { // round, with moss in between
        wall.piece(whole, kCore, -0.04f, vec3(0.17f, 0.15f, 0.085f));
        constexpr float kLog = 0.27f;
        const float shift = w.side == Side::Front || w.side == Side::Back ? 0.0f : 0.5f * kLog; // laid crosswise, one on the other
        for (float y = base - shift; y < peak; y += kLog) {
            const vec3 log = jitterColor(b.rng(), h.wall, 0.16f);
            const std::array<glm::vec3, 5> bands{{{0.012f, 0.05f, 0.62f}, {0.05f, 0.10f, 0.85f}, {0.10f, 0.18f, 1.08f}, {0.18f, 0.225f, 0.95f}, {0.225f, 0.258f, 0.72f}}};
            const std::array<float, 5> out{0.005f, 0.045f, 0.065f, 0.045f, 0.005f};
            for (size_t i = 0; i < bands.size(); ++i) wall.piece({-reach, reach, std::max(y + bands[i].x, base), std::min(y + bands[i].y, peak)}, -0.04f, out[i], log * bands[i].z);
            const float mid = y + 0.5f * kLog;
            if (mid > base && mid < h.eaves() - 0.1f)
                for (const float s : {-1.0f, 1.0f}) {
                    const float end = reach + b.rng().range(0.20f, 0.30f);
                    rod(b, w.at(s * (reach - 0.10f), mid, -0.065f), w.at(s * end, mid, -0.065f), 0.125f, 0.120f, log, 9);
                    b.cone(w.at(s * end, mid, -0.065f), w.at(s * (end + 0.004f), mid, -0.065f), 0.119f, 9, h.wall * 1.7f, kStd);
                }
        }
        break;
    }
    case WallFinish::Shakes: { // split by hand, gone silver here and there
        wall.piece(whole, kCore, -0.03f, h.wall * 0.5f);
        int row = 0;
        for (float y = base - 0.06f; y < peak; y += 0.26f, ++row)
            for (float t = -reach; t < reach - 0.01f;) {
                float e = b.rng().range(0.11f, 0.24f);
                if (reach - t - e < 0.09f) e = reach - t;
                const float age = b.rng().range(0.0f, 0.5f);
                const vec3 shake = glm::mix(jitterColor(b.rng(), h.wall, 0.18f), vec3(dot(h.wall, vec3(0.4f))) * vec3(1.12f, 1.0f, 0.88f), age);
                wall.piece({t + 0.004f, t + e - 0.004f, y + b.rng().range(-0.025f, 0.02f), std::min(y + 0.26f, peak)}, -0.03f, b.rng().range(0.004f, 0.026f), shake);
                t += e;
            }
        break;
    }
    case WallFinish::Plaster: {
        wall.piece(whole, kCore, 0.0f, h.wall);
        wall.coat = kStd; // where it has come off, the stones show
        const vec3 stone{0.36f, 0.32f, 0.26f};
        for (int patch = 0; patch < 3; ++patch) {
            const float at = b.rng().range(-reach + 0.6f, reach - 0.6f), up = base + (patch ? b.rng().range(0.1f, 0.35f) : b.rng().range(1.0f, h.eaves() - base - 0.6f));
            for (int i = 0; i < 7; ++i) {
                const float t = at + b.rng().range(-0.5f, 0.5f), y = up + 0.15f * static_cast<float>(i % 3), e = b.rng().range(0.10f, 0.18f);
                if (std::ranges::any_of(h.openings, [&](const HouseOpening& o) { return o.side == w.side && std::abs(t - o.at) < 0.5f * o.width + 0.75f; })) continue;
                wall.piece({t - e, t + e, y, y + 0.135f}, 0.0f, 0.012f, jitterColor(b.rng(), stone, 0.15f));
            }
        }
        for (float t = -reach; t < reach - 0.01f;) { // a plinth of stones
            const float e = std::min(b.rng().range(0.3f, 0.55f), reach - t);
            wall.piece({t + 0.008f, t + e - 0.008f, base, base + 0.24f}, 0.0f, b.rng().range(0.03f, 0.05f), jitterColor(b.rng(), stone, 0.14f));
            t += e;
        }
        break;
    }
    case WallFinish::Timbered: {
        wall.piece(whole, kCore, 0.0f, h.wall);
        const vec3 beam = h.trim;
        const float top = h.eaves();
        for (const float s : {-1.0f, 1.0f}) wall.timber(s * (reach - 0.09f), base, s * (reach - 0.09f), top, 0.10f, beam);
        for (int k = 0; k <= h.storeys; ++k) wall.timber(-reach, h.level(k) - (k == h.storeys ? 0.09f : -0.03f), reach, h.level(k) - (k == h.storeys ? 0.09f : -0.03f), 0.095f, beam);
        for (int k = 0; k < h.storeys; ++k) { // posts either side of the openings, braces in the corners
            const float lo = h.level(k), hi = h.level(k + 1);
            for (const HouseOpening& o : h.openings)
                if (o.side == w.side && o.storey == k)
                    for (const float s : {-1.0f, 1.0f}) {
                        const float t = o.at + s * (0.5f * o.width + 0.09f);
                        if (std::abs(t) < reach - 0.25f) wall.timber(t, lo, t, hi, 0.065f, beam);
                    }
            for (const float s : {-1.0f, 1.0f}) {
                const float t = s * (reach - 0.15f), u = s * (reach - 0.85f);
                const bool free = std::ranges::none_of(h.openings, [&](const HouseOpening& o) { return o.side == w.side && o.storey == k && std::abs(o.at - s * (reach - 0.5f)) < 0.5f * o.width + 0.45f; });
                if (free) wall.timber(t, lo + 0.9f, u, lo + 0.1f, 0.06f, beam), wall.timber(t, hi - 0.9f, u, hi - 0.15f, 0.06f, beam);
            }
        }
        if (w.gable) {
            const float rise = h.roof.rise;
            wall.timber(0.0f, top, 0.0f, top + rise * 0.94f, 0.08f, beam);
            wall.timber(-reach * 0.52f, top + 0.44f * rise, reach * 0.52f, top + 0.44f * rise, 0.07f, beam);
            for (const float s : {-1.0f, 1.0f}) {
                wall.timber(s * reach * 0.62f, top, s * reach * 0.18f, top + 0.44f * rise, 0.06f, beam);
                wall.timber(s * reach * 0.985f, top, s * 0.03f, top + rise * 0.965f, 0.075f, beam);
            }
        }
        break;
    }
    }
    wall.coat = kStd;
    if (h.finish != WallFinish::Timbered) { // corner posts, or dressed stones
        for (const float s : {-1.0f, 1.0f}) {
            if (h.finish == WallFinish::Logs) continue;
            if (h.finish == WallFinish::Stone || h.finish == WallFinish::Plaster) {
                int i = 0;
                for (float y = base; y < h.eaves() - 0.2f; y += 0.34f, ++i) wall.piece({s > 0 ? reach - (i % 2 ? 0.42f : 0.26f) : -reach, s > 0 ? reach : -reach + (i % 2 ? 0.42f : 0.26f), y + 0.008f, y + 0.332f}, 0.0f, 0.045f, jitterColor(b.rng(), h.finish == WallFinish::Stone ? h.wall * 1.35f : vec3(0.44f, 0.39f, 0.31f), 0.08f));
            } else wall.piece({s > 0 ? reach - 0.13f : -reach, s > 0 ? reach : -reach + 0.13f, base - 0.05f, h.eaves()}, 0.0f, 0.04f, h.finish == WallFinish::Clapboard ? h.trim : h.trim * 1.5f);
        }
        if (w.gable) for (const float s : {-1.0f, 1.0f}) wall.timber(s * reach, h.eaves() - 0.02f, s * 0.02f, h.eaves() + h.roof.rise - 0.05f, 0.07f, h.trim);
    }
}

void openingTrim(Painter& b, const HouseType& h, const Wall& w, const HouseOpening& o, bool detailed) {
    const float y0 = h.level(o.storey) + o.sill, y1 = y0 + o.height, hw = 0.5f * o.width;
    const vec3 frame = h.finish == WallFinish::Stone || h.finish == WallFinish::Timbered || h.finish == WallFinish::Plaster ? vec3(0.50f, 0.45f, 0.35f) : h.finish == WallFinish::Clapboard ? h.trim : h.trim * 1.9f;
    if (!detailed) { // from afar: shut, and lit by night
        if (o.door) b.box(w.at(o.at, 0.5f * (y0 + y1), -0.03f), {hw, 0.5f * o.height, 0.02f}, h.door, MeshMaterial::HouseTrim, w.along);
        else b.box(w.at(o.at, 0.5f * (y0 + y1), -0.03f), {hw, 0.5f * o.height, 0.02f}, {0.95f, 0.52f, 0.20f}, MeshMaterial::Lamp, w.along);
        return;
    }
    auto bar = [&](float t, float y, float d, vec3 half, vec3 color) { b.box(w.at(t, y, d), half, color, kStd, w.along); };
    for (const float s : {-1.0f, 1.0f}) bar(o.at + s * (hw + 0.035f), 0.5f * (y0 + y1), -0.03f, {0.045f, 0.5f * o.height + 0.05f, 0.085f}, frame);
    bar(o.at, y1 + 0.04f, -0.025f, {hw + 0.11f, 0.05f, 0.095f}, frame * 1.05f);
    if (o.door) {
        // The door stands open against the wall, hung on the left
        const float width = o.width > 1.4f ? hw : o.width; // wide doorways have two leaves
        for (const float s : {-1.0f, 1.0f}) {
            if (width == o.width && s != (&o == &h.mainDoor() ? h.hinge() : -1.0f)) continue;
            const float turn = 1.95f; // radians from shut
            const vec3 hinge = w.at(o.at + s * hw, y0 + 0.02f, 0.05f), leaf = w.along * (-s * std::cos(turn)) + w.out * std::sin(turn);
            const vec3 mid = hinge + leaf * (0.5f * width) + kUp * (0.5f * o.height - 0.02f), thin = glm::cross(leaf, kUp);
            const int planks = static_cast<int>(width / 0.17f);
            for (int i = 0; i < planks; ++i) {
                const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(planks) - 0.5f;
                b.box(mid + leaf * (t * width), {0.5f * width / static_cast<float>(planks) - 0.004f, 0.5f * o.height - 0.03f, 0.024f}, jitterColor(b.rng(), h.door, 0.10f), MeshMaterial::HouseTrim, leaf);
            }
            for (const float y : {-0.62f, 0.62f}) for (const float side : {-1.0f, 1.0f}) {
                b.box(mid + kUp * y + thin * (side * 0.030f), {0.46f * width, 0.055f, 0.012f}, h.door * 0.62f, kStd, leaf);
                b.box(mid + kUp * y - leaf * (0.32f * width) + thin * (side * 0.044f), {0.15f * width, 0.018f, 0.006f}, kIron * 1.4f, kStd, leaf);
            }
            for (const float side : {-1.0f, 1.0f}) ring(b, mid + leaf * (0.38f * width) + thin * (side * 0.05f), thin, 0.045f, 0.010f, b.c.gold, 12);
        }
        bar(o.at, y0 + 0.012f, -0.02f, {hw, 0.014f, 0.12f}, h.trim * 1.5f); // threshold
        return;
    }
    // Sill, glazing bars, shutters and flowers
    bar(o.at, y0 - 0.03f, 0.03f, {hw + 0.13f, 0.035f, 0.13f}, frame * 1.05f);
    if (o.width < 1.8f) {
        bar(o.at, 0.5f * (y0 + y1), -0.05f, {0.014f, 0.5f * o.height, 0.014f}, frame);
        bar(o.at, y0 + 0.55f * o.height, -0.05f, {hw, 0.014f, 0.014f}, frame);
    }
    if (h.shutters)
        for (const float s : {-1.0f, 1.0f}) {
            const float width = 0.46f * std::min(o.width, 1.0f), t = o.at + s * (hw + 0.10f + 0.5f * width);
            if (std::abs(t) + 0.5f * width > w.reach + 0.02f) continue;
            b.box(w.at(t, 0.5f * (y0 + y1), 0.055f), {0.5f * width, 0.5f * o.height + 0.02f, 0.016f}, h.door * 1.15f, MeshMaterial::HouseTrim, w.along);
            for (int i = 0; i < 6; ++i) b.box(w.at(t, y0 + o.height * (static_cast<float>(i) + 0.5f) / 6.0f, 0.075f), {0.5f * width - 0.05f, 0.42f * o.height / 6.0f, 0.010f}, h.door * (i % 2 ? 0.85f : 1.0f), MeshMaterial::HouseTrim, w.along);
        }
    if (h.flowerBoxes && w.side != Side::Back && o.sill > 0.5f) {
        b.box(w.at(o.at, y0 - 0.17f, 0.17f), {hw + 0.02f, 0.10f, 0.11f}, h.trim * 2.1f, kStd, w.along);
        const int n = static_cast<int>(o.width / 0.17f);
        for (int i = 0; i < n; ++i) blossoms(b, w.at(o.at + (static_cast<float>(i) + 0.5f) * o.width / static_cast<float>(n) - hw, y0 - 0.02f, 0.17f), 0.09f, 3, 0.055f);
        for (int i = 0; i < n; ++i) ball(b, w.at(o.at + (static_cast<float>(i) + 0.3f) * o.width / static_cast<float>(n) - hw, y0 - 0.12f, 0.29f), {0.06f, 0.09f, 0.04f}, kLeaf * b.rng().range(0.7f, 1.2f), 1);
    }
    if (h.awning && w.side == Side::Front && o.storey == 0) {
        const float lip = 0.95f;
        for (int i = 0; i < 8; ++i) {
            const float a = o.at - hw - 0.15f + (o.width + 0.3f) * static_cast<float>(i) / 8.0f, z = a + (o.width + 0.3f) / 8.0f;
            const vec3 cloth = i % 2 ? vec3(0.60f, 0.54f, 0.42f) : vec3(0.30f, 0.085f, 0.055f);
            const vec3 p = w.at(a, y1 + 0.42f, 0.03f), q = w.at(z, y1 + 0.42f, 0.03f), r = w.at(z, y1 + 0.08f, lip), s = w.at(a, y1 + 0.08f, lip);
            face(b, p, q, r, s, kUp, cloth), face(b, p - kUp * 0.012f, q - kUp * 0.012f, r - kUp * 0.012f, s - kUp * 0.012f, -kUp, cloth * 0.7f);
            for (const float side : {-1.0f, 1.0f}) { const vec3 n = w.out * (side * 0.004f); const vec3 tip = 0.5f * (r + s) - kUp * 0.17f; side > 0 ? b.flatTri(s + n, tip + n, r + n, cloth, kStd) : b.flatTri(r + n, tip + n, s + n, cloth, kStd); }
        }
        for (const float s : {-1.0f, 1.0f}) rod(b, w.at(o.at + s * (hw + 0.12f), y1 - 0.25f, 0.02f), w.at(o.at + s * (hw + 0.12f), y1 + 0.08f, lip - 0.03f), 0.016f, 0.016f, kIron * 1.5f);
    }
}

// --- Roofs. A slope is a flat piece running up from the eaves to the ridge (or a point).
struct Slope {
    vec3 a, b, c, d; // eaves from left to right, ridge from right to left; c == d for a point
};
std::vector<Slope> slopesOf(const HouseType& h) {
    const float over = h.roof.overhang, top = h.eaves(), rise = h.roof.rise, hx = h.half.x, hz = h.half.y;
    std::vector<Slope> out;
    if (h.roof.shape == RoofShape::Hip) {
        // One pitch all round would leave a ridge; pyramids with unequal sides look right enough
        const float k = 1.0f + over / std::min(hx, hz), y = top - rise * (k - 1.0f), x = hx * k, z = hz * k;
        const vec3 tip{0, top + rise, 0}, p[4] = {{-x, y, z}, {x, y, z}, {x, y, -z}, {-x, y, -z}};
        for (size_t i = 0; i < 4; ++i) out.push_back({p[i], p[(i + 1) % 4], tip, tip});
        return out;
    }
    const bool alongX = h.roof.shape == RoofShape::GableX;
    const float span = alongX ? hz : hx, len = (alongX ? hx : hz) + 0.85f * over, y = top - rise * over / span, s = span + over;
    auto v = [&](float along, float height, float across) { return alongX ? vec3(along, height, across) : vec3(across, height, -along); };
    out.push_back({v(-len, y, s), v(len, y, s), v(len, top + rise, 0), v(-len, top + rise, 0)});
    out.push_back({v(len, y, -s), v(-len, y, -s), v(-len, top + rise, 0), v(len, top + rise, 0)});
    return out;
}

void roof(Painter& b, const HouseType& h, bool detailed) {
    const vec3 color = h.roof.color;
    const bool turf = h.roof.cover == RoofCover::Turf, thatch = turf || h.roof.cover == RoofCover::Thatch; // both thick and soft
    const float thick = thatch ? 0.26f : 0.10f;
    for (const Slope& s : slopesOf(h)) {
        const vec3 n = glm::normalize(glm::cross(s.b - s.a, s.d - s.a)), along = glm::normalize(s.b - s.a), up = glm::normalize(glm::cross(n, along));
        const float height = glm::dot(s.d - s.a, up);
        auto edge = [&](float v, bool right) { return right ? glm::mix(s.b, s.c, v) : glm::mix(s.a, s.d, v); };
        // Boards underneath, seen from the rooms
        face(b, s.a, s.b, s.c, s.d, -n, h.lining.g / h.lining.r < 0.67f ? h.lining * 0.80f : vec3(0.36f, 0.216f, 0.126f));
        const float course = thatch ? 0.62f : h.roof.cover == RoofCover::Shingles ? 0.30f : 0.27f;
        const int rows = std::max(static_cast<int>(height / course), 1);
        for (int i = 0; i < rows; ++i) {
            const float v0 = static_cast<float>(i) / static_cast<float>(rows), v1 = static_cast<float>(i + 1) / static_cast<float>(rows);
            const vec3 l0 = edge(v0, false), r0 = edge(v0, true), l1 = edge(v1, false), r1 = edge(v1, true);
            const float width = glm::length(r0 - l0);
            const float tile = !detailed ? width : thatch ? 0.085f : h.roof.cover == RoofCover::Shingles ? 0.24f : h.roof.cover == RoofCover::Slate ? 0.30f : 0.22f;
            const int n0 = std::max(static_cast<int>(width / tile + 0.5f), 1);
            for (int k = -1; k < n0; ++k) {
                const float shift = !detailed || thatch ? 0.0f : 0.5f * static_cast<float>(i % 2);
                const float u0 = std::clamp((static_cast<float>(k) + shift) / static_cast<float>(n0), 0.0f, 1.0f), u1 = std::clamp((static_cast<float>(k + 1) + shift) / static_cast<float>(n0), 0.0f, 1.0f);
                if (u1 - u0 < 1e-3f) continue;
                const float lift = thick + (turf && i > 0 ? 0.0f : detailed ? (thatch ? b.rng().range(0.055f, 0.085f) : b.rng().range(0.03f, 0.055f)) : 0.05f), gap = detailed && !thatch ? 0.006f : 0.0f;
                const float droop = !detailed || (turf && i > 0) ? (turf ? 0.0f : 0.05f) : b.rng().range(0.0f, thatch ? 0.10f : 0.03f);
                vec3 tint = jitterColor(b.rng(), color, detailed ? (thatch ? 0.10f : 0.17f) : 0.0f) * (i % 2 ? 0.96f : 1.03f);
                if (detailed && !thatch && b.rng().chance(0.05f)) tint = glm::mix(tint, vec3(0.13f, 0.17f, 0.07f), 0.5f); // moss
                const vec3 p = glm::mix(l0, r0, u0) + along * gap - up * droop + n * lift, q = glm::mix(l0, r0, u1) - along * gap - up * droop + n * lift;
                const vec3 r = glm::mix(l1, r1, u1) - along * gap + n * (thick * 0.96f), t = glm::mix(l1, r1, u0) + along * gap + n * (thick * 0.96f);
                b.flatQuad(p, q, r, t, tint, kStd);
                if (turf && i > 0) continue;
                const vec3 drop = n * (i == 0 ? lift : 0.075f);
                b.flatQuad(p - drop, q - drop, q, p, tint * 0.62f, kStd); // butt end
                if (i == 0) face(b, p - drop, q - drop, glm::mix(l0, r0, u1), glm::mix(l0, r0, u0), -n, tint * 0.5f);
            }
        }
        if (turf && detailed) // it is a meadow up there
            for (int i = 0; i < 900; ++i) {
                const float v = b.rng().range(0.0f, 0.97f), u = b.rng().range(0.01f, 0.99f);
                const vec3 p = glm::mix(edge(v, false), edge(v, true), u) + n * (thick + 0.02f);
                const vec3 lean = glm::normalize(kUp + along * b.rng().range(-0.4f, 0.4f) + n * b.rng().range(0.0f, 0.5f)), side = along * b.rng().range(0.018f, 0.032f);
                const float tall = b.rng().range(0.12f, 0.30f);
                b.flatTri(p - side, p + side, p + lean * tall, color * b.rng().range(0.8f, 1.35f), MeshMaterial::Foliage, n * 12.0f); // takes the light of the roof
                if (i % 11 == 0) ball(b, p + kUp * 0.17f, vec3(0.034f), i % 3 == 0 ? vec3(0.55f, 0.36f, 0.08f) : i % 3 == 1 ? vec3(0.62f, 0.56f, 0.45f) : vec3(0.42f, 0.16f, 0.15f), 0);
            }
        if (h.roof.shape != RoofShape::Hip) // barge boards close the ends
            for (const bool right : {false, true}) {
                const vec3 lo = edge(0.0f, right), hi = edge(1.0f, right), side = right ? along : -along;
                const vec3 dir = glm::normalize(hi - lo);
                b.box(0.5f * (lo + hi) + n * (0.5f * thick) + side * 0.012f, {0.5f * glm::length(hi - lo), 0.5f * thick + 0.035f, 0.022f}, thatch ? color * 0.7f : h.trim * 1.4f, kStd, dir, n);
            }
        else if (detailed) { // hips
            const vec3 lo = s.b + n * thick, hi = s.c + n * thick;
            std::vector<vec3> line;
            for (int i = 0; i <= 6; ++i) line.push_back(glm::mix(lo - up * 0.08f, hi, static_cast<float>(i) / 6.0f) + kUp * 0.05f);
            b.tube(line, std::vector<float>(7, thatch ? 0.12f : 0.07f), 7, [&](int i, int) { return color * (i % 2 ? 0.78f : 0.9f); }, kStd);
        }
    }
    const float ridge = h.eaves() + h.roof.rise + thick;
    if (h.roof.shape == RoofShape::Hip) {
        if (h.cupola) return;
        lathe(b, {0, ridge - 0.12f, 0}, {{0.34f, 0.0f}, {0.24f, 0.18f}, {0.10f, 0.36f}, {0.12f, 0.46f}, {0.02f, 0.62f}}, color * 0.85f, 10);
        return;
    }
    const bool alongX = h.roof.shape == RoofShape::GableX;
    const float len = (alongX ? h.half.x : h.half.y) + 0.85f * h.roof.overhang;
    const vec3 axis = alongX ? vec3(1, 0, 0) : vec3(0, 0, 1);
    const int n = detailed ? static_cast<int>(2.0f * len / (thatch ? 0.5f : 0.34f)) : 1;
    for (int i = 0; i < n; ++i) {
        const float t = -len + 2.0f * len * (static_cast<float>(i) + 0.5f) / static_cast<float>(n);
        b.tube({axis * (t - len / static_cast<float>(n)) + kUp * (ridge - 0.02f), axis * (t + len / static_cast<float>(n)) + kUp * ridge}, {thatch ? 0.20f : 0.11f, thatch ? 0.18f : 0.10f}, 8, [&](int, int) { return color * (i % 2 ? 0.74f : 0.86f); }, kStd);
    }
}

void signBoard(Painter& b, const HouseType& h) { // hangs from a bracket over the door
    if (h.sign == HouseSign::None) return;
    const HouseOpening& door = h.mainDoor();
    const float x = door.at + h.hinge() * (0.5f * door.width + (h.sign == HouseSign::Pole ? 1.05f : 0.40f)), y = h.floor + 2.42f, z = h.half.y + h.porch;
    rod(b, {x, y, z}, {x, y, z + 0.95f}, 0.022f, 0.018f, kIron * 1.6f);
    rod(b, {x, y - 0.35f, z}, {x, y, z + 0.55f}, 0.014f, 0.014f, kIron * 1.6f);
    if (h.sign == HouseSign::Pole) { // a barber's: striped, on the bracket
        const vec3 top{x, y - 0.08f, z + 0.55f};
        for (const float end : {0.0f, -0.62f}) lathe(b, top + vec3(0, end - 0.02f, 0), {{0.050f, 0.0f}, {0.078f, 0.015f}, {0.078f, 0.045f}, {0.050f, 0.06f}}, vec3(0.50f, 0.34f, 0.12f), 14);
        ball(b, top + vec3(0, 0.055f, 0), vec3(0.040f), {0.50f, 0.34f, 0.12f}, 2);
        ball(b, top + vec3(0, -0.655f, 0), vec3(0.040f), {0.50f, 0.34f, 0.12f}, 2);
        rod(b, top + vec3(0, -0.60f, 0), top, 0.055f, 0.055f, vec3(0.62f, 0.57f, 0.47f), 16);
        for (int stripe = 0; stripe < 2; ++stripe) {
            std::vector<vec3> spine;
            for (int i = 0; i <= 40; ++i) {
                const float t = static_cast<float>(i) / 40.0f, a = kPi * (3.0f * t + static_cast<float>(stripe));
                spine.push_back(top + vec3(0.050f * std::cos(a), -0.58f + 0.56f * t, 0.050f * std::sin(a)));
            }
            b.tube(spine, std::vector<float>(spine.size(), 0.021f), 8, [&](int, int) { return stripe ? vec3(0.07f, 0.13f, 0.17f) : vec3(0.36f, 0.07f, 0.045f); }, kStd);
        }
        return;
    }
    for (const float s : {0.25f, 0.80f}) rod(b, {x, y, z + s}, {x, y - 0.10f, z + s}, 0.007f, 0.007f, kIron * 1.6f, 4);
    const vec3 c{x, y - 0.36f, z + 0.525f};
    b.box(c, {0.022f, 0.26f, 0.34f}, vec3(0.38f, 0.228f, 0.130f), kStd);
    for (const float s : {-1.0f, 1.0f}) {
        const float d = s * 0.026f;
        b.box(c + vec3(d, 0, 0), {0.006f, 0.215f, 0.295f}, {0.085f, 0.12f, 0.12f}, kStd);
        const vec3 p = c + vec3(s * 0.034f, 0, 0), gold{0.62f, 0.44f, 0.15f};
        switch (h.sign) {
        case HouseSign::Mug:
            b.box(p + vec3(0, -0.03f, 0.02f), {0.012f, 0.12f, 0.09f}, gold, kStd);
            ring(b, p + vec3(0, -0.03f, -0.10f), {1, 0, 0}, 0.055f, 0.014f, gold, 14);
            for (int i = 0; i < 4; ++i) ball(b, p + vec3(0, 0.105f, -0.055f + 0.05f * static_cast<float>(i)), {0.014f, 0.036f, 0.036f}, kWhite, 1);
            break;
        case HouseSign::Bread:
            ball(b, p, {0.022f, 0.085f, 0.19f}, {0.56f, 0.32f, 0.12f});
            for (const float k : {-0.09f, 0.0f, 0.09f}) b.box(p + vec3(s * 0.018f, 0.012f, k), {0.006f, 0.055f, 0.012f}, kCream, kStd, {1, 0, 0}, {0, 1, 0.5f});
            break;
        case HouseSign::Anchor:
            b.box(p, {0.012f, 0.13f, 0.014f}, gold, kStd);
            b.box(p + vec3(0, 0.08f, 0), {0.012f, 0.012f, 0.07f}, gold, kStd);
            ring(b, p + vec3(0, 0.155f, 0), {1, 0, 0}, 0.026f, 0.009f, gold, 10);
            for (int i = 0; i < 9; ++i) { const float a = kPi * (1.08f + 0.84f * static_cast<float>(i) / 8.0f); ball(b, p + vec3(0, 0.02f + std::sin(a) * 0.14f, std::cos(a) * 0.14f), {0.012f, 0.020f, 0.024f}, gold, 0); }
            break;
        case HouseSign::Fish:
            ball(b, p + vec3(0, 0, 0.02f), {0.020f, 0.075f, 0.15f}, gold);
            b.cone(p + vec3(0, 0, -0.20f), p + vec3(0, 0, -0.08f), 0.075f, 4, gold, kStd, true);
            ball(b, p + vec3(s * 0.014f, 0.02f, 0.11f), vec3(0.014f), kDark, 0);
            break;
        case HouseSign::Book:
            for (const float k : {-1.0f, 1.0f}) {
                b.box(p + vec3(0, 0, k * 0.075f), {0.012f, 0.10f, 0.070f}, kCream, kStd, {1, 0, 0}, {0, 1, k * 0.12f});
                for (const float up : {-0.05f, 0.0f, 0.05f}) b.box(p + vec3(s * 0.012f, up, k * 0.075f), {0.003f, 0.006f, 0.048f}, kDark, kStd);
            }
            b.box(p, {0.014f, 0.11f, 0.010f}, gold, kStd);
            break;
        case HouseSign::Horseshoe:
            for (int i = 0; i < 13; ++i) { const float a = kPi * (-0.25f + 1.5f * static_cast<float>(i) / 12.0f); ball(b, p + vec3(0, 0.01f + std::sin(a) * 0.12f, std::cos(a) * 0.10f), {0.012f, 0.026f, 0.026f}, gold, 0); }
            break;
        case HouseSign::Wheat:
            for (const float k : {-0.5f, 0.0f, 0.5f}) {
                rod(b, p + vec3(0, -0.15f, 0), p + vec3(0, 0.05f, k * 0.20f), 0.007f, 0.006f, gold, 5);
                for (int i = 0; i < 4; ++i) for (const float e : {-0.018f, 0.018f}) ball(b, p + vec3(0, 0.05f + 0.030f * static_cast<float>(i), k * (0.20f + 0.05f * static_cast<float>(i)) + e), {0.010f, 0.022f, 0.012f}, gold, 0);
            }
            break;
        case HouseSign::Spool:
            for (const float up : {-0.12f, 0.12f}) b.box(p + vec3(0, up, 0), {0.012f, 0.022f, 0.10f}, gold, kStd);
            for (int i = 0; i < 6; ++i) b.box(p + vec3(0, -0.08f + 0.032f * static_cast<float>(i), 0), {0.012f, 0.014f, 0.068f}, vec3(0.42f, 0.13f, 0.09f) * (i % 2 ? 0.8f : 1.05f), kStd);
            break;
        case HouseSign::Pole:
        case HouseSign::None: break;
        }
    }
}

void ivy(Painter& b, const Wall& w, float from, float top) { // climbing up a corner
    for (int i = 0; i < 420; ++i) {
        const float y = top * std::pow(b.rng().uniform(), 0.8f), spread = 0.75f * (1.0f - 0.6f * y / top) + 0.15f;
        const vec3 leaf = kLeaf * b.rng().range(0.45f, 1.05f);
        const vec3 p = w.at(from + b.rng().range(-spread, spread * 0.35f), y, b.rng().range(0.05f, 0.13f));
        const float size = b.rng().range(0.055f, 0.105f), lean = b.rng().range(-0.6f, 0.6f);
        const vec3 down = glm::normalize(-kUp + w.along * lean + w.out * 0.5f), side = glm::normalize(glm::cross(down, w.out)); // pointed leaves, hanging
        const vec3 mid = p + down * (0.35f * size) + w.out * 0.02f;
        for (const float k : {-1.0f, 1.0f}) face(b, p - down * (0.5f * size), mid, p + down * size, p + side * (k * 0.75f * size), w.out, leaf * (k > 0.0f ? 1.0f : 0.8f), MeshMaterial::Foliage);
    }
}

void veranda(Painter& b, const HouseType& h, bool detailed) {
    const float z0 = h.half.y, z1 = h.half.y + h.porch, hx = h.half.x;
    const vec3 deck{0.40f, 0.246f, 0.142f};
    const HouseOpening& door = h.mainDoor();
    for (int i = 0; i < static_cast<int>(h.porch / 0.2f); ++i) b.box({0, h.floor - 0.03f, z0 + 0.1f + 0.2f * static_cast<float>(i)}, {hx, 0.03f, 0.094f}, jitterColor(b.rng(), deck, 0.12f), kStd);
    b.box({0, h.floor - 0.15f, z1 - 0.05f}, {hx, 0.09f, 0.05f}, h.trim * 1.5f, kStd);
    const float gap = 0.5f * door.width + 0.2f, high = h.storeys > 1 ? h.level(1) - 0.25f : h.eaves() - 0.55f, pitch = 0.32f;
    std::vector<float> posts{-hx + 0.07f, door.at - gap, door.at + gap, hx - 0.07f};
    for (const float x : posts) b.box({x, 0.5f * (h.floor + high), z1 - 0.07f}, {0.065f, 0.5f * (high - h.floor), 0.065f}, h.trim * 1.6f, kStd);
    b.box({0, high + 0.05f, z1 - 0.07f}, {hx + 0.1f, 0.07f, 0.07f}, h.trim * 1.6f, kStd);
    auto rail = [&](vec3 from, vec3 to) {
        const vec3 d = to - from;
        for (const float y : {0.90f, 0.14f}) rod(b, from + kUp * y, to + kUp * y, y > 0.5f ? 0.040f : 0.026f, y > 0.5f ? 0.040f : 0.026f, h.trim * 2.0f);
        const int n = std::max(static_cast<int>(glm::length(d) / 0.19f), 1);
        for (int i = 1; i < n && detailed; ++i) rod(b, from + d * (static_cast<float>(i) / static_cast<float>(n)) + kUp * 0.14f, from + d * (static_cast<float>(i) / static_cast<float>(n)) + kUp * 0.90f, 0.018f, 0.018f, h.trim * 2.3f, 5);
    };
    const float f = h.floor;
    rail({posts[0], f, z1 - 0.07f}, {posts[1], f, z1 - 0.07f});
    rail({posts[2], f, z1 - 0.07f}, {posts[3], f, z1 - 0.07f});
    for (const float s : {-1.0f, 1.0f}) rail({s * (hx - 0.07f), f, z0}, {s * (hx - 0.07f), f, z1 - 0.07f});
    // Its own low roof, under the eaves of the big one
    const vec3 a{-hx - 0.25f, high + 0.12f - 0.35f * pitch, z1 + 0.35f}, q{hx + 0.25f, a.y, a.z}, r{q.x, high + 0.12f + pitch * h.porch, z0}, t{a.x, r.y, r.z};
    const int n = detailed ? 26 : 1;
    for (int row = 0; row < 3; ++row)
        for (int i = 0; i < n; ++i) {
            const float u0 = static_cast<float>(i) / static_cast<float>(n), u1 = static_cast<float>(i + 1) / static_cast<float>(n), v0 = static_cast<float>(row) / 3.0f, v1 = static_cast<float>(row + 1) / 3.0f;
            auto at = [&](float u, float v, float lift) { return glm::mix(glm::mix(a, q, u), glm::mix(t, r, u), v) + kUp * lift; };
            const float droop = detailed ? b.rng().range(0.0f, 0.05f) : 0.02f;
            const vec3 tint = jitterColor(b.rng(), h.roof.color, 0.10f);
            b.flatQuad(at(u0, v0 - droop, 0.16f), at(u1, v0 - droop, 0.16f), at(u1, v1, 0.11f), at(u0, v1, 0.11f), tint, kStd);
            b.flatQuad(at(u0, v0 - droop, row ? 0.10f : 0.0f), at(u1, v0 - droop, row ? 0.10f : 0.0f), at(u1, v0 - droop, 0.16f), at(u0, v0 - droop, 0.16f), tint * 0.6f, kStd);
        }
    face(b, a, q, r, t, -kUp, vec3(0.30f, 0.18f, 0.105f));
    if (!detailed) return;
    for (const float x : {posts[0], posts[3]}) { planter(b, {x * 0.93f, f, z0 + 0.32f}, 0.17f, b.c.coral); blossoms(b, {x * 0.93f, f + 0.33f, z0 + 0.32f}, 0.19f, 9, 0.055f); }
    const float side = door.at > 0.0f ? -1.0f : 1.0f; // a bench to watch the sea from
    const vec3 seat{side * 0.62f * hx, f, z0 + 0.30f};
    b.box(seat + kUp * 0.44f, {0.62f, 0.028f, 0.20f}, vec3(0.42f, 0.256f, 0.148f), kStd);
    b.box(seat + vec3(0, 0.74f, -0.20f), {0.62f, 0.14f, 0.020f}, vec3(0.42f, 0.256f, 0.148f), kStd);
    for (const float x : {-0.52f, 0.52f}) b.box(seat + vec3(x, 0.40f, -0.01f), {0.03f, 0.40f, 0.19f}, h.trim * 1.6f, kStd);
    cushion(b, seat + vec3(-0.30f, 0.60f, -0.08f), {0.17f, 0.15f, 0.07f}, b.c.coral, 3.0f, 2);
}

// --- Ornaments
void weathervane(Painter& b, vec3 at) {
    rod(b, at, at + kUp * 0.95f, 0.020f, 0.012f, kIron * 1.7f, 6);
    for (const vec3 d : {vec3(1, 0, 0), vec3(0, 0, 1)}) rod(b, at + kUp * 0.42f - d * 0.24f, at + kUp * 0.42f + d * 0.24f, 0.008f, 0.008f, kIron * 1.7f, 4);
    const vec3 way = glm::normalize(vec3(0.8f, 0, 0.6f)), p = at + kUp * 0.72f, gold{0.45f, 0.31f, 0.11f};
    rod(b, p - way * 0.38f, p + way * 0.38f, 0.010f, 0.010f, gold, 5);
    b.cone(p + way * 0.36f, p + way * 0.52f, 0.055f, 5, gold, kStd, true);
    ball(b, p + kUp * 0.13f, vec3(0.17f, 0.07f, 0.15f) * 0.8f + vec3(0, 0.02f, 0), gold); // a whale, more or less
    for (const float s : {-1.0f, 1.0f}) b.flatTri(p - way * 0.14f + kUp * 0.14f, p - way * 0.30f + kUp * (0.14f + 0.12f * s), p - way * 0.24f + kUp * 0.14f, gold, kStd), b.flatTri(p - way * 0.24f + kUp * 0.14f, p - way * 0.30f + kUp * (0.14f + 0.12f * s), p - way * 0.14f + kUp * 0.14f, gold, kStd);
}

void lampPane(Painter& b, vec3 c, vec3 half, vec3 frame) { // a lit window that nobody can look through
    b.box(c, half, {0.95f, 0.52f, 0.20f}, MeshMaterial::Lamp);
    b.box(c, {0.016f, half.y, half.z + 0.012f}, frame, kStd), b.box(c, {half.x, 0.016f, half.z + 0.012f}, frame, kStd);
}

void dormer(Painter& b, const HouseType& h, float x, bool detailed) {
    const float hz = h.half.y, thick = h.roof.cover == RoofCover::Thatch || h.roof.cover == RoofCover::Turf ? 0.26f : 0.10f, rise = h.roof.rise;
    auto slopeY = [&](float z) { return h.eaves() + rise * (1.0f - z / hz) + thick; };
    auto slopeZ = [&](float y) { return hz * (1.0f - (y - thick - h.eaves()) / rise); };
    const float hw = 0.56f, zf = 0.80f * hz, y0 = slopeY(zf) - 0.05f, y1 = y0 + 0.92f, yr = y1 + 0.52f, zb = slopeZ(y1), zr = slopeZ(yr);
    const vec3 wall = h.finish == WallFinish::Stone ? vec3(0.60f, 0.54f, 0.42f) : h.wall, frame{0.50f, 0.45f, 0.35f};
    const vec3 out{0, 0, 1};
    face(b, {x - hw, y0, zf}, {x + hw, y0, zf}, {x + hw, y1, zf}, {x - hw, y1, zf}, out, wall, MeshMaterial::HouseWall);
    b.flatTri({x - hw, y1, zf}, {x + hw, y1, zf}, {x, yr, zf}, wall, MeshMaterial::HouseWall);
    for (const float s : {-1.0f, 1.0f}) {
        const vec3 p{x + s * hw, y0, zf}, q{x + s * hw, y1, zf}, r{x + s * hw, y1, zb};
        s > 0 ? b.flatTri(p, r, q, wall, MeshMaterial::HouseWall) : b.flatTri(p, q, r, wall, MeshMaterial::HouseWall);
        // Its roof: two slopes running back into the big one
        const float over = 0.20f, lip = zf + 0.24f, drop = over * (yr - y1) / hw, t = 0.12f;
        const vec3 a{x + s * (hw + over), y1 - drop, lip}, d{x, yr, lip}, c{x, yr, zr}, e{x + s * (hw + over), y1 - drop, slopeZ(y1 - drop)}, up{0, t, 0};
        const int rows = detailed ? 4 : 1;
        for (int i = 0; i < rows; ++i) {
            const float v0 = static_cast<float>(i) / static_cast<float>(rows), v1 = static_cast<float>(i + 1) / static_cast<float>(rows);
            face(b, glm::mix(a, d, v0) + up * 1.25f, glm::mix(e, c, v0) + up * 1.25f, glm::mix(e, c, v1) + up, glm::mix(a, d, v1) + up, kUp, jitterColor(b.rng(), h.roof.color, 0.08f) * (i % 2 ? 0.95f : 1.04f));
        }
        face(b, a, d, c, e, -kUp, h.trim);
        face(b, a, d, d + up, a + up * 1.25f, out, h.roof.color * 0.65f);
        face(b, a, e, e + up, a + up * 1.25f, {s, 0, 0}, h.roof.color * 0.6f);
        b.box({x + s * (hw + 0.02f), 0.5f * (y0 + y1), zf + 0.01f}, {0.05f, 0.5f * (y1 - y0), 0.03f}, h.trim * 1.4f, kStd);
    }
    lampPane(b, {x, y0 + 0.52f, zf + 0.012f}, {0.34f, 0.34f, 0.012f}, frame);
    b.box({x, y0 + 0.14f, zf + 0.05f}, {0.44f, 0.03f, 0.07f}, frame, kStd), b.box({x, y0 + 0.89f, zf + 0.02f}, {0.42f, 0.035f, 0.03f}, frame, kStd);
    for (const float s : {-1.0f, 1.0f}) b.box({x + s * 0.37f, y0 + 0.52f, zf + 0.02f}, {0.032f, 0.37f, 0.03f}, frame, kStd);
}

void cupola(Painter& b, const HouseType& h, bool detailed) { // a little room of glass, to look out for ships
    constexpr float r = 0.62f;
    const float y0 = h.eaves() + h.roof.rise * (1.0f - r / h.half.y) + 0.06f, y1 = h.eaves() + h.roof.rise + 0.95f;
    b.box({0, h.eaves() + h.roof.rise + 0.02f, 0}, {r + 0.10f, 0.05f, r + 0.10f}, h.trim, kStd);
    for (const float x : {-1.0f, 1.0f}) for (const float z : {-1.0f, 1.0f}) b.box({x * r, 0.5f * (y0 + y1), z * r}, {0.06f, 0.5f * (y1 - y0), 0.06f}, h.trim, kStd);
    for (const vec3 d : {vec3(0, 0, 1), vec3(0, 0, -1), vec3(1, 0, 0), vec3(-1, 0, 0)}) {
        const vec3 side = glm::cross(kUp, d);
        b.box(d * r + kUp * (0.5f * (y0 + h.eaves() + h.roof.rise + 0.28f)), {r, 0.5f * (h.eaves() + h.roof.rise + 0.28f - y0), 0.03f}, h.wall, MeshMaterial::HouseWall, side);
        b.box(d * r + kUp * (y1 - 0.34f), {r - 0.05f, 0.30f, 0.012f}, {0.95f, 0.52f, 0.20f}, MeshMaterial::Lamp, side);
        for (const float t : {-0.2f, 0.2f}) b.box(d * r + side * t + kUp * (y1 - 0.34f), {0.016f, 0.32f, 0.026f}, h.trim, kStd, side);
        const vec3 a = d * (r + 0.24f) - side * (r + 0.24f) + kUp * y1, q = d * (r + 0.24f) + side * (r + 0.24f) + kUp * y1;
        face(b, a, q, kUp * (y1 + 0.75f), kUp * (y1 + 0.75f), d + kUp, h.roof.color);
        face(b, a, q, q + kUp * 0.02f - d * r, a + kUp * 0.02f - d * r, -kUp, h.trim);
    }
    if (detailed) weathervane(b, {0, y1 + 0.68f, 0});
}

void balcony(Painter& b, const HouseType& h, bool detailed) {
    const float y = h.level(1), z0 = h.half.y, z1 = z0 + h.balcony, hx = std::min(h.half.x - 0.1f, 2.0f);
    const vec3 deck{0.40f, 0.246f, 0.142f};
    const int boards = static_cast<int>(h.balcony / 0.19f);
    for (int i = 0; i < boards; ++i) b.box({0, y - 0.03f, z0 + 0.10f + 0.19f * static_cast<float>(i)}, {hx, 0.028f, 0.088f}, jitterColor(b.rng(), deck, 0.12f), kStd);
    b.box({0, y - 0.13f, z1 - 0.04f}, {hx, 0.07f, 0.045f}, h.trim * 1.6f, kStd);
    for (const float x : {-hx + 0.08f, hx - 0.08f}) {
        b.box({x, y - 0.13f, 0.5f * (z0 + z1)}, {0.05f, 0.07f, 0.5f * h.balcony}, h.trim * 1.6f, kStd);
        rod(b, {x, y - 0.95f, z0}, {x, y - 0.16f, z1 - 0.15f}, 0.055f, 0.050f, h.trim * 1.6f, 6);
        b.box({x, y + 0.48f, z1 - 0.06f}, {0.05f, 0.50f, 0.05f}, h.trim * 1.8f, kStd);
        rod(b, {x, y + 0.92f, z0}, {x, y + 0.92f, z1 - 0.06f}, 0.035f, 0.035f, h.trim * 2.0f, 6);
    }
    rod(b, {-hx, y + 0.92f, z1 - 0.06f}, {hx, y + 0.92f, z1 - 0.06f}, 0.038f, 0.038f, h.trim * 2.0f, 6);
    if (!detailed) return;
    for (float x = -hx + 0.25f; x < hx - 0.1f; x += 0.17f) rod(b, {x, y, z1 - 0.06f}, {x, y + 0.92f, z1 - 0.06f}, 0.016f, 0.016f, h.trim * 2.3f, 5);
    for (const float x : {-hx + 0.08f, hx - 0.08f}) for (float z = z0 + 0.15f; z < z1 - 0.1f; z += 0.17f) rod(b, {x, y, z}, {x, y + 0.92f, z}, 0.016f, 0.016f, h.trim * 2.3f, 5);
    for (const float x : {-hx + 0.34f, hx - 0.34f}) { planter(b, {x, y, z1 - 0.30f}, 0.15f, b.c.coral); blossoms(b, {x, y + 0.30f, z1 - 0.30f}, 0.18f, 9, 0.055f); }
}

void millSails(Painter& b, const HouseType& h) {
    const float hub = h.eaves() - 0.05f, z = h.half.y + 0.62f;
    const vec3 oak{0.30f, 0.185f, 0.108f}, cloth{0.62f, 0.55f, 0.42f};
    rod(b, {0, hub, h.half.y - 0.1f}, {0, hub, z + 0.14f}, 0.13f, 0.11f, oak, 10);
    auto turning = [&](vec3 c, vec3 half, vec3 color, vec3 ax, vec3 ay) {
        const uint32_t first = b.vertexCount();
        b.box(c, half, color, MeshMaterial::Turning, ax, ay);
        b.setSway(first, hub);
    };
    turning({0, hub, z + 0.05f}, {0.20f, 0.20f, 0.10f}, oak * 0.8f, {1, 0, 0}, kUp);
    for (int i = 0; i < 4; ++i) {
        const float a = 0.5f * kPi * static_cast<float>(i);
        const vec3 u{std::cos(a), std::sin(a), 0}, v{-u.y, u.x, 0}, tilt = glm::normalize(v + vec3(0, 0, 0.22f)), c{0, hub, z};
        auto at = [&](float along, float across) { return c + u * along + tilt * across; };
        turning(at(0.5f * h.sails, 0), {0.5f * h.sails, 0.055f, 0.045f}, oak, u, v);
        turning(at(0.58f * h.sails, 0.34f), {0.40f * h.sails, 0.27f, 0.008f}, cloth * (i % 2 ? 0.93f : 1.0f), u, tilt);
        turning(at(0.58f * h.sails, 0.63f), {0.40f * h.sails, 0.022f, 0.020f}, oak * 1.2f, u, tilt);
        for (int k = 0; k < 7; ++k) turning(at(h.sails * (0.18f + 0.80f * static_cast<float>(k) / 6.0f), 0.30f), {0.018f, 0.34f, 0.022f}, oak * 1.2f, u, tilt);
    }
}

void hoist(Painter& b, const HouseType& h) { // a beam in the gable with a block and tackle
    const float y = h.eaves() + 0.62f * h.roof.rise, z = h.half.y, end = z + h.roof.overhang + 0.75f;
    b.box({0, y, 0.5f * (z + end)}, {0.07f, 0.08f, 0.5f * (end - z)}, h.trim * 1.6f, kStd);
    rod(b, {0, y - 0.65f, z}, {0, y - 0.06f, z + 0.6f}, 0.045f, 0.045f, h.trim * 1.6f, 6);
    ball(b, {0, y - 0.20f, end - 0.12f}, {0.05f, 0.11f, 0.08f}, kIron * 2.2f, 1);
    for (const float x : {-0.035f, 0.035f}) rod(b, {x, y - 0.22f, end - 0.12f}, {x, h.level(1) + 0.75f, end - 0.12f}, 0.011f, 0.011f, kRope, 4);
    ball(b, {0, h.level(1) + 0.45f, end - 0.12f}, {0.30f, 0.34f, 0.30f}, vec3(0.42f, 0.30f, 0.17f)); // a bundle on its way up
    for (const float t : {-0.1f, 0.1f}) ring(b, {0, h.level(1) + 0.45f + t, end - 0.12f}, kUp, 0.295f, 0.014f, kRope);
}

} // namespace

void meshHouse(MeshBuilder& builder, PropKind kind, int lod) {
    const HouseType& h = *houseType(kind);
    Painter b(builder, paintOf(h.paint));
    const uint32_t first = b.indexCount();
    const bool detailed = lod == 0;
    const vec3 stone = h.finish == WallFinish::Stone ? h.wall * 0.9f : vec3(0.30f, 0.275f, 0.24f);
    const auto walls = wallsOf(h);
    const HouseOpening& door = h.mainDoor();
    const float edge = h.half.y + h.porch;

    if (h.floor > 0.9f) { // on stilts
        for (const float x : {-1.0f, 0.0f, 1.0f})
            for (const float z : {-1.0f, 0.0f, 1.0f}) {
                const float zz = z > 0.5f ? edge - 0.12f : z * (h.half.y - 0.15f);
                rod(b, {x * (h.half.x - 0.15f), -1.4f, zz}, {x * (h.half.x - 0.15f), h.floor - 0.1f, zz}, 0.13f, 0.11f, h.trim * 1.4f, 8);
            }
        b.box({0, h.floor - 0.18f, 0}, {h.half.x + 0.03f, 0.10f, h.half.y + 0.03f}, h.trim * 1.4f, kStd);
        for (const float s : {-1.0f, 1.0f}) b.box({s * 0.5f * h.half.x, 0.35f, -h.half.y + 0.15f}, {0.5f * h.half.x, 0.045f, 0.045f}, h.trim * 1.3f, kStd, {1, s * 0.3f, 0});
    } else {
        if (detailed) masonryBlock(b, {0, 0.5f * (h.floor - 1.4f) - 0.02f, 0}, {h.half.x + 0.04f, 0.5f * (h.floor + 1.4f) - 0.02f, h.half.y + 0.04f}, stone, 0.23f);
        else b.box({0, 0.5f * (h.floor - 1.4f) - 0.02f, 0}, {h.half.x + 0.07f, 0.5f * (h.floor + 1.4f) - 0.02f, h.half.y + 0.07f}, stone, kStd);
    }
    for (int i = 1; h.floor - 0.24f * static_cast<float>(i) > -0.75f; ++i) { // steps
        const float y = h.floor - 0.24f * static_cast<float>(i);
        const vec3 c{door.at, y - (h.floor > 0.9f ? 0.04f : 0.4f), edge + 0.32f * (static_cast<float>(i) - 0.5f)};
        b.box(c, {0.5f * door.width + 0.18f, h.floor > 0.9f ? 0.04f : 0.4f, 0.17f}, jitterColor(b.rng(), h.floor > 0.9f ? vec3(0.38f, 0.232f, 0.134f) : stone * 1.15f, 0.08f), kStd);
    }
    for (const Wall& w : walls) outerWall(b, h, w, detailed);
    for (const HouseOpening& o : h.openings) if (lod < 2) openingTrim(b, h, walls[static_cast<size_t>(o.side)], o, detailed);
    roof(b, h, detailed);
    for (const Chimney& c : houseChimneys(h)) {
        const vec3 mid{c.top.x, 0.5f * (c.from + c.top.y), c.top.z}, half{c.half.x, 0.5f * (c.top.y - c.from), c.half.y};
        if (c.pipe) {
            rod(b, {c.top.x, c.from, c.top.z}, c.top, 0.085f, 0.085f, kIron * 2.2f, 10);
            b.cone(c.top + kUp * 0.10f, c.top + kUp * 0.27f, 0.19f, 9, kIron * 2.0f, kStd, true);
            continue;
        }
        if (detailed) masonryBlock(b, mid, half, vec3(0.30f, 0.275f, 0.24f), 0.2f);
        else b.box(mid, half, vec3(0.29f, 0.265f, 0.23f), kStd);
        b.box(c.top, {c.half.x + 0.07f, 0.07f, c.half.y + 0.07f}, vec3(0.24f, 0.22f, 0.19f), kStd);
        for (const float s : {-0.45f, 0.45f}) lathe(b, c.top + (c.half.x > c.half.y ? vec3(s * c.half.x, 0.06f, 0) : vec3(0, 0.06f, s * c.half.y)), {{0.13f, 0.0f}, {0.11f, 0.26f}, {0.14f, 0.28f}, {0.13f, 0.33f}, {0.09f, 0.33f}}, {0.36f, 0.15f, 0.085f}, 10); // pots
    }
    if (h.porch > 0.0f) veranda(b, h, detailed);
    if (h.balcony > 0.0f) balcony(b, h, detailed);
    for (const float x : h.dormers) dormer(b, h, x, detailed);
    if (h.cupola) cupola(b, h, detailed);
    if (h.sails > 0.0f) millSails(b, h);
    if (h.hoist) hoist(b, h);
    if (h.weathervane && detailed) weathervane(b, {0, h.eaves() + h.roof.rise + 0.15f, h.roof.shape == RoofShape::GableZ ? 0.6f * h.half.y : 0.0f});
    if (detailed) {
        signBoard(b, h);
        const vec3 lamp = houseLights(h).back().position; // on a bracket by the door
        rod(b, {lamp.x, lamp.y + 0.30f, h.half.y}, {lamp.x, lamp.y + 0.30f, lamp.z + 0.05f}, 0.020f, 0.016f, kIron * 1.6f);
        rod(b, {lamp.x, lamp.y + 0.02f, h.half.y}, {lamp.x, lamp.y + 0.30f, lamp.z - 0.12f}, 0.012f, 0.012f, kIron * 1.6f);
        rod(b, {lamp.x, lamp.y + 0.16f, lamp.z}, {lamp.x, lamp.y + 0.30f, lamp.z}, 0.008f, 0.008f, kIron * 1.6f, 4);
        shipLantern(b, lamp, 0.8f);
        if (h.ivy) ivy(b, walls[0], h.half.x - 0.25f, h.eaves() * 0.92f), ivy(b, walls[2], h.half.y - 0.3f, h.eaves() * 0.8f);
        const float y = h.eaves() - (h.porch > 0.0f ? 0.62f : 0.42f), z = edge + (h.porch > 0.0f ? 0.02f : 0.12f);
        if (h.bunting) bunting(b, {-h.half.x + 0.1f, y, z}, {0, y + 0.05f, z}, 0.16f, 10, 0.19f), bunting(b, {0, y + 0.05f, z}, {h.half.x - 0.1f, y, z}, 0.16f, 10, 0.19f);
        if (!h.stairs || h.floor < 0.9f) { // a doormat
            const vec3 mat{door.at, h.floor + 0.012f, h.half.y - kWall - 0.38f};
            b.box(mat, {0.40f, 0.012f, 0.25f}, {0.30f, 0.21f, 0.10f}, kStd);
        }
    }
    b.grainWood(first);
}

void meshHouseInside(MeshBuilder& builder, PropKind inside) {
    const HouseType& h = *houseType(static_cast<PropKind>(static_cast<size_t>(inside) - 1));
    Painter b(builder, paintOf(h.paint));
    const uint32_t first = b.indexCount();
    const float hx = h.half.x - kWall, hz = h.half.y - kWall;
    const vec3 board{0.37f, 0.225f, 0.130f}, beam = vec3(0.21f, 0.125f, 0.073f);
    const bool boarded = h.lining.g / h.lining.r < 0.67f; // panelled in wood, or plastered
    const glm::vec4 hole = h.stairwell();

    // Floors: boards along X, with butt joints
    for (int s = 0; s < h.storeys; ++s) {
        const float y = h.level(s);
        const int rows = static_cast<int>(2.0f * hz / 0.19f);
        for (int i = 0; i < rows; ++i) {
            const float z0 = -hz + 2.0f * hz * static_cast<float>(i) / static_cast<float>(rows), z1 = z0 + 2.0f * hz / static_cast<float>(rows);
            auto lay = [&](float x0, float x1) {
                for (float x = x0; x < x1 - 0.01f;) {
                    float to = x + b.rng().range(1.3f, 2.4f);
                    if (x1 - to < 0.5f) to = x1;
                    b.box({0.5f * (x + to), y - 0.02f, 0.5f * (z0 + z1)}, {0.5f * (to - x) - 0.003f, 0.02f, 0.5f * (z1 - z0) - 0.004f}, jitterColor(b.rng(), board, 0.13f), kStd);
                    x = to;
                }
            };
            if (s > 0 && h.stairs && z1 > hole.y && z0 < hole.w - 0.05f) lay(-hx, hole.x), lay(hole.z, hx);
            else lay(-hx, hx);
        }
        if (s > 0) { // ceiling of the room below, on its joists
            const auto ceiling = [&](float x0, float x1, float z0, float z1) { if (x1 - x0 > 0.02f && z1 - z0 > 0.02f) b.box({0.5f * (x0 + x1), y - 0.10f, 0.5f * (z0 + z1)}, {0.5f * (x1 - x0), 0.06f, 0.5f * (z1 - z0)}, h.lining * 0.95f, kStd); };
            if (h.stairs) ceiling(-hx, hx, -hz, hole.y), ceiling(-hx, hx, hole.w, hz), ceiling(-hx, hole.x, hole.y, hole.w), ceiling(hole.z, hx, hole.y, hole.w);
            else ceiling(-hx, hx, -hz, hz);
            const float z0 = h.stairs && h.stairs->z < 0.0f ? hole.w : -hz;
            for (float x = -hx + 0.5f; x < hx; x += 0.85f) b.box({x, y - 0.20f, 0.5f * (z0 + hz)}, {0.05f, 0.055f, 0.5f * (hz - z0)}, beam, kStd);
        }
    }
    // Walls
    for (const Wall& w : wallsOf(h)) {
        WallBuilder wall(b, h, w);
        const float reach = w.side == Side::Front || w.side == Side::Back ? w.reach : w.reach - kWall;
        const Cell whole{-reach, reach, h.floor, wall.peak()};
        if (boarded) {
            wall.piece(whole, -kWall + 0.02f, -0.5f * kWall, h.lining * 0.6f);
            const int n = static_cast<int>(2.0f * reach / 0.17f);
            for (int i = 0; i < n; ++i) {
                const float e = 2.0f * reach / static_cast<float>(n), t = -reach + e * static_cast<float>(i);
                wall.piece({t + 0.003f, t + e - 0.003f, h.floor, wall.peak()}, -kWall, -kWall + 0.02f, jitterColor(b.rng(), h.lining, 0.11f));
            }
        } else {
            wall.piece(whole, -kWall, -0.5f * kWall, h.lining);
            for (int s = 0; s < h.storeys; ++s) { // panelling up to the sills
                const int n = static_cast<int>(2.0f * reach / 0.15f);
                for (int i = 0; i < n; ++i) {
                    const float e = 2.0f * reach / static_cast<float>(n), t = -reach + e * static_cast<float>(i);
                    wall.piece({t + 0.003f, t + e - 0.003f, h.level(s), h.level(s) + 0.82f}, -kWall - 0.022f, -kWall, jitterColor(b.rng(), vec3(0.33f, 0.200f, 0.116f), 0.10f));
                }
                wall.piece({-reach, reach, h.level(s) + 0.82f, h.level(s) + 0.87f}, -kWall - 0.045f, -kWall, vec3(0.38f, 0.23f, 0.133f));
            }
        }
        for (int s = 0; s < h.storeys; ++s) wall.piece({-reach, reach, h.level(s), h.level(s) + 0.09f}, -kWall - 0.035f, -kWall, beam * 1.3f); // skirting
        for (const HouseOpening& o : h.openings) {
            if (o.side != w.side || o.door) continue;
            const float y0 = h.level(o.storey) + o.sill, y1 = y0 + o.height, hw = 0.5f * o.width;
            b.box(w.at(o.at, y0 - 0.015f, -kWall - 0.04f), {hw + 0.10f, 0.018f, 0.10f}, vec3(0.40f, 0.243f, 0.141f), kStd, w.along);
            // Curtains on a rail, drawn back
            const float rail = y1 + 0.10f, d = -kWall - 0.075f;
            rod(b, w.at(o.at - hw - 0.24f, rail, d), w.at(o.at + hw + 0.24f, rail, d), 0.013f, 0.013f, b.c.gold);
            const vec3 cloth = b.c.quilts[static_cast<size_t>(o.storey + (static_cast<int>(h.outside) % 3)) % 5].first * 1.5f;
            for (const float s : {-1.0f, 1.0f}) {
                ball(b, w.at(o.at + s * (hw + 0.25f), rail, d), vec3(0.025f), b.c.gold, 1);
                constexpr int kFolds = 7;
                for (int i = 0; i < kFolds; ++i) {
                    auto at = [&](int k, float v) { // gathered by a band two thirds down
                        const float u = static_cast<float>(k) / kFolds, tie = 1.0f - 0.45f * std::exp(-40.0f * (v - 0.68f) * (v - 0.68f));
                        return w.at(o.at + s * (hw + 0.20f - 0.30f * u * tie), rail - v * (o.height + 0.16f), d + 0.022f * (k % 2 ? 1.0f : -1.0f));
                    };
                    for (int v = 0; v < 8; ++v) {
                        const float v0 = static_cast<float>(v) / 8.0f, v1 = static_cast<float>(v + 1) / 8.0f;
                        for (const float side : {1.0f, -1.0f}) face(b, at(i, v0) + w.out * (0.002f * side), at(i + 1, v0) + w.out * (0.002f * side), at(i + 1, v1) + w.out * (0.002f * side), at(i, v1) + w.out * (0.002f * side), w.out * side, cloth * (i % 2 ? 0.82f : 1.0f));
                    }
                }
            }
            if (o.at * o.at > 1.0f && o.width < 1.5f) { planter(b, w.at(o.at + 0.22f, y0 + 0.005f, -kWall - 0.03f), 0.055f, b.c.coral); blossoms(b, w.at(o.at + 0.22f, y0 + 0.13f, -kWall - 0.03f), 0.06f, 5, 0.025f); }
        }
    }
    // Open to the rafters, with a beam wherever a lamp hangs
    const float top = h.eaves();
    const bool alongX = h.roof.shape != RoofShape::GableZ;
    const float len = alongX ? hx : hz, span = alongX ? hz : hx;
    auto v = [&](float along, float y, float across) { return alongX ? vec3(along, y, across) : vec3(across, y, along); };
    if (h.roof.shape != RoofShape::Hip) {
        const int pairs = std::max(static_cast<int>(2.0f * len / 0.95f), 2);
        for (int i = 0; i <= pairs; ++i) {
            const float t = -len + 0.06f + (2.0f * len - 0.12f) * static_cast<float>(i) / static_cast<float>(pairs);
            for (const float s : {-1.0f, 1.0f}) rod(b, v(t, top - 0.02f, s * span), v(t, top + h.roof.rise - 0.10f, 0.0f), 0.055f, 0.05f, beam, 6);
        }
        b.box(v(0, top + h.roof.rise - 0.16f, 0), alongX ? vec3(len, 0.08f, 0.06f) : vec3(0.06f, 0.08f, len), beam, kStd);
    } else
        for (const float sx : {-1.0f, 1.0f})
            for (const float sz : {-1.0f, 1.0f}) rod(b, {sx * hx, top - 0.05f, sz * hz}, {0, top + h.roof.rise - 0.12f, 0}, 0.07f, 0.06f, beam, 7);
    for (const Furnishing& f : h.furniture) {
        if (f.kind != Furniture::HangingLamp && f.kind != Furniture::Herbs) continue;
        const float y = f.at.y + 2.50f;
        if (y < h.eaves() - 0.4f) continue; // hangs from the ceiling
        const float along = alongX ? f.at.x : f.at.z;
        b.box(v(along, y, 0), alongX ? vec3(0.075f, 0.075f, span) : vec3(span, 0.075f, 0.075f), beam, kStd);
        const float reach = std::max((h.roof.rise - (y - top)) / h.roof.rise, 0.2f) * h.roof.rise - 0.1f;
        if (h.roof.shape != RoofShape::Hip) b.box(v(along, y + 0.5f * reach, 0), {0.06f, 0.5f * reach, 0.06f}, beam, kStd); // king post
    }
    if (h.stairs) {
        const HouseStairs& st = *h.stairs;
        const float rise = h.storey / static_cast<float>(st.risers), hw = 0.5f * st.width;
        const vec3 tread{0.42f, 0.256f, 0.148f};
        for (int i = 1; i <= st.risers; ++i) {
            const float x = st.foot + st.direction * st.run * (static_cast<float>(i) - 0.5f), y = h.floor + rise * static_cast<float>(i);
            if (i < st.risers) b.box({x - st.direction * 0.015f, y - 0.022f, st.z}, {0.5f * st.run + 0.015f, 0.022f, hw}, jitterColor(b.rng(), tread, 0.08f), kStd);
            b.box({x - st.direction * 0.5f * st.run, y - 0.5f * rise - 0.02f, st.z}, {0.012f, 0.5f * rise, hw}, h.lining * 0.9f, kStd);
        }
        const float inner = st.z < 0.0f ? hw : -hw, end = st.foot + st.direction * st.run * static_cast<float>(st.risers), z = st.z + inner;
        // Panelled side, banister, and the rail upstairs
        for (int i = 1; i < st.risers; ++i) {
            const float x = st.foot + st.direction * st.run * (static_cast<float>(i) - 0.5f), y = rise * static_cast<float>(i) - 0.045f;
            b.box({x, h.floor + 0.5f * y, z}, {0.5f * st.run - 0.004f, 0.5f * y, 0.018f}, jitterColor(b.rng(), vec3(0.33f, 0.200f, 0.116f), 0.10f), kStd);
            rod(b, {x, h.floor + y, z}, {x, h.floor + y + 0.86f, z}, 0.017f, 0.017f, beam * 1.6f, 5);
        }
        rod(b, {st.foot, h.floor + 0.92f, z}, {end, h.floor + h.storey + 0.90f, z}, 0.034f, 0.034f, tread * 1.1f, 7);
        const float y = h.level(1);
        auto rail = [&](vec3 from, vec3 to) {
            rod(b, from + kUp * 0.90f, to + kUp * 0.90f, 0.034f, 0.034f, tread * 1.1f, 7);
            const int n = std::max(static_cast<int>(glm::length(to - from) / 0.2f), 1);
            for (int i = 0; i <= n; ++i) rod(b, glm::mix(from, to, static_cast<float>(i) / static_cast<float>(n)), glm::mix(from, to, static_cast<float>(i) / static_cast<float>(n)) + kUp * 0.9f, 0.017f, 0.017f, beam * 1.6f, 5);
        };
        rail({end, y, z}, {st.foot, y, z});
        rail({st.foot, y, z}, {st.foot, y, st.z - inner});
        for (const vec3 p : {vec3(st.foot, h.floor, z), vec3(end, y, z), vec3(st.foot, y, z)}) { b.box(p + kUp * 0.5f, {0.05f, 0.5f, 0.05f}, beam * 1.4f, kStd); ball(b, p + kUp * 1.05f, vec3(0.065f), tread * 1.1f, 1); }
    }
    if (h.bunting) bunting(b, v(-len + 0.1f, top - 0.15f, -0.45f * span), v(len - 0.1f, top - 0.15f, -0.45f * span), 0.25f, 18, 0.17f);
    for (const Furnishing& f : h.furniture) furnish(b, f);
    b.grainWood(first);
}

} // namespace ocean
