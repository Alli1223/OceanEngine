#include "engine/world/ShoreMap.hpp"

#include "engine/world/Heightfield.hpp"

#include <glm/gtc/packing.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ocean {

namespace {
constexpr float kGravity = 9.81f;
constexpr float kMinDepth = 0.35f; // must match kSurfMinDepth in shaders/include/surf.glsl
constexpr float kFar = 1.0e4f;
} // namespace

std::vector<uint64_t> buildShoreMap(const Heightfield& hf, float seaLevel) {
    const auto n = static_cast<int>(hf.resolution);
    const float dx = hf.spacing();
    auto idx = [n](int i, int j) { return static_cast<size_t>(j) * static_cast<size_t>(n) + static_cast<size_t>(i); };
    auto bed = [&](int i, int j) { return hf.heights[idx(i, j)] - seaLevel; };

    std::vector<float> time(hf.heights.size(), kFar);
    std::vector<float> cost(hf.heights.size()); // seconds to cross one cell
    std::vector<uint8_t> fixed(hf.heights.size(), 0);
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i) {
            const float h = bed(i, j);
            cost[idx(i, j)] = dx / std::sqrt(kGravity * std::max(-h, kMinDepth));
            // Samples next to the waterline: sub-cell distance to the zero contour.
            float inv2 = 0.0f;
            auto axis = [&](int di, int dj) {
                float best = 0.0f;
                for (int s = -1; s <= 1; s += 2) {
                    const int a = i + s * di, b = j + s * dj;
                    if (a < 0 || b < 0 || a >= n || b >= n) continue;
                    const float o = bed(a, b);
                    if ((o > 0.0f) != (h > 0.0f)) best = std::max(best, std::abs(h - o) / std::max(std::abs(h), 1e-4f));
                }
                inv2 += best * best;
            };
            axis(1, 0);
            axis(0, 1);
            if (inv2 > 0.0f) {
                time[idx(i, j)] = cost[idx(i, j)] / std::sqrt(inv2);
                fixed[idx(i, j)] = 1;
            }
        }

    // Fast sweeping (Zhao 2005): Gauss-Seidel passes in the four diagonal orders.
    for (int round = 0; round < 6; ++round) {
        float change = 0.0f;
        for (int dir = 0; dir < 4; ++dir) {
            const bool flipX = (dir & 1) != 0, flipZ = (dir & 2) != 0;
            for (int jj = 0; jj < n; ++jj) {
                const int j = flipZ ? n - 1 - jj : jj;
                for (int ii = 0; ii < n; ++ii) {
                    const int i = flipX ? n - 1 - ii : ii;
                    const size_t c = idx(i, j);
                    if (fixed[c]) continue;
                    const float a = std::min(i > 0 ? time[c - 1] : kFar, i < n - 1 ? time[c + 1] : kFar);
                    const float b = std::min(j > 0 ? time[c - static_cast<size_t>(n)] : kFar,
                                             j < n - 1 ? time[c + static_cast<size_t>(n)] : kFar);
                    const float lo = std::min(a, b);
                    if (lo >= kFar) continue;
                    const float f = cost[c], d = a - b;
                    const float t = std::abs(d) >= f ? lo + f : 0.5f * (a + b + std::sqrt(2.0f * f * f - d * d));
                    if (t < time[c]) {
                        change = std::max(change, time[c] - t);
                        time[c] = t;
                    }
                }
            }
        }
        if (change < 1e-3f) break;
    }

    // Openness on a coarse grid: rays in 16 directions until they meet land.
    constexpr int kStep = 4, kRays = 16;
    const int m = (n + kStep - 1) / kStep + 1;
    std::vector<float> open(static_cast<size_t>(m) * static_cast<size_t>(m), 1.0f);
    for (int cj = 0; cj < m; ++cj)
        for (int ci = 0; ci < m; ++ci) {
            const int i = std::min(ci * kStep, n - 1), j = std::min(cj * kStep, n - 1);
            if (time[idx(i, j)] > 60.0f || bed(i, j) > 4.0f) continue; // far out at sea, or inland
            int clear = 0;
            for (int r = 0; r < kRays; ++r) {
                const float a = 6.2831853f * (static_cast<float>(r) + 0.5f) / kRays;
                const glm::vec2 dir{std::cos(a), std::sin(a)};
                bool blocked = false;
                for (float d = 12.0f; d < 320.0f && !blocked; d *= 1.3f) {
                    const int x = i + static_cast<int>(dir.x * d / dx), z = j + static_cast<int>(dir.y * d / dx);
                    if (x < 0 || z < 0 || x >= n || z >= n) break;
                    blocked = bed(x, z) > 0.0f;
                }
                clear += blocked ? 0 : 1;
            }
            open[static_cast<size_t>(cj) * static_cast<size_t>(m) + static_cast<size_t>(ci)] = static_cast<float>(clear) / kRays;
        }
    auto openAt = [&](int i, int j) {
        const float x = static_cast<float>(i) / kStep, z = static_cast<float>(j) / kStep;
        const int x0 = static_cast<int>(x), z0 = static_cast<int>(z);
        const float fx = x - static_cast<float>(x0), fz = z - static_cast<float>(z0);
        auto o = [&](int a, int b) {
            return open[static_cast<size_t>(std::min(b, m - 1)) * static_cast<size_t>(m) + static_cast<size_t>(std::min(a, m - 1))];
        };
        return std::lerp(std::lerp(o(x0, z0), o(x0 + 1, z0), fx), std::lerp(o(x0, z0 + 1), o(x0 + 1, z0 + 1), fx), fz);
    };

    std::vector<uint64_t> out(hf.heights.size());
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i) {
            const size_t c = idx(i, j);
            const float t = std::min(time[c], 1000.0f);
            out[c] = glm::packHalf4x16({hf.heights[c], bed(i, j) > 0.0f ? -t : t, openAt(i, j), 0.0f});
        }
    return out;
}

} // namespace ocean
