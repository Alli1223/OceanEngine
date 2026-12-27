#include "engine/characters/PartBuilder.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/matrix.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace ocean {

using glm::vec2;
using glm::vec3;

namespace {

float smoothMin(float a, float b, float k) {
    if (k <= 1e-6f) return std::min(a, b);
    const float h = std::max(k - std::abs(a - b), 0.0f) / k;
    return std::min(a, b) - h * h * k * 0.25f;
}
float smoothMax(float a, float b, float k) { return -smoothMin(-a, -b, k); }

float ovalDistance(vec3 q, vec3 r) { // of an ellipsoid, nearly
    const float k0 = glm::length(q / r), k1 = glm::length(q / (r * r));
    return k1 > 1e-6f ? k0 * (k0 - 1.0f) / k1 : -std::min({r.x, r.y, r.z});
}

uint32_t packNormal(vec3 n) {
    n /= std::abs(n.x) + std::abs(n.y) + std::abs(n.z) + 1e-12f;
    vec2 e{n.x, n.y};
    if (n.z < 0.0f) e = (1.0f - glm::abs(vec2(n.y, n.x))) * vec2(n.x >= 0.0f ? 1.0f : -1.0f, n.y >= 0.0f ? 1.0f : -1.0f);
    auto part = [](float x) { return static_cast<uint32_t>(static_cast<uint16_t>(static_cast<int16_t>(std::lround(std::clamp(x, -1.0f, 1.0f) * 32767.0f)))); };
    return part(e.x) | part(e.y) << 16;
}

} // namespace

vec3 unpackNormal(uint32_t packed) {
    auto part = [](uint32_t x) { return std::max(static_cast<float>(static_cast<int16_t>(static_cast<uint16_t>(x))) / 32767.0f, -1.0f); };
    const vec2 e{part(packed & 0xffffu), part(packed >> 16)};
    vec3 n{e, 1.0f - std::abs(e.x) - std::abs(e.y)};
    if (n.z < 0.0f) {
        const vec2 f = (1.0f - glm::abs(vec2(n.y, n.x))) * vec2(n.x >= 0.0f ? 1.0f : -1.0f, n.y >= 0.0f ? 1.0f : -1.0f);
        n.x = f.x, n.y = f.y;
    }
    return glm::normalize(n);
}

Weights trunk(vec3 p) {
    using J = Joint;
    const std::array<std::pair<float, J>, 5> chain{{{0.80f, J::Hips}, {0.92f, J::Spine}, {1.06f, J::Chest}, {1.215f, J::Neck}, {1.30f, J::Head}}};
    if (p.y <= chain.front().first) return Weights::to(J::Hips);
    for (size_t i = 0; i + 1 < chain.size(); ++i)
        if (p.y < chain[i + 1].first) return Weights::mix(Weights::to(chain[i].second), Weights::to(chain[i + 1].second), glm::smoothstep(chain[i].first, chain[i + 1].first, p.y));
    return Weights::to(J::Head);
}

Weights skirt(vec3 p) {
    using J = Joint;
    const float free = glm::smoothstep(0.83f, 0.64f, p.y);
    if (free <= 0.0f) return trunk(p);
    const float front = glm::smoothstep(-0.07f, 0.07f, p.z), left = glm::smoothstep(-0.05f, 0.05f, p.x);
    Weights w;
    w.add(trunk(p), 1.0f - free);
    w.add(Weights::to(J::SkirtF), free * 0.40f * front).add(Weights::to(J::SkirtB), free * 0.40f * (1.0f - front));
    w.add(Weights::to(J::ThighL), free * 0.60f * left).add(Weights::to(J::ThighR), free * 0.60f * (1.0f - left));
    return w;
}

float hatLine(float z) { return glm::mix(1.455f, 1.543f, glm::clamp((z + 0.17f) / 0.34f, 0.0f, 1.0f)); }

// --- Sculpt

void Sculpt::grow(vec3 low, vec3 high) { m_low = glm::min(m_low, low), m_high = glm::max(m_high, high); }

Sculpt& Sculpt::cone(vec3 a, vec3 b, float ra, float rb, Bind bind, float melt) {
    const vec3 ab = b - a;
    const float inv = 1.0f / std::max(glm::dot(ab, ab), 1e-9f);
    m_shapes.push_back({[=](vec3 p, float) {
        const float t = std::clamp(glm::dot(p - a, ab) * inv, 0.0f, 1.0f);
        return glm::length(p - a - ab * t) - glm::mix(ra, rb, t);
    }, std::move(bind), melt});
    const float r = std::max(ra, rb);
    grow(glm::min(a, b) - r, glm::max(a, b) + r);
    return *this;
}
Sculpt& Sculpt::ball(vec3 c, vec3 r, Bind bind, float melt, const glm::mat3& turned) {
    const glm::mat3 back = glm::transpose(turned);
    m_shapes.push_back({[=](vec3 p, float) { return ovalDistance(back * (p - c), r); }, std::move(bind), melt});
    const float most = std::max({r.x, r.y, r.z});
    grow(c - most, c + most);
    return *this;
}
Sculpt& Sculpt::block(vec3 c, vec3 half, float rounded, Bind bind, float melt, const glm::mat3& turned) {
    const glm::mat3 back = glm::transpose(turned);
    m_shapes.push_back({[=](vec3 p, float) {
        const vec3 q = glm::abs(back * (p - c)) - half + rounded;
        return glm::length(glm::max(q, 0.0f)) + std::min(std::max({q.x, q.y, q.z}), 0.0f) - rounded;
    }, std::move(bind), melt});
    grow(c - glm::length(half), c + glm::length(half));
    return *this;
}
Sculpt& Sculpt::loft(std::vector<Ring> rings, Bind bind, float melt, float shell, std::function<float(vec3)> pleats) {
    std::ranges::sort(rings, {}, &Ring::y);
    for (const Ring& r : rings) grow({-r.rx, r.y, r.z - r.rz}, {r.rx, r.y, r.z + r.rz});
    m_shapes.push_back({[rings = std::move(rings), shell, pleats = std::move(pleats)](vec3 p, float size) {
        const float y = std::clamp(p.y, rings.front().y, rings.back().y);
        size_t i = 0;
        while (i + 2 < rings.size() && rings[i + 1].y < y) ++i;
        // Smooth through the rings: cubic, with the slopes of their neighbours
        const Ring &a = rings[i], &b = rings[i + 1], &before = rings[i ? i - 1 : 0], &after = rings[std::min(i + 2, rings.size() - 1)];
        const float gap = std::max(b.y - a.y, 1e-5f), t = (y - a.y) / gap, t2 = t * t, t3 = t2 * t;
        auto through = [&](float w, float x0, float x1, float z, float y0, float y1) {
            const float m0 = (x1 - w) / std::max(y1 - y0, 1e-5f) * gap, m1 = (z - x0) / std::max(after.y - a.y, 1e-5f) * gap;
            return (2 * t3 - 3 * t2 + 1) * x0 + (t3 - 2 * t2 + t) * m0 + (-2 * t3 + 3 * t2) * x1 + (t3 - t2) * m1;
        };
        const float rx = std::max(through(before.rx, a.rx, b.rx, after.rx, before.y, b.y), 1e-3f), rz = std::max(through(before.rz, a.rz, b.rz, after.rz, before.y, b.y), 1e-3f), cz = through(before.z, a.z, b.z, after.z, before.y, b.y);
        const vec2 q{p.x, p.z - cz}, r{rx, rz};
        const float k0 = glm::length(q / r), k1 = glm::length(q / (r * r));
        float d = k1 > 1e-6f ? k0 * (k0 - 1.0f) / k1 : -std::min(rx, rz);
        if (pleats) d += pleats(p);
        if (shell > 0.0f) {
            const float wall = std::max(shell, 2.1f * size);
            d = std::abs(d + 0.5f * wall) - 0.5f * wall;
        }
        return smoothMax(d, std::max(rings.front().y - p.y, p.y - rings.back().y), 0.012f);
    }, std::move(bind), melt});
    return *this;
}
Sculpt& Sculpt::cut(std::function<float(vec3)> distance, float soft) {
    m_shapes.push_back({[distance = std::move(distance)](vec3 p, float) { return distance(p); }, {}, soft});
    return *this;
}
Sculpt& Sculpt::cutBall(vec3 c, vec3 r, float soft) {
    return cut([=](vec3 p) { return ovalDistance(p - c, r); }, soft);
}
Sculpt& Sculpt::cutAbove(vec3 at, vec3 normal, float soft) {
    normal = glm::normalize(normal);
    return cut([=](vec3 p) { return -glm::dot(p - at, normal); }, soft);
}

float Sculpt::distance(vec3 p) const {
    float d = 1e3f;
    for (const Shape& s : m_shapes) d = s.bind ? smoothMin(d, s.distance(p, cell), s.melt) : smoothMax(d, -s.distance(p, cell), s.melt);
    return relief ? d + relief(p) : d;
}
vec3 Sculpt::normal(vec3 p, float h) const {
    const vec3 n{distance(p + vec3(h, 0, 0)) - distance(p - vec3(h, 0, 0)), distance(p + vec3(0, h, 0)) - distance(p - vec3(0, h, 0)), distance(p + vec3(0, 0, h)) - distance(p - vec3(0, 0, h))};
    const float l = glm::length(n);
    return l > 1e-9f ? n / l : vec3(0, 1, 0);
}
Weights Sculpt::weights(vec3 p) const {
    constexpr float kSoft = 0.013f;
    float nearest = 1e9f;
    std::vector<float> d(m_shapes.size(), 1e9f);
    for (size_t i = 0; i < m_shapes.size(); ++i)
        if (m_shapes[i].bind) d[i] = m_shapes[i].distance(p, cell), nearest = std::min(nearest, d[i]);
    Weights w;
    float sum = 0.0f;
    for (size_t i = 0; i < m_shapes.size(); ++i) {
        if (!m_shapes[i].bind || d[i] > nearest + 6.0f * kSoft) continue;
        const float k = std::exp(-(d[i] - nearest) / kSoft);
        w.add(m_shapes[i].bind(p), k), sum += k;
    }
    for (float& x : w.of) x /= sum;
    return w;
}

// --- PartBuilder

uint32_t PartBuilder::vertex(vec3 p, vec3 n, const Weights& w, Look look, float blush) {
    std::array<size_t, kJointCount> order;
    for (size_t i = 0; i < kJointCount; ++i) order[i] = i;
    std::partial_sort(order.begin(), order.begin() + 4, order.end(), [&](size_t a, size_t b) { return w.of[a] > w.of[b]; });
    float sum = 0.0f;
    for (size_t k = 0; k < 4; ++k) sum += w.of[order[k]];
    CharacterVertex v{p, packNormal(n), 0, 0, 0};
    uint32_t left = 255;
    for (size_t k = 4; k-- > 1;) {
        const auto share = std::min(static_cast<uint32_t>(std::lround(255.0f * w.of[order[k]] / sum)), left);
        v.joints |= static_cast<uint32_t>(order[k]) << (8 * k), v.weights |= share << (8 * k), left -= share;
    }
    v.joints |= static_cast<uint32_t>(order[0]), v.weights |= left;
    v.paint = static_cast<uint32_t>(look.paint) | static_cast<uint32_t>(std::clamp(look.shade * 128.0f, 0.0f, 255.0f)) << 8 | static_cast<uint32_t>(look.weave) << 16 | static_cast<uint32_t>(std::clamp(blush * 255.0f, 0.0f, 255.0f)) << 24;
    m_mesh.vertices.push_back(v);
    return static_cast<uint32_t>(m_mesh.vertices.size() - 1);
}

// Surface nets: a vertex in every cell the surface runs through, moved onto it exactly.
void PartBuilder::sculpt(const Sculpt& s, float fine) {
    const float cell = detail(fine);
    s.cell = cell;
    vec3 low, high;
    s.bounds(low, high);
    low -= 2.5f * cell, high += 2.5f * cell;
    const glm::ivec3 n = glm::ivec3(glm::ceil((high - low) / cell)) + 1;
    const auto at = [&](int x, int y, int z) { return static_cast<size_t>(x) + static_cast<size_t>(n.x) * (static_cast<size_t>(y) + static_cast<size_t>(n.y) * static_cast<size_t>(z)); };
    std::vector<float> field(static_cast<size_t>(n.x) * static_cast<size_t>(n.y) * static_cast<size_t>(n.z), 1.0f);
    constexpr int kBlock = 6;
    for (int bz = 0; bz < n.z; bz += kBlock)
        for (int by = 0; by < n.y; by += kBlock)
            for (int bx = 0; bx < n.x; bx += kBlock) {
                const vec3 middle = low + cell * (vec3(bx, by, bz) + 0.5f * (kBlock - 1));
                const float far = s.distance(middle), reach = 1.35f * cell * 0.87f * kBlock + 0.004f;
                const bool empty = std::abs(far) > reach;
                for (int z = bz; z < std::min(bz + kBlock, n.z); ++z)
                    for (int y = by; y < std::min(by + kBlock, n.y); ++y)
                        for (int x = bx; x < std::min(bx + kBlock, n.x); ++x) field[at(x, y, z)] = empty ? far : s.distance(low + cell * vec3(x, y, z));
            }
    std::vector<uint32_t> made(field.size(), ~0u);
    constexpr std::array<glm::ivec3, 8> kCorner{{{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {1, 1, 0}, {0, 0, 1}, {1, 0, 1}, {0, 1, 1}, {1, 1, 1}}};
    constexpr std::array<std::pair<int, int>, 12> kEdge{{{0, 1}, {2, 3}, {4, 5}, {6, 7}, {0, 2}, {1, 3}, {4, 6}, {5, 7}, {0, 4}, {1, 5}, {2, 6}, {3, 7}}};
    for (int z = 0; z + 1 < n.z; ++z)
        for (int y = 0; y + 1 < n.y; ++y)
            for (int x = 0; x + 1 < n.x; ++x) {
                std::array<float, 8> d;
                int inside = 0;
                for (size_t k = 0; k < 8; ++k) d[k] = field[at(x + kCorner[k].x, y + kCorner[k].y, z + kCorner[k].z)], inside += d[k] < 0.0f;
                if (inside == 0 || inside == 8) continue;
                vec3 sum{0.0f};
                int crossings = 0;
                for (const auto& [a, b] : kEdge) {
                    const float da = d[static_cast<size_t>(a)], db = d[static_cast<size_t>(b)];
                    if ((da < 0.0f) == (db < 0.0f)) continue;
                    sum += glm::mix(vec3(kCorner[static_cast<size_t>(a)]), vec3(kCorner[static_cast<size_t>(b)]), da / (da - db)), ++crossings;
                }
                const vec3 corner = low + cell * vec3(x, y, z);
                vec3 p = corner + cell * sum / static_cast<float>(crossings);
                const vec3 start = p;
                for (int k = 0; k < 2; ++k) p -= s.normal(p, 0.25f * cell) * std::clamp(s.distance(p), -0.4f * cell, 0.4f * cell);
                if (glm::length(p - start) > 0.75f * cell) p = start;
                const vec3 normal = s.normal(p, std::max(0.4f * cell, 0.002f));
                // Hollows are a little darker
                const float open = std::clamp(s.distance(p + 0.022f * normal) / 0.022f, 0.0f, 1.0f);
                Look look{s.paint, s.weave, glm::mix(0.72f, 1.0f, open) * (s.shade ? s.shade(p) : 1.0f)};
                made[at(x, y, z)] = vertex(p, normal, s.weights(p), look, s.blush ? s.blush(p) : 0.0f);
            }
    for (int z = 1; z + 1 < n.z; ++z)
        for (int y = 1; y + 1 < n.y; ++y)
            for (int x = 1; x + 1 < n.x; ++x) {
                const bool in = field[at(x, y, z)] < 0.0f;
                auto face = [&](bool other, uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
                    if (in == other || a == ~0u || b == ~0u || c == ~0u || d == ~0u) return;
                    if (in) triangle(a, b, c), triangle(a, c, d);
                    else triangle(a, c, b), triangle(a, d, c);
                };
                face(field[at(x + 1, y, z)] < 0.0f, made[at(x, y - 1, z - 1)], made[at(x, y, z - 1)], made[at(x, y, z)], made[at(x, y - 1, z)]);
                face(field[at(x, y + 1, z)] < 0.0f, made[at(x - 1, y, z - 1)], made[at(x - 1, y, z)], made[at(x, y, z)], made[at(x, y, z - 1)]);
                face(field[at(x, y, z + 1)] < 0.0f, made[at(x - 1, y - 1, z)], made[at(x, y - 1, z)], made[at(x, y, z)], made[at(x - 1, y, z)]);
            }
}

void PartBuilder::tube(const std::vector<vec3>& line, const std::vector<float>& radius, const Bind& bind, Look look, int sides, float flat, vec3 up, bool closed) {
    if (m_lod > 0) sides = std::max(m_lod == 1 ? sides * 2 / 3 : sides / 2, 3);
    const size_t n = line.size();
    const auto first = static_cast<uint32_t>(m_mesh.vertices.size());
    for (size_t i = 0; i < n; ++i) {
        const vec3 a = line[closed ? (i + n - 1) % n : i ? i - 1 : 0], b = line[closed ? (i + 1) % n : std::min(i + 1, n - 1)], t = glm::normalize(b - a);
        vec3 u = up - t * glm::dot(up, t);
        u = glm::dot(u, u) > 1e-6f ? glm::normalize(u) : glm::normalize(glm::cross(t, vec3(1, 0, 0)));
        const vec3 v = glm::cross(t, u);
        const Weights w = bind(line[i]);
        for (int s = 0; s < sides; ++s) {
            const float angle = glm::two_pi<float>() * static_cast<float>(s) / static_cast<float>(sides), c = std::cos(angle), sn = std::sin(angle);
            vertex(line[i] + radius[i % radius.size()] * (v * c + u * sn * flat), glm::normalize(v * c * flat + u * sn), w, look);
        }
    }
    const auto count = static_cast<uint32_t>(sides);
    for (uint32_t i = 0; i + (closed ? 0 : 1) < n; ++i)
        for (uint32_t s = 0; s < count; ++s) {
            const uint32_t next = (i + 1) % static_cast<uint32_t>(n), a = first + i * count + s, b = first + i * count + (s + 1) % count, c = first + next * count + (s + 1) % count, d = first + next * count + s;
            triangle(a, c, b), triangle(a, d, c);
        }
    if (closed) return;
    for (const bool end : {false, true}) {
        const size_t i = end ? n - 1 : 0;
        const vec3 out = glm::normalize(end ? line[n - 1] - line[n - 2] : line[0] - line[1]);
        const uint32_t tip = vertex(line[i] + out * radius[i % radius.size()] * 0.5f * flat, out, bind(line[i]), look), ring = first + static_cast<uint32_t>(i) * count;
        for (uint32_t s = 0; s < count; ++s) end ? triangle(tip, ring + (s + 1) % count, ring + s) : triangle(tip, ring + s, ring + (s + 1) % count);
    }
}

void PartBuilder::lathe(vec3 at, const std::vector<vec2>& profile, const Bind& bind, Look look, int sides, const glm::mat3& turned, vec2 oval) {
    if (m_lod > 0) sides = std::max(m_lod == 1 ? sides * 2 / 3 : sides / 2, 6);
    const auto count = static_cast<uint32_t>(sides);
    for (size_t i = 0; i + 1 < profile.size(); ++i) { // every band by itself: edges stay sharp unless the bend is slight
        const auto first = static_cast<uint32_t>(m_mesh.vertices.size());
        auto across = [&](size_t k) {
            const vec2 d = profile[k + 1] - profile[k];
            return glm::normalize(vec2(d.y, -d.x) + vec2(1e-9f, 0.0f));
        };
        for (const size_t k : {i, i + 1}) {
            vec2 n = across(i);
            const size_t other = k == i ? (i ? i - 1 : i) : std::min(i + 1, profile.size() - 2);
            if (glm::dot(across(other), n) > 0.55f) n = glm::normalize(n + across(other));
            for (uint32_t s = 0; s <= count; ++s) {
                const float a = glm::two_pi<float>() * static_cast<float>(s) / static_cast<float>(count), c = std::cos(a), sn = std::sin(a);
                const vec3 p = at + turned * vec3(profile[k].x * c * oval.x, profile[k].y, profile[k].x * sn * oval.y);
                vertex(p, turned * glm::normalize(vec3(n.x * c / oval.x, n.y, n.x * sn / oval.y)), bind(p), look);
            }
        }
        for (uint32_t s = 0; s < count; ++s) {
            const uint32_t a = first + s, b = a + 1, c = a + count + 2, d = a + count + 1;
            triangle(a, d, c), triangle(a, c, b);
        }
    }
}

void PartBuilder::ball(vec3 c, vec3 r, const Bind& bind, Look look, int rows, const glm::mat3& turned) {
    if (m_lod > 0) rows = std::max(m_lod == 1 ? rows * 2 / 3 : rows / 2, 3);
    const auto cols = static_cast<uint32_t>(2 * rows), lines = static_cast<uint32_t>(rows);
    const auto first = static_cast<uint32_t>(m_mesh.vertices.size());
    for (uint32_t i = 0; i <= lines; ++i)
        for (uint32_t s = 0; s <= cols; ++s) {
            const float a = glm::pi<float>() * static_cast<float>(i) / static_cast<float>(lines), b = glm::two_pi<float>() * static_cast<float>(s) / static_cast<float>(cols);
            const vec3 d{std::sin(a) * std::cos(b), std::cos(a), std::sin(a) * std::sin(b)}, p = c + turned * (d * r);
            vertex(p, turned * glm::normalize(d / r), bind(p), look);
        }
    for (uint32_t i = 0; i < lines; ++i)
        for (uint32_t s = 0; s < cols; ++s) {
            const uint32_t a = first + i * (cols + 1) + s, b = a + 1, d = a + cols + 1, e = d + 1;
            if (i) triangle(a, b, e);
            if (i + 1 < lines) triangle(a, e, d);
        }
}

void PartBuilder::box(vec3 c, vec3 half, const Bind& bind, Look look, const glm::mat3& turned) {
    for (int axis = 0; axis < 3; ++axis)
        for (const float side : {-1.0f, 1.0f}) {
            vec3 n{0.0f}, u{0.0f}, v{0.0f};
            n[axis] = side, u[(axis + 1) % 3] = 1.0f, v[(axis + 2) % 3] = side;
            std::array<uint32_t, 4> id;
            size_t k = 0;
            for (const vec2 q : {vec2(-1, -1), vec2(1, -1), vec2(1, 1), vec2(-1, 1)}) {
                const vec3 p = c + turned * ((n + u * q.x + v * q.y) * half);
                id[k++] = vertex(p, turned * n, bind(p), look);
            }
            triangle(id[0], id[1], id[2]), triangle(id[0], id[2], id[3]);
        }
}

void PartBuilder::sheet(size_t columns, size_t rows, const std::function<vec3(float, float)>& at, const Bind& bind, Look look) {
    if (m_lod > 0) columns = std::max<size_t>(columns / 2, 2), rows = std::max<size_t>(rows / 2, 1);
    const auto first = static_cast<uint32_t>(m_mesh.vertices.size()), w = static_cast<uint32_t>(columns + 1);
    for (size_t j = 0; j <= rows; ++j)
        for (size_t i = 0; i <= columns; ++i) {
            const float u = static_cast<float>(i) / static_cast<float>(columns), v = static_cast<float>(j) / static_cast<float>(rows), h = 0.02f;
            const vec3 p = at(u, v), du = at(std::min(u + h, 1.0f), v) - at(std::max(u - h, 0.0f), v), dv = at(u, std::min(v + h, 1.0f)) - at(u, std::max(v - h, 0.0f)), n = glm::cross(du, dv);
            vertex(p, glm::dot(n, n) > 1e-16f ? glm::normalize(n) : vec3(0, 0, 1), bind(p), look);
        }
    for (uint32_t j = 0; j < rows; ++j)
        for (uint32_t i = 0; i < columns; ++i) {
            const uint32_t a = first + j * w + i, b = a + 1, c = a + w + 1, d = a + w;
            triangle(a, b, c), triangle(a, c, d);
        }
}

void PartBuilder::finish() {
    for (size_t i = 0; i + 2 < m_mesh.indices.size(); i += 3) {
        const CharacterVertex &a = m_mesh.vertices[m_mesh.indices[i]], &b = m_mesh.vertices[m_mesh.indices[i + 1]], &c = m_mesh.vertices[m_mesh.indices[i + 2]];
        const vec3 n = unpackNormal(a.normal) + unpackNormal(b.normal) + unpackNormal(c.normal);
        if (glm::dot(glm::cross(b.position - a.position, c.position - a.position), n) < 0.0f) std::swap(m_mesh.indices[i + 1], m_mesh.indices[i + 2]);
    }
}

void PartBuilder::tuck() {
    for (CharacterVertex& v : m_mesh.vertices) {
        const float line = hatLine(v.position.z), over = glm::smoothstep(line - 0.035f, line + 0.004f, v.position.y);
        if (over <= 0.0f) continue;
        const vec3 q = (v.position - body::kHeadCentre) / body::kHeadRadii;
        const float l = glm::length(q), most = glm::mix(1.45f, 1.0f, over);
        if (l > most) v.position = body::kHeadCentre + q * (most / l) * body::kHeadRadii;
    }
}

} // namespace ocean
