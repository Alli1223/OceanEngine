#pragma once

#include "engine/core/Hash.hpp"
#include "engine/world/ProceduralMeshes.hpp"
#include "engine/world/IslandType.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/mat3x3.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <map>
#include <utility>
#include <vector>

// Toolkit for the procedural prop meshes in meshes/*.cpp.
namespace ocean {

using glm::vec3;
inline constexpr float kPi = glm::pi<float>();

inline uint32_t packColor(vec3 linear, MeshMaterial material) {
    auto enc = [](float c) {
        return static_cast<uint32_t>(std::clamp(std::pow(std::clamp(c, 0.0f, 1.0f), 1.0f / 2.2f), 0.0f, 1.0f) * 255.0f + 0.5f);
    };
    return enc(linear.r) | (enc(linear.g) << 8) | (enc(linear.b) << 16) | (static_cast<uint32_t>(material) << 24);
}

inline vec3 anyPerpendicular(vec3 v) {
    return std::abs(v.y) < 0.95f ? glm::normalize(glm::cross(v, vec3(0, 1, 0))) : glm::normalize(glm::cross(v, vec3(1, 0, 0)));
}

class MeshBuilder {
public:
    explicit MeshBuilder(MeshData& mesh, uint32_t seed) : m_mesh(mesh), m_rng(seed) {}

    Rng& rng() { return m_rng; }
    uint32_t vertexCount() const { return static_cast<uint32_t>(m_mesh.vertices.size()); }

    uint32_t vertex(vec3 p, vec3 n, vec3 color, MeshMaterial mat, float sway = 0.0f) {
        m_mesh.vertices.push_back({p, sway, glm::normalize(n), packColor(color, mat)});
        return vertexCount() - 1;
    }
    void tri(uint32_t a, uint32_t b, uint32_t c) { m_mesh.indices.insert(m_mesh.indices.end(), {a, b, c}); }
    void quad(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
        tri(a, b, c);
        tri(a, c, d);
    }
    // Flat-shaded triangle.
    void flatTri(vec3 a, vec3 b, vec3 c, vec3 color, MeshMaterial mat, vec3 normalBias = vec3(0.0f)) {
        vec3 n = glm::cross(b - a, c - a);
        if (glm::dot(n, n) < 1e-12f) return;
        n = glm::normalize(glm::normalize(n) + normalBias);
        tri(vertex(a, n, color, mat), vertex(b, n, color, mat), vertex(c, n, color, mat));
    }
    void flatQuad(vec3 a, vec3 b, vec3 c, vec3 d, vec3 color, MeshMaterial mat) {
        flatTri(a, b, c, color, mat);
        flatTri(a, c, d, color, mat);
    }

    // Oriented box: centre, half extents along the given axes.
    void box(vec3 center, vec3 half, vec3 color, MeshMaterial mat, vec3 axisX = {1, 0, 0}, vec3 axisY = {0, 1, 0}) {
        axisX = glm::normalize(axisX);
        axisY = glm::normalize(axisY - axisX * glm::dot(axisY, axisX));
        const vec3 axisZ = glm::cross(axisX, axisY);
        const vec3 ex = axisX * half.x, ey = axisY * half.y, ez = axisZ * half.z;
        auto corner = [&](int i) {
            return center + ((i & 1) ? ex : -ex) + ((i & 2) ? ey : -ey) + ((i & 4) ? ez : -ez);
        };
        const int faces[6][4] = {{1, 3, 7, 5}, {0, 4, 6, 2}, {2, 6, 7, 3}, {0, 1, 5, 4}, {4, 5, 7, 6}, {0, 2, 3, 1}};
        for (const auto& f : faces) flatQuad(corner(f[0]), corner(f[1]), corner(f[2]), corner(f[3]), color, mat);
    }

    // Tube along a polyline with per-point radius and colour; smooth normals. Unless `outward`, its triangles
    // face inwards, for which the shader turns the normals round: lit from the far side. Older meshes have it so.
    void tube(const std::vector<vec3>& spine, const std::vector<float>& radius, int segments,
              const std::function<vec3(int ring, int seg)>& color, MeshMaterial mat, bool capEnd = true, bool outward = false) {
        const uint32_t base = vertexCount();
        vec3 prevSide = anyPerpendicular(glm::normalize(spine[1] - spine[0]));
        for (size_t i = 0; i < spine.size(); ++i) {
            const vec3 t = glm::normalize(i + 1 < spine.size() ? spine[i + 1] - spine[i] : spine[i] - spine[i - 1]);
            // Parallel transport keeps the rings from twisting.
            vec3 side = glm::normalize(prevSide - t * glm::dot(prevSide, t));
            prevSide = side;
            const vec3 up = glm::cross(t, side);
            for (int s = 0; s <= segments; ++s) {
                const float a = static_cast<float>(s) / static_cast<float>(segments) * 2.0f * kPi;
                const vec3 n = side * std::cos(a) + up * std::sin(a);
                vertex(spine[i] + n * radius[i], n, color(static_cast<int>(i), s), mat);
            }
        }
        const auto ring = static_cast<uint32_t>(segments + 1);
        for (uint32_t i = 0; i + 1 < spine.size(); ++i)
            for (uint32_t s = 0; s < static_cast<uint32_t>(segments); ++s) {
                const uint32_t a = base + i * ring + s, b = a + 1, c = a + ring + 1, d = a + ring;
                if (outward) quad(a, b, c, d);
                else quad(a, d, c, b);
            }
        if (capEnd) {
            const vec3 tip = spine.back();
            const vec3 t = glm::normalize(spine.back() - spine[spine.size() - 2]);
            const uint32_t centre = vertex(tip, t, color(static_cast<int>(spine.size()) - 1, 0), mat);
            const uint32_t last = base + static_cast<uint32_t>(spine.size() - 1) * ring;
            for (uint32_t s = 0; s < static_cast<uint32_t>(segments); ++s) tri(last + s, last + s + 1, centre);
        }
    }

    void cone(vec3 base, vec3 tip, float radius, int segments, vec3 color, MeshMaterial mat, bool capBase = false) {
        const vec3 axis = glm::normalize(tip - base);
        const vec3 side = anyPerpendicular(axis), up = glm::cross(axis, side);
        for (int s = 0; s < segments; ++s) {
            const float a0 = static_cast<float>(s) / static_cast<float>(segments) * 2.0f * kPi;
            const float a1 = static_cast<float>(s + 1) / static_cast<float>(segments) * 2.0f * kPi;
            const vec3 p0 = base + (side * std::cos(a0) + up * std::sin(a0)) * radius;
            const vec3 p1 = base + (side * std::cos(a1) + up * std::sin(a1)) * radius;
            flatTri(p0, p1, tip, color, mat);
            if (capBase) flatTri(p1, p0, base, color, mat);
        }
    }

    // Icosphere (optionally displaced); smooth or flat shading.
    void sphere(vec3 center, vec3 radii, int subdivisions, const std::function<vec3(vec3 dir)>& color, MeshMaterial mat,
                const std::function<float(vec3 dir)>& displace = nullptr, bool flat = false) {
        std::vector<vec3> verts;
        std::vector<glm::uvec3> faces;
        icosphere(subdivisions, verts, faces);
        std::vector<vec3> pos(verts.size());
        for (size_t i = 0; i < verts.size(); ++i) {
            const float d = displace ? displace(verts[i]) : 1.0f;
            pos[i] = center + verts[i] * radii * d;
        }
        if (flat) {
            for (const auto& f : faces) {
                const vec3 dir = glm::normalize(verts[f.x] + verts[f.y] + verts[f.z]);
                flatTri(pos[f.x], pos[f.y], pos[f.z], color(dir), mat);
            }
            return;
        }
        std::vector<vec3> normals(verts.size(), vec3(0.0f));
        for (const auto& f : faces) {
            const vec3 n = glm::cross(pos[f.y] - pos[f.x], pos[f.z] - pos[f.x]);
            normals[f.x] += n;
            normals[f.y] += n;
            normals[f.z] += n;
        }
        const uint32_t base = vertexCount();
        for (size_t i = 0; i < verts.size(); ++i) vertex(pos[i], normals[i], color(verts[i]), mat);
        for (const auto& f : faces) tri(base + f.x, base + f.y, base + f.z);
    }

    void setSway(uint32_t first, const std::function<float(vec3)>& fn) {
        for (size_t i = first; i < m_mesh.vertices.size(); ++i) m_mesh.vertices[i].sway = fn(m_mesh.vertices[i].position);
    }

    // Moves everything since vertex `first`: scaled, turned about Y (+Z to (sin, cos)), then shifted.
    void place(uint32_t first, vec3 offset, float yaw = 0.0f, float scale = 1.0f) {
        const float c = std::cos(yaw), s = std::sin(yaw);
        auto turn = [&](vec3 v) { return vec3(c * v.x + s * v.z, v.y, -s * v.x + c * v.z); };
        for (size_t i = first; i < m_mesh.vertices.size(); ++i) {
            m_mesh.vertices[i].position = offset + turn(m_mesh.vertices[i].position * scale);
            m_mesh.vertices[i].normal = turn(m_mesh.vertices[i].normal);
        }
    }

    // The same with any rotation.
    void transform(uint32_t first, const std::function<vec3(vec3)>& turn, vec3 offset) {
        for (size_t i = first; i < m_mesh.vertices.size(); ++i) {
            m_mesh.vertices[i].position = offset + turn(m_mesh.vertices[i].position);
            m_mesh.vertices[i].normal = turn(m_mesh.vertices[i].normal);
        }
    }

    // Gives everything since index `first` that is the colour of timber a grain, along the longest
    // side of each piece. `bias` favours an axis where pieces are short sections of long planks;
    // `pale` includes bleached timber (ship::kPlank).
    void grainWood(uint32_t first, vec3 bias = vec3(1.0f), bool pale = false) {
        for (size_t i = first; i + 2 < m_mesh.indices.size(); i += 3) {
            const std::array<uint32_t, 3> id{m_mesh.indices[i], m_mesh.indices[i + 1], m_mesh.indices[i + 2]};
            const uint32_t packed = m_mesh.vertices[id[0]].color;
            const auto old = static_cast<MeshMaterial>(packed >> 24);
            if (old != MeshMaterial::Standard && old != MeshMaterial::Wood) continue;
            auto linear = [&](int shift) { return std::pow(static_cast<float>((packed >> shift) & 255u) / 255.0f, 2.2f); };
            const float r = linear(0), g = linear(8) / std::max(r, 1e-4f), blue = linear(16) / std::max(r, 1e-4f);
            if (g < 0.53f || g > (pale ? 0.73f : 0.66f) || blue < 0.26f || blue > (pale ? 0.43f : 0.40f)) continue;
            vec3 low(1e9f), high(-1e9f);
            for (const uint32_t v : id) low = glm::min(low, m_mesh.vertices[v].position), high = glm::max(high, m_mesh.vertices[v].position);
            const vec3 size = (high - low) * bias;
            const float axis = size.x >= size.y && size.x >= size.z ? 0.0f : size.y >= size.z ? 1.0f : 2.0f;
            const float seed = static_cast<float>(packed * 2654435761u >> 24) / 260.0f;
            for (const uint32_t v : id) {
                m_mesh.vertices[v].sway = axis + seed;
                m_mesh.vertices[v].color = (m_mesh.vertices[v].color & 0xFFFFFFu) | (static_cast<uint32_t>(MeshMaterial::Wood) << 24);
            }
        }
    }
    // Cuts a round hole through the flat faces since index `first`: with `sides` corners, about the
    // line through c along `axis`, as far as `depth` to either side of c. turned: how many sides the
    // first one is turned from the vertical; 4 sides and 0 make a square that stands upright.
    void cutHole(uint32_t first, vec3 c, vec3 axis, float radius, float depth, int sides, float turned = 0.5f) {
        axis = glm::normalize(axis);
        const vec3 u = anyPerpendicular(axis), v = glm::cross(axis, u);
        const std::vector<uint32_t> old(m_mesh.indices.begin() + first, m_mesh.indices.end());
        m_mesh.indices.resize(first);
        const float inner = radius * std::cos(glm::pi<float>() / static_cast<float>(sides));
        for (size_t i = 0; i + 2 < old.size(); i += 3) {
            std::vector<vec3> left;
            vec3 low(1e9f), high(-1e9f);
            for (size_t k = 0; k < 3; ++k) {
                const vec3 d = m_mesh.vertices[old[i + k]].position - c;
                left.push_back(d);
                const vec3 q{glm::dot(d, u), glm::dot(d, v), glm::dot(d, axis)};
                low = glm::min(low, q), high = glm::max(high, q);
            }
            if (low.x > radius || low.y > radius || high.x < -radius || high.y < -radius || low.z > depth || high.z < -depth) {
                tri(old[i], old[i + 1], old[i + 2]);
                continue;
            }
            const MeshVertex like = m_mesh.vertices[old[i]];
            // Side by side: what lies beyond it stays, the rest goes on to the next
            for (int side = -2; side < sides && left.size() > 2; ++side) { // the first two are its ends
                const float a = 2.0f * glm::pi<float>() * (static_cast<float>(side) + turned) / static_cast<float>(sides), reach = side < 0 ? depth : inner;
                const vec3 n = side == -2 ? axis : side == -1 ? -axis : u * std::cos(a) + v * std::sin(a);
                std::vector<vec3> beyond, within;
                for (size_t k = 0; k < left.size(); ++k) {
                    const vec3 p = left[k], q = left[(k + 1) % left.size()];
                    const float dp = glm::dot(p, n) - reach, dq = glm::dot(q, n) - reach;
                    (dp > 0.0f ? beyond : within).push_back(p);
                    if ((dp > 0.0f) != (dq > 0.0f)) {
                        const vec3 at = glm::mix(p, q, dp / (dp - dq));
                        beyond.push_back(at), within.push_back(at);
                    }
                }
                const auto base = vertexCount();
                for (const vec3 p : beyond) m_mesh.vertices.push_back(like), m_mesh.vertices.back().position = c + p;
                for (uint32_t k = 2; k < beyond.size(); ++k) tri(base, base + k - 1, base + k);
                left = std::move(within);
            }
        }
    }
    void markBed(uint32_t first, MeshMaterial mat, const std::function<float(vec3)>& fn) { // the sway of those of one material
        for (size_t i = first; i < m_mesh.vertices.size(); ++i)
            if (m_mesh.vertices[i].color >> 24 == static_cast<uint32_t>(mat)) m_mesh.vertices[i].sway = fn(m_mesh.vertices[i].position);
    }
    void setSway(uint32_t firstVertex, float sway) {
        for (size_t i = firstVertex; i < m_mesh.vertices.size(); ++i) m_mesh.vertices[i].sway = sway;
    }
    uint32_t indexCount() const { return static_cast<uint32_t>(m_mesh.indices.size()); }

    void finish() {
        float r = 0.0f;
        for (const MeshVertex& v : m_mesh.vertices) r = std::max(r, glm::length(v.position));
        m_mesh.boundingRadius = std::max(r, 0.01f);
    }

private:
    static void icosphere(int subdivisions, std::vector<vec3>& verts, std::vector<glm::uvec3>& faces) {
        const float t = (1.0f + std::sqrt(5.0f)) / 2.0f;
        verts = {{-1, t, 0}, {1, t, 0}, {-1, -t, 0}, {1, -t, 0}, {0, -1, t}, {0, 1, t},
                 {0, -1, -t}, {0, 1, -t}, {t, 0, -1}, {t, 0, 1}, {-t, 0, -1}, {-t, 0, 1}};
        for (auto& v : verts) v = glm::normalize(v);
        faces = {{0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4},
                 {11, 10, 2}, {10, 7, 6}, {7, 1, 8}, {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8},
                 {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}};
        for (int s = 0; s < subdivisions; ++s) {
            std::map<std::pair<uint32_t, uint32_t>, uint32_t> cache;
            auto mid = [&](uint32_t a, uint32_t b) {
                const auto key = std::minmax(a, b);
                auto it = cache.find(key);
                if (it != cache.end()) return it->second;
                verts.push_back(glm::normalize(verts[a] + verts[b]));
                const auto idx = static_cast<uint32_t>(verts.size() - 1);
                cache[key] = idx;
                return idx;
            };
            std::vector<glm::uvec3> next;
            for (const auto& f : faces) {
                const uint32_t ab = mid(f.x, f.y), bc = mid(f.y, f.z), ca = mid(f.z, f.x);
                next.push_back({f.x, ab, ca});
                next.push_back({f.y, bc, ab});
                next.push_back({f.z, ca, bc});
                next.push_back({ab, bc, ca});
            }
            faces = std::move(next);
        }
    }

    MeshData& m_mesh;
    Rng m_rng;
};

inline vec3 jitterColor(Rng& rng, vec3 c, float amount) { return c * (1.0f + rng.range(-amount, amount)); }
inline vec3 aroundY(float angle, float radius = 1.0f, float y = 0.0f) {
    return {std::cos(angle) * radius, y, std::sin(angle) * radius};
}

} // namespace ocean
