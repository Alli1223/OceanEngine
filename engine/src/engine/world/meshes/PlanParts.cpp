#include "engine/world/meshes/PlanParts.hpp"

namespace ocean::plan_parts {

using namespace ship_plan;

void walls(Painter& b, const HullShape& hull, const Plan& plan, const WallLook& look, const std::function<bool(const Wall&)>& wanted) {
    for (const Wall& w : plan.walls) {
        if (wanted && !wanted(w)) continue;
        const HullSection s = hull.at(w.across ? w.at : 0.0f);
        const float widest = w.across ? hull.halfWidth(w.at, w.top - 0.02f) - 0.06f : 99.0f;
        const float first = std::max(w.from, -widest), last = std::min(w.to, widest);
        // Where a board ends at distance x from the centre line: behind the hull's lining
        const auto skin = [&](float x) { return !w.across ? w.bottom : s.keel + (s.rim - s.keel) * std::pow(std::min((std::abs(x) + 0.06f) / s.halfBeam, 1.0f), 1.0f / hull.fullness); };
        const auto at = [&](float along, float y, float out) { return w.across ? vec3(along, y, w.at + out) : vec3(w.at + out, y, along); };
        std::vector<float> cuts{first, last};
        for (float x = std::ceil(first / look.board) * look.board; x < last; x += look.board) cuts.push_back(x);
        for (const Door& d : w.doors) cuts.push_back(d.at - d.half), cuts.push_back(d.at + d.half);
        for (float x = widest - 0.6f; w.across && x < widest; x += 0.04f) // finer where the hull curves up
            for (const float cut : {x, -x})
                if (cut > first && cut < last) cuts.push_back(cut);
        std::ranges::sort(cuts);
        for (size_t i = 0; i + 1 < cuts.size(); ++i) {
            const float left = cuts[i], right = cuts[i + 1], mid = 0.5f * (left + right);
            if (right - left < 1e-3f || left < first - 1e-3f || right > last + 1e-3f) continue;
            float bottom = w.bottom - 0.02f;
            for (const Door& d : w.doors)
                if (std::abs(mid - d.at) < d.half) bottom = w.bottom + d.height;
            const float shade = static_cast<int>(std::floor(mid / look.board)) % 2 ? 0.94f : 1.0f;
            for (const float face : {1.0f, -1.0f}) {
                float from = bottom;
                std::vector<float> tops{w.bottom + 0.12f};
                if (look.dado > 0.0f) tops.insert(tops.end(), {w.bottom + look.dado, w.bottom + look.dado + 0.06f});
                tops.push_back(w.top - 0.02f);
                for (size_t k = 0; k < tops.size(); ++k) {
                    const float to = tops[k];
                    if (to <= from) continue;
                    const float l = std::clamp(skin(left), from, to), r = std::clamp(skin(right), from, to);
                    const bool trim = k == 0 || (look.dado > 0.0f && k == 2);
                    const vec3 c = trim ? look.trim : look.color(w, at(mid, 0.5f * (from + to), 0.0f), face);
                    const float out = face * (kWallHalf + (trim ? 0.025f : 0.0f));
                    // Seen from the side it faces, the corners run anticlockwise
                    if ((face > 0) == w.across) b.flatQuad(at(left, l, out), at(right, r, out), at(right, to, out), at(left, to, out), c * shade, kStd);
                    else b.flatQuad(at(left, l, out), at(left, to, out), at(right, to, out), at(right, r, out), c * shade, kStd);
                    from = to;
                }
            }
        }
        for (const Door& d : w.doors) { // frames
            const auto piece = [&](float along, float y, float half, float high) { b.box(at(along, y, 0.0f), w.across ? vec3(half, high, 0.12f) : vec3(0.12f, high, half), look.trim, kStd); };
            for (const float side : {1.0f, -1.0f}) piece(d.at + side * (d.half + 0.01f), w.bottom + 0.5f * d.height, 0.05f, 0.5f * d.height);
            piece(d.at, w.bottom + d.height + 0.03f, d.half + 0.10f, 0.055f);
        }
    }
}

void stairs(Painter& b, const Plan& plan, vec3 riser, vec3 tread) {
    for (const Stairs& s : plan.stairs)
        for (int i = 1; i < s.risers; ++i) {
            const vec3 p = s.step(i);
            b.box({p.x, 0.5f * (p.y + s.bottom) - 0.02f, p.z}, {s.halfWidth - 0.04f, 0.5f * (p.y - s.bottom) - 0.02f, 0.5f * s.run}, riser * (i % 2 ? 1.0f : 1.12f), kStd);
            b.box({p.x, p.y - 0.022f, p.z + 0.02f * s.direction}, {s.halfWidth, 0.022f, 0.5f * s.run + 0.02f}, tread, kStd);
        }
}

std::pair<vec3, vec3> onSkin(const HullShape& hull, float z, float y, float side, float inset) {
    const float e = 0.1f, w = hull.halfWidth(z, y), dz = (hull.halfWidth(z + e, y) - hull.halfWidth(z - e, y)) / (2 * e), dy = (hull.halfWidth(z, y + e) - hull.halfWidth(z, y - e)) / (2 * e);
    const vec3 n = glm::normalize(vec3(side, -dy, -dz));
    return {vec3(side * w, y, z) - n * inset, n};
}

namespace {
constexpr int kRound = 20;
}

void cutPortholes(Painter& b, const HullShape& hull, uint32_t shell, std::span<const Porthole> list) {
    for (const Porthole& p : list)
        for (const float side : {1.0f, -1.0f}) {
            const auto [at, n] = onSkin(hull, p.z, p.y, side, 0.06f);
            b.cutHole(shell, at, n, p.radius, 0.30f, kRound);
        }
}

void portholes(Painter& b, const HullShape& hull, std::span<const Porthole> list, vec3 frame, vec3 reveal, bool lattice) {
    for (const Porthole& p : list)
        for (const float side : {1.0f, -1.0f}) {
            const auto [out, n] = onSkin(hull, p.z, p.y, side, 0.0f);
            const vec3 across = glm::normalize(glm::cross(n, vec3(0, 1, 0))), up = glm::cross(across, n);
            const float r = p.radius, outer = 0.035f, inner = -0.16f;
            const auto rim = [&](int k, float along) { const float a = 2.0f * kPi * static_cast<float>(k) / kRound; return out + n * along + r * (across * std::cos(a) + up * std::sin(a)); };
            for (int k = 0; k < kRound; ++k) b.flatQuad(rim(k, outer), rim(k + 1, outer), rim(k + 1, inner), rim(k, inner), reveal * (k % 2 ? 1.0f : 0.88f), MeshMaterial::Lamp); // lamplight on it at night
            ring(b, out + n * outer, n, r * 1.10f, 0.045f, frame, 22);
            ring(b, out + n * inner, n, r * 1.10f, 0.040f, frame, 22);
            const vec3 pane = out - n * 0.06f;
            const auto bar = [&](glm::vec2 from, glm::vec2 to, float thick) { rod(b, pane + (across * from.x + up * from.y) * r, pane + (across * to.x + up * to.y) * r, thick, thick, frame * 0.9f, 5); };
            if (lattice) {
                for (const float d : {-0.36f, 0.36f}) {
                    const float reach = std::sqrt(1.0f - d * d);
                    bar({d, -reach}, {d, reach}, 0.012f);
                    bar({-reach, d}, {reach, d}, 0.012f);
                }
                for (const float a : {0.25f, 0.75f, 1.25f, 1.75f}) { // from the corners of the square in the middle to the rim
                    const glm::vec2 d{std::cos(a * kPi), std::sin(a * kPi)};
                    bar(d * 0.51f, d, 0.010f);
                }
            } else {
                ring(b, pane, n, r * 0.97f, 0.018f, frame * 0.9f, 22);
                bar({-1, 0}, {1, 0}, 0.011f);
                bar({0, -1}, {0, 1}, 0.011f);
            }
            const vec3 slant = glm::normalize(across * 0.55f + up), beside = glm::cross(slant, n); // a glint where the glass is
            for (const auto& [off, half, wide] : {std::tuple(0.44f, 0.20f, 0.040f), std::tuple(0.58f, 0.11f, 0.018f)}) {
                const vec3 c = pane + (up * 0.40f - across * off) * r, l = slant * half * r, w = beside * wide * r;
                b.flatQuad(c - l - w, c + l - w, c + l + w, c - l + w, vec3(0.72f, 0.84f, 0.88f), kStd);
            }
        }
}

std::function<float(float)> underRail(const HullShape& hull, float below) {
    return [&hull, below](float z) { const HullSection s = hull.at(z); return std::max(s.rim - below, s.keel + 0.01f); };
}

namespace {
// The shell is flat between its rings: where on it the lines cross them, and where they begin and end
std::vector<float> stops(const HullShape& hull, int rings, float z0, float z1) {
    const float step = (hull.zMax() - hull.zMin()) / static_cast<float>(rings);
    std::vector<float> out{z0};
    for (float z = hull.zMin(); z < z1 - 0.02f; z += step)
        if (z > z0 + 0.02f) out.push_back(z);
    out.push_back(z1);
    return out;
}
vec3 onShell(const HullShape& hull, int rings, float z, const std::function<float(float)>& y, float side, float lift) {
    const float step = (hull.zMax() - hull.zMin()) / static_cast<float>(rings), k = std::clamp(std::floor((z - hull.zMin()) / step), 0.0f, static_cast<float>(rings - 1));
    const float a = hull.zMin() + k * step, c = a + step, t = (z - a) / step;
    const auto at = [&](float zz) { const float in = std::clamp(zz, hull.zMin(), hull.zMax()); return glm::vec2(hull.halfWidth(in, std::min(y(in), hull.at(in).rim)), y(in)); };
    const glm::vec2 p = glm::mix(at(a), at(c), t);
    return {side * (p.x + lift), p.y, z};
}
} // namespace

void wale(Painter& b, const HullShape& hull, int rings, float z0, float z1, const std::function<float(float)>& y, float radius, vec3 color, MeshMaterial mat) {
    for (const float side : {1.0f, -1.0f}) {
        std::vector<vec3> line;
        for (const float z : stops(hull, rings, z0, z1)) line.push_back(onShell(hull, rings, z, y, side, 0.35f * radius));
        b.tube(line, std::vector<float>(line.size(), radius), 8, [&](int, int k) { return color * (k % 2 ? 0.94f : 1.04f); }, mat);
    }
}

void band(Painter& b, const HullShape& hull, int rings, float z0, float z1, float from, float to, float lift, vec3 color, MeshMaterial mat) {
    const std::vector<float> zs = stops(hull, rings, z0, z1);
    const auto high = underRail(hull, from), low = underRail(hull, to);
    for (const float side : {1.0f, -1.0f})
        for (size_t i = 0; i + 1 < zs.size(); ++i) {
            const vec3 p = onShell(hull, rings, zs[i], low, side, lift), q = onShell(hull, rings, zs[i], high, side, lift), r = onShell(hull, rings, zs[i + 1], high, side, lift), s = onShell(hull, rings, zs[i + 1], low, side, lift);
            if (side > 0) b.flatQuad(p, q, r, s, color, mat);
            else b.flatQuad(p, s, r, q, color, mat);
        }
}

void endPanel(Painter& b, const HullShape& hull, float z, float face, float y0, float y1, float open, float inset, vec3 color, MeshMaterial mat) {
    const float in = std::clamp(z, hull.zMin() + 1e-3f, hull.zMax() - 1e-3f), keel = hull.at(in).keel, rim = hull.at(in).rim - 1e-3f;
    std::vector<float> rows{std::max(y0, keel)};
    for (const float t : {0.0005f, 0.003f, 0.012f, 0.04f, 0.1f, 0.2f, 0.35f, 0.6f}) // it is round at the bottom
        if (const float y = keel + t * (rim - keel); y > rows.front() + 1e-4f && y < y1) rows.push_back(y);
    rows.push_back(std::min(y1, rim));
    for (size_t i = 0; i + 1 < rows.size(); ++i)
        for (const float side : {1.0f, -1.0f}) {
            const auto edge = [&](float y) { return vec3(side * std::max(hull.halfWidth(in, y) - inset, open), y, z); };
            const vec3 p{side * open, rows[i], z}, q{side * open, rows[i + 1], z}, r = edge(rows[i + 1]), t = edge(rows[i]);
            if ((side > 0) == (face < 0)) b.flatQuad(p, q, r, t, color, mat);
            else b.flatQuad(p, t, r, q, color, mat);
        }
}

void cornerPosts(Painter& b, const HullShape& hull, float z, float y0, float y1, vec3 color) {
    constexpr int kSteps = 10;
    for (const float side : {1.0f, -1.0f}) {
        std::vector<vec3> line;
        for (int i = 0; i <= kSteps; ++i) {
            const float y = glm::mix(y0, y1, static_cast<float>(i) / kSteps);
            line.push_back({side * (hull.halfWidth(z, y) - 0.13f), y, z});
        }
        b.tube(line, std::vector<float>(line.size(), 0.075f), 8, [&](int, int k) { return color * (k % 2 ? 0.94f : 1.0f); }, kStd);
    }
}

void mast(Painter& b, vec3 foot, vec3 top, float r, vec3 wood, vec3 hoops) {
    const vec3 up = top - foot;
    const auto at = [&](float t) { return foot + up * t; };
    b.tube({foot, at(0.45f), at(0.97f), top}, {r, r * 0.92f, r * 0.50f, r * 0.45f}, 12, [&](int, int k) { return wood * (k % 2 ? 0.95f : 1.05f); }, kStd);
    const float length = glm::length(up);
    for (float d = 2.8f; d < length - 1.5f; d += 2.9f) {
        const float t = d / length, wide = r * glm::mix(1.0f, 0.55f, t) * 1.12f;
        rod(b, at(t), at(t + 0.15f / length), wide, wide, hoops, 12);
    }
}

void ladderRungs(Painter& b, const BoatType& type, vec3 color) {
    for (const LadderSpec& l : type.ladders) {
        if (l.rigging) continue;
        const float side = l.foot.x > 0.0f ? 1.0f : -1.0f;
        for (float y = -1.4f; y < l.top; y += 0.36f) {
            const vec3 p{side * (type.hull.halfWidth(l.foot.z, y) + 0.09f), y, l.foot.z};
            b.box(p, {0.09f, 0.03f, 0.30f}, color, kStd);
        }
    }
}

} // namespace ocean::plan_parts
