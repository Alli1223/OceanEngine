#include "engine/world/meshes/Decor.hpp"

namespace ocean::decor {

const Paint& paintOf(ShipStyle style) {
    static const Paint cute{
        kTeal, kSea, kCream, kWhite, kCoral, kPink, kGold, kHoney, kWalnut, kSun, kSky, kLilac, kSteel,
        kSea, kCream, kWhite, kPink, kPink, kCoral, kTeal * 1.7f,
        kCream, kGold, kCoral, kWhite, kCream, {0.42f, 0.10f, 0.08f}, {0.12f, 0.36f, 0.55f}, kWhite,
        {{{kCoral, kWhite}, {kSea, kCream}, {kSun, kWhite}, {kLilac, kCream}, {kPink, kTeal}}}, true, true, true};
    static const Paint wooden = [] {
        const vec3 oak{0.30f, 0.177f, 0.095f}, pale{0.37f, 0.226f, 0.125f}, walnut{0.150f, 0.086f, 0.046f}, brass{0.40f, 0.265f, 0.085f}, iron{0.085f, 0.087f, 0.092f};
        const vec3 navy{0.050f, 0.075f, 0.085f}, slate{0.115f, 0.155f, 0.165f}, linen{0.50f, 0.42f, 0.30f}, cotton{0.60f, 0.54f, 0.43f}, oxblood{0.150f, 0.052f, 0.040f}, clay{0.36f, 0.175f, 0.115f}, ochre{0.38f, 0.265f, 0.12f}, moss{0.13f, 0.15f, 0.075f};
        return Paint{navy, slate, linen, cotton, oxblood, clay, brass, oak, walnut, ochre, {0.36f, 0.42f, 0.42f}, {0.19f, 0.18f, 0.22f}, iron * 1.8f,
                     oak * 0.82f, pale, pale, walnut * 1.5f, oak, iron, {0.17f, 0.070f, 0.036f},
                     oak * 1.08f, walnut, walnut * 1.4f, oak, iron * 1.6f, {0.062f, 0.045f, 0.034f}, oak * 0.95f, pale,
                     {{{oxblood, oxblood * 0.78f}, {slate, slate * 0.8f}, {linen, linen * 0.84f}, {moss, moss * 0.8f}, {navy * 1.4f, slate}}}, false, false, false};
    }();
    return style == ShipStyle::Cute80s ? cute : wooden;
}
const Paint& paintOf(HousePaint style) {
    static const Paint cottage = [] { // lime wash, oak, moss and faded blue
        Paint p = paintOf(ShipStyle::Wooden);
        p.quilts = {{{{0.30f, 0.10f, 0.075f}, {0.55f, 0.46f, 0.34f}}, {{0.13f, 0.20f, 0.24f}, {0.50f, 0.46f, 0.38f}}, {{0.17f, 0.20f, 0.10f}, {0.48f, 0.42f, 0.28f}}, {{0.42f, 0.27f, 0.10f}, {0.52f, 0.44f, 0.31f}}, {{0.20f, 0.15f, 0.20f}, {0.46f, 0.40f, 0.36f}}}};
        p.teal = p.quilts[1].first, p.sea = p.quilts[1].first * 1.5f;
        p.faded = true;
        p.leather = {0.20f, 0.085f, 0.045f};
        p.coral = {0.215f, 0.072f, 0.050f};
        return p;
    }();
    static const Paint island = [] { // driftwood, straw, sea glass and terracotta
        Paint p = paintOf(ShipStyle::Wooden);
        p.honey = {0.36f, 0.218f, 0.120f};
        p.teal = {0.065f, 0.130f, 0.135f}, p.sea = {0.14f, 0.215f, 0.205f};
        p.coral = {0.27f, 0.105f, 0.065f}, p.sun = {0.42f, 0.29f, 0.12f};
        p.faded = true;
        p.panel = {0.17f, 0.27f, 0.25f};
        p.leather = {0.32f, 0.22f, 0.12f};
        p.quilts = {{{p.teal, p.white}, {p.coral, p.white}, {p.sun, p.white}, {p.sea, p.cream}, {p.coral, p.sun}}};
        return p;
    }();
    static const Paint japan = [] { // dark cedar, indigo, persimmon and undyed cotton
        Paint p = paintOf(ShipStyle::Wooden);
        p.honey = {0.27f, 0.155f, 0.086f}, p.walnut = {0.125f, 0.070f, 0.040f};
        p.teal = {0.055f, 0.085f, 0.16f}, p.sea = {0.10f, 0.16f, 0.27f}, p.sky = {0.30f, 0.37f, 0.36f};
        p.coral = {0.46f, 0.085f, 0.045f}, p.pink = {0.62f, 0.34f, 0.34f}, p.sun = {0.52f, 0.30f, 0.09f};
        p.cream = {0.62f, 0.55f, 0.42f}, p.white = {0.70f, 0.66f, 0.56f};
        p.panel = {0.23f, 0.133f, 0.075f}, p.front = {0.31f, 0.180f, 0.100f}, p.leather = p.teal * 1.4f;
        p.quilts = {{{p.sea, p.cream}, {p.coral, p.cream}, {p.pink, p.white}, {{0.16f, 0.21f, 0.10f}, p.cream}, {{0.24f, 0.15f, 0.25f}, p.white}}};
        return p;
    }();
    return style == HousePaint::Japan ? japan : style == HousePaint::Island ? island : cottage;
}

// --- Shapes

void lathe(Painter& b, vec3 base, const std::vector<glm::vec2>& profile, vec3 color, int segments, MeshMaterial mat) { // (radius, height)
    std::vector<vec3> spine;
    std::vector<float> radius;
    for (const glm::vec2& p : profile) {
        spine.push_back(base + vec3(0, p.y, 0));
        radius.push_back(p.x);
    }
    b.tube(spine, radius, segments, [&](int, int) { return color; }, mat);
}
void ball(Painter& b, vec3 c, vec3 r, vec3 color, int detail) {
    b.sphere(c, r, detail, [&](vec3) { return color; }, kStd);
}
// A box with soft, padded edges.
void cushion(Painter& b, vec3 c, vec3 half, const std::function<vec3(vec3)>& color, float squareness, int detail) {
    b.sphere(c, half, detail, color, kStd, [&](vec3 d) {
        const vec3 p = glm::pow(glm::abs(d), vec3(squareness));
        return std::pow(p.x + p.y + p.z, -1.0f / squareness);
    });
}
void cushion(Painter& b, vec3 c, vec3 half, vec3 color, float squareness, int detail) {
    cushion(b, c, half, [&](vec3) { return color; }, squareness, detail);
}
void ring(Painter& b, vec3 c, vec3 normal, float radius, float thick, vec3 color, int steps) {
    const vec3 u = anyPerpendicular(normal), v = glm::cross(normal, u);
    std::vector<vec3> spine;
    for (int i = 0; i <= steps; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(steps);
        spine.push_back(c + (u * std::cos(a) + v * std::sin(a)) * radius);
    }
    b.tube(spine, std::vector<float>(spine.size(), thick), 6, [&](int, int) { return color; }, kStd, false);
}
void disc(Painter& b, vec3 c, vec3 normal, float inner, float outer, vec3 color, MeshMaterial mat, int steps) {
    const vec3 u = anyPerpendicular(normal), v = glm::cross(normal, u);
    for (int i = 0; i < steps; ++i) {
        const float a0 = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(steps), a1 = 2.0f * kPi * static_cast<float>(i + 1) / static_cast<float>(steps);
        const vec3 p = u * std::cos(a0) + v * std::sin(a0), q = u * std::cos(a1) + v * std::sin(a1);
        b.flatQuad(c + p * inner, c + p * outer, c + q * outer, c + q * inner, color, mat);
    }
}
glm::vec2 heartCurve(float t) { // about 2 wide, centred
    const float s = std::sin(t);
    return glm::vec2(16.0f * s * s * s, 13.0f * std::cos(t) - 5.0f * std::cos(2 * t) - 2.0f * std::cos(3 * t) - std::cos(4 * t) + 2.0f) / 16.0f;
}
void heart(Painter& b, vec3 c, float size, vec3 color, vec3 right, vec3 up, float puff) {
    if (!b.c.hearts) return;
    const vec3 n = glm::normalize(glm::cross(right, up));
    constexpr int kSteps = 28;
    const std::array<glm::vec2, 4> rings{{{1.0f, 0.0f}, {0.92f, 0.6f}, {0.6f, 0.92f}, {0.0f, 1.0f}}};
    std::vector<uint32_t> id;
    for (const glm::vec2& r : rings)
        for (int i = 0; i <= kSteps; ++i) {
            const glm::vec2 h = heartCurve(2.0f * kPi * static_cast<float>(i) / kSteps) * size;
            id.push_back(b.vertex(c + (right * h.x + up * h.y) * r.x + n * (puff * size * r.y), glm::normalize((right * h.x + up * h.y) / size * r.x + n * (0.35f + r.y)), color, kStd));
        }
    for (size_t r = 0; r < 3; ++r)
        for (size_t i = 0; i < kSteps; ++i) {
            const size_t a = r * (kSteps + 1) + i, d = a + kSteps + 1;
            b.quad(id[a], id[d], id[d + 1], id[a + 1]);
        }
}
void star(Painter& b, vec3 c, float size, vec3 color, vec3 right, vec3 up) {
    const vec3 n = glm::normalize(glm::cross(right, up));
    for (int i = 0; i < 10; ++i) {
        auto p = [&](int k) {
            const float a = static_cast<float>(k) * kPi / 5.0f, r = size * (k % 2 ? 0.48f : 1.0f);
            return c + (right * std::sin(a) + up * std::cos(a)) * r;
        };
        for (const float side : {1.0f, -1.0f}) b.flatTri(p(i), p(i + 1), c + n * (0.3f * size * side), color * (i % 2 ? 0.9f : 1.05f), kStd);
    }
}
// String of little flags from a to b.
void bunting(Painter& b, vec3 from, vec3 to, float sag, int flags, float size) {
    auto at = [&](float t) { return glm::mix(from, to, t) - vec3(0, sag * 4.0f * t * (1.0f - t), 0); };
    std::vector<vec3> line;
    for (int i = 0; i <= 16; ++i) line.push_back(at(static_cast<float>(i) / 16.0f));
    b.tube(line, std::vector<float>(line.size(), 0.009f), 4, [&](int, int) { return kRope; }, kStd);
    const std::array<vec3, 5> bright{kCoral, kSun, kSea, kWhite, kPink}, faded{vec3(0.40f, 0.105f, 0.065f), vec3(0.52f, 0.34f, 0.12f), vec3(0.11f, 0.20f, 0.23f), vec3(0.62f, 0.55f, 0.42f), vec3(0.19f, 0.22f, 0.11f)};
    const std::array<vec3, 5>& colors = b.c.faded ? faded : bright;
    const float half = 0.36f / static_cast<float>(flags);
    for (int i = 0; i < flags; ++i) {
        const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(flags);
        const vec3 p = at(t - half), q = at(t + half);
        b.flatTri(p, 0.5f * (p + q) - vec3(0, size, 0), q, colors[static_cast<size_t>(i) % colors.size()], kStd);
    }
}
void cabinLantern(Painter& b, vec3 at, float ceiling) {
    b.sphere(at, {0.085f, 0.105f, 0.085f}, 2, [&](vec3) { return vec3(0.16f, 0.085f, 0.03f); }, MeshMaterial::Flame);
    for (const float y : {-0.115f, 0.105f}) lathe(b, at + vec3(0, y, 0), {{0.06f, 0.0f}, {0.095f, 0.01f}, {0.075f, 0.04f}}, b.c.gold, 12);
    for (int i = 0; i < 4; ++i) {
        const float a = (static_cast<float>(i) + 0.5f) * 0.5f * kPi;
        b.tube({at + aroundY(a, 0.075f, -0.09f), at + aroundY(a, 0.108f, 0.0f), at + aroundY(a, 0.075f, 0.11f)}, {0.009f, 0.009f, 0.009f}, 5, [&](int, int) { return b.c.gold; }, kStd);
    }
    rod(b, at + vec3(0, 0.14f, 0), {at.x, ceiling, at.z}, 0.010f, 0.010f, b.c.gold * 0.7f, 5);
}
void hoopLantern(Painter& b, vec3 at, float r, vec3 color) {
    constexpr int kHoops = 9;
    std::vector<vec3> spine;
    std::vector<float> radius;
    for (int i = 0; i <= 2 * kHoops; ++i) {
        const float v = static_cast<float>(i) / kHoops - 1.0f; // -1 to 1
        spine.push_back(at + vec3(0, 1.12f * r * v, 0));
        radius.push_back(r * std::pow(1.0f - 0.82f * std::pow(std::abs(v), 2.6f), 0.5f) * (i % 2 ? 0.965f : 1.0f));
    }
    b.tube(spine, radius, 14, [&](int i, int) { return color * (i % 2 ? 1.0f : 0.80f); }, MeshMaterial::Lantern, false, true);
    for (const float s : {-1.0f, 1.0f}) b.tube({at + vec3(0, (s * 1.16f - 0.06f) * r, 0), at + vec3(0, (s * 1.16f + 0.06f) * r, 0)}, {0.50f * r, 0.50f * r}, 12, [](int, int) { return vec3(0.030f, 0.026f, 0.024f); }, kStd, true, true);
    b.tube({at + vec3(0, 1.2f * r, 0), at + vec3(0, 1.6f * r, 0)}, {0.05f * r, 0.03f * r}, 4, [](int, int) { return vec3(0.030f, 0.026f, 0.024f); }, kStd);
    b.tube({at - vec3(0, 1.2f * r, 0), at - vec3(0, 1.75f * r, 0)}, {0.10f * r, 0.07f * r}, 5, [](int, int) { return vec3(0.42f, 0.07f, 0.045f); }, kStd); // a tassel
}
void planter(Painter& b, vec3 at, float r, vec3 color) {
    lathe(b, at, {{r * 0.68f, 0.0f}, {r * 0.92f, r * 1.25f}, {r * 1.08f, r * 1.3f}, {r * 1.08f, r * 1.55f}, {r * 0.9f, r * 1.56f}}, color);
    disc(b, at + vec3(0, r * 1.58f, 0), {0, 1, 0}, 0.0f, r * 0.9f, kDark);
}
void blossoms(Painter& b, vec3 at, float spread, int count, float size) {
    const std::array<vec3, 4> colors{kCoral, kPink, kSun, kWhite};
    for (int i = 0; i < count; ++i) {
        const float a = static_cast<float>(i) * 2.4f, r = spread * std::sqrt((static_cast<float>(i) + 0.5f) / static_cast<float>(count));
        const vec3 p = at + vec3(std::cos(a) * r, 0.7f * (spread - r) + b.rng().range(0.0f, 0.04f), std::sin(a) * r);
        ball(b, p - vec3(0, size, 0), vec3(size * 1.5f, size, size * 1.5f), kLeaf * b.rng().range(0.8f, 1.3f), 1);
        for (int k = 0; k < 5; ++k) ball(b, p + aroundY(static_cast<float>(k) * 0.4f * kPi, size * 0.62f, 0.0f), vec3(size * 0.45f, size * 0.25f, size * 0.45f), colors[static_cast<size_t>(i) % colors.size()], 0);
        ball(b, p + vec3(0, size * 0.18f, 0), vec3(size * 0.32f), kSun, 0);
    }
}
void book(Painter& b, vec3 at, vec3 half, vec3 color) {
    b.box(at, half, color, kStd);
    b.box(at + vec3(0, 0, 0.004f), {half.x * 1.02f, half.y * 0.12f, half.z}, b.c.gold, kStd);
}
void mug(Painter& b, vec3 at, vec3 color) {
    lathe(b, at, {{0.036f, 0.0f}, {0.042f, 0.02f}, {0.042f, 0.09f}}, color, 10);
    disc(b, at + vec3(0, 0.0915f, 0), {0, 1, 0}, 0.0f, 0.036f, b.c.walnut * 0.6f, kStd, 10);
    ring(b, at + vec3(0.05f, 0.045f, 0), {0, 0, 1}, 0.024f, 0.007f, color, 8);
}
void painting(Painter& b, vec3 at, float w, float h, float yaw, int picture) { // back at local z = 0
    const uint32_t first = b.vertexCount();
    b.box({0, 0, 0.02f}, {w, h, 0.02f}, b.c.gold, kStd);
    b.box({0, 0, 0.036f}, {w * 0.88f, h * 0.84f, 0.012f}, picture ? b.c.pink * 1.1f : b.c.sky, kStd);
    b.box({0, -h * 0.5f, 0.042f}, {w * 0.88f, h * 0.34f, 0.010f}, picture ? b.c.teal : b.c.sea, kStd);
    if (picture) ball(b, {0.1f * w, 0.0f, 0.045f}, {h * 0.34f, h * 0.34f, 0.012f}, b.c.sun);
    else {
        ball(b, {-w * 0.1f, -h * 0.2f, 0.045f}, {w * 0.4f, h * 0.22f, 0.012f}, b.c.sun);
        ball(b, {-w * 0.1f, h * 0.18f, 0.05f}, {w * 0.24f, h * 0.24f, 0.012f}, kLeaf);
        ball(b, {w * 0.55f, h * 0.45f, 0.045f}, {h * 0.16f, h * 0.16f, 0.010f}, b.c.white);
    }
    b.place(first, at, yaw);
}

void pot(Painter& b, vec3 at, float r, vec3 color, bool lid) {
    lathe(b, at, {{r * 0.85f, 0.0f}, {r, r * 0.25f}, {r, r * 1.1f}, {r * 1.07f, r * 1.12f}, {r * 1.07f, r * 1.2f}}, color);
    for (const float s : {1.0f, -1.0f}) ring(b, at + vec3(s * r * 1.08f, r * 0.8f, 0), {0, 1, 0}, r * 0.22f, r * 0.06f, color * 0.7f, 8);
    if (!lid) { disc(b, at + vec3(0, r * 1.21f, 0), {0, 1, 0}, 0.0f, r, kBread * 1.3f); for (int i = 0; i < 6; ++i) ball(b, at + aroundY(2.4f * static_cast<float>(i), r * 0.55f, r * 1.22f), vec3(r * 0.16f), i % 2 ? b.c.coral : kLeaf * 1.6f, 1); return; }
    lathe(b, at + vec3(0, r * 1.2f, 0), {{r, 0.0f}, {r * 0.75f, r * 0.2f}, {r * 0.1f, r * 0.27f}}, color * 1.2f);
    ball(b, at + vec3(0, r * 1.54f, 0), vec3(r * 0.13f), b.c.gold, 1);
}

// Stones in rough courses over the front, sides and top of a block.
void masonryBlock(Painter& b, vec3 c, vec3 half, vec3 stone, float course) {
    b.box(c, half, stone * 0.55f, kStd); // mortar
    for (float y = -half.y; y < half.y - 0.02f; y += course) {
        const float h = std::min(course, half.y - y);
        for (const vec3 n : {vec3(0, 0, 1), vec3(0, 0, -1), vec3(1, 0, 0), vec3(-1, 0, 0)}) {
            const float reach = n.z != 0.0f ? half.x : half.z, depth = n.z != 0.0f ? half.z : half.x;
            const vec3 along = n.z != 0.0f ? vec3(1, 0, 0) : vec3(0, 0, 1);
            for (float x = -reach; x < reach - 0.02f;) {
                float w = b.rng().range(0.16f, 0.34f);
                if (reach - x - w < 0.12f) w = reach - x;
                const vec3 at = c + n * depth + along * (x + 0.5f * w) + vec3(0, y + 0.5f * h, 0);
                // The narrow edges are lit like the front, or a lamp round the corner would pick out every one of them.
                const vec3 u = along * (0.5f * w - 0.009f), v{0, 0.5f * h - 0.009f, 0}, front = at + n * b.rng().range(0.012f, 0.032f);
                const vec3 color = jitterColor(b.rng(), stone, 0.22f);
                auto side = [&](vec3 p, vec3 q, vec3 r, vec3 t, vec3 out, vec3 tint) {
                    if (glm::dot(glm::cross(q - p, r - p), out) < 0.0f) std::swap(q, t);
                    b.quad(b.vertex(p, n, tint, kStd), b.vertex(q, n, tint, kStd), b.vertex(r, n, tint, kStd), b.vertex(t, n, tint, kStd));
                };
                side(front - u - v, front + u - v, front + u + v, front - u + v, n, color);
                for (const vec3 e : {u, -u}) side(front + e - v, front + e + v, at + e + v, at + e - v, e, color * 0.7f);
                for (const vec3 e : {v, -v}) side(front + e - u, front + e + u, at + e + u, at + e - u, e, color * 0.7f);
                x += w;
            }
        }
    }
}

namespace {

// --- Furniture. Local space: stands on y = 0, front towards +Z.

void quilt(Painter& b, vec3 c, vec3 half, vec3 one, vec3 two) {
    cushion(b, c, half, [&](vec3 d) { return (static_cast<int>(std::floor(d.x * 5.0f + 10.0f)) + static_cast<int>(std::floor(d.z * 5.0f + 10.0f))) % 2 ? one : two; }, 6.0f, 4);
}

void teddy(Painter& b, vec3 at) {
    if (!b.c.toys) return;
    const vec3 fur{0.44f, 0.24f, 0.10f};
    ball(b, at + vec3(0, 0.07f, 0), {0.065f, 0.075f, 0.06f}, fur, 1);
    ball(b, at + vec3(0, 0.185f, 0.01f), vec3(0.06f), fur, 1);
    ball(b, at + vec3(0, 0.17f, 0.062f), {0.025f, 0.02f, 0.02f}, kCream, 1);
    for (const float s : {1.0f, -1.0f}) {
        ball(b, at + vec3(s * 0.045f, 0.235f, 0), vec3(0.023f), fur, 1);
        ball(b, at + vec3(s * 0.05f, 0.02f, 0.05f), {0.026f, 0.026f, 0.04f}, fur, 1);
        ball(b, at + vec3(s * 0.022f, 0.20f, 0.062f), vec3(0.008f), kDark * 0.3f, 0);
    }
}
void captainBed(Painter& b) {
    b.box({0, 0.17f, 0}, {0.80f, 0.17f, 1.10f}, b.c.honey, kStd);
    for (const float z : {-0.55f, 0.55f}) b.box({0, 0.17f, z}, {0.82f, 0.11f, 0.42f}, b.c.walnut * 1.5f, kStd); // drawers
    for (const float z : {-0.55f, 0.55f}) for (const float x : {-0.835f, 0.835f}) ball(b, {x, 0.18f, z}, vec3(0.025f), b.c.gold, 1);
    cushion(b, {0, 0.44f, 0}, {0.78f, 0.13f, 1.07f}, b.c.white, 7.0f, 3);
    quilt(b, {0, 0.50f, 0.28f}, {0.82f, 0.13f, 0.82f}, b.c.teal, b.c.sea);
    cushion(b, {0, 0.60f, -0.44f}, {0.80f, 0.055f, 0.14f}, b.c.white, 5.0f, 3);
    for (const float x : {-0.36f, 0.36f}) cushion(b, {x, 0.64f, -0.80f}, {0.31f, 0.11f, 0.21f}, b.c.cream * 1.05f, 3.0f, 3);
    heart(b, {0, 0.71f, -0.60f}, 0.13f, b.c.coral, {1, 0, 0}, {0, 0.75f, -0.66f}, 0.5f);
    // Head board with a scalloped top, and a canopy on four posts
    b.box({0, 0.75f, -1.07f}, {0.80f, 0.42f, 0.035f}, b.c.honey * 1.1f, kStd);
    for (const float x : {-0.5f, 0.0f, 0.5f}) lathe(b, {x, 0, 0}, {{0.001f, 0.0f}, {0.0011f, 0.01f}}, b.c.honey), b.sphere({x, 1.17f, -1.07f}, {0.27f, 0.16f, 0.04f}, 2, [&](vec3) { return b.c.honey * 1.1f; }, kStd);
    heart(b, {0, 1.06f, -1.03f}, 0.14f, b.c.gold);
    for (const float x : {-0.76f, 0.76f})
        for (const float z : {-1.06f, 1.06f}) {
            lathe(b, {x, 0, z}, {{0.05f, 0.0f}, {0.05f, 0.5f}, {0.032f, 0.6f}, {0.032f, 1.95f}}, b.c.honey, 8);
            ball(b, {x, 2.0f, z}, vec3(0.055f), b.c.gold, 1);
        }
    b.box({0, 1.93f, 0}, {0.80f, 0.025f, 1.10f}, b.c.teal, kStd);
    for (int i = 0; i < 11; ++i) // valance
        for (const float x : {-0.80f, 0.80f}) ball(b, {x, 1.87f, -1.0f + 0.2f * static_cast<float>(i)}, {0.02f, 0.10f, 0.11f}, i % 2 ? b.c.cream : b.c.sea, 1);
    for (const float x : {-0.76f, 0.76f}) for (const float z : {-1.0f, 1.0f})
        b.tube({{x, 1.9f, z}, {x, 1.4f, z * 0.96f}, {x, 1.05f, z}, {x, 0.68f, z * 0.97f}}, {0.11f, 0.085f, 0.045f, 0.09f}, 8, [&](int, int k) { return k % 2 ? b.c.sea : b.c.sea * 0.85f; }, kStd);
}
void bunk(Painter& b, int variant) { // two berths, head at -X
    for (const float x : {-0.95f, 0.95f})
        for (const float z : {-0.38f, 0.38f}) {
            lathe(b, {x, 0, z}, {{0.045f, 0.0f}, {0.04f, 0.9f}, {0.045f, 1.72f}}, b.c.honey, 8);
            ball(b, {x, 1.75f, z}, vec3(0.055f), b.c.gold, 1);
        }
    for (int level = 0; level < 2; ++level) {
        const float y = level ? 1.18f : 0.30f;
        const auto& [one, two] = b.c.quilts[static_cast<size_t>(variant * 2 + level) % b.c.quilts.size()];
        b.box({0, y, 0}, {0.97f, 0.055f, 0.40f}, b.c.honey, kStd);
        b.box({0, y + 0.10f, 0.395f}, {0.55f, 0.06f, 0.022f}, b.c.honey * 1.2f, kStd);
        heart(b, {0, y + 0.03f, 0.40f}, 0.055f, b.c.coral);
        for (const float x : {-0.95f, 0.95f}) b.box({x, y + 0.24f, 0}, {0.025f, 0.16f, 0.37f}, b.c.honey * 1.15f, kStd);
        cushion(b, {0, y + 0.12f, 0}, {0.92f, 0.08f, 0.36f}, b.c.white, 7.0f);
        quilt(b, {0.20f, y + 0.16f, 0}, {0.72f, 0.085f, 0.385f}, one, two);
        cushion(b, {-0.68f, y + 0.24f, 0}, {0.19f, 0.075f, 0.27f}, b.c.cream * 1.08f, 3.0f);
    }
    for (int i = 0; i < 4; ++i) rod(b, {0.68f, 0.42f + 0.22f * static_cast<float>(i), 0.44f}, {0.92f, 0.42f + 0.22f * static_cast<float>(i), 0.44f}, 0.016f, 0.016f, b.c.honey * 1.2f); // ladder
    for (const float x : {0.68f, 0.92f}) rod(b, {x, 0.02f, 0.44f}, {x, 1.42f, 0.44f}, 0.02f, 0.02f, b.c.honey);
    if (variant == 0 || variant == 3) teddy(b, {-0.40f, 1.40f, 0.05f});
    if (variant == 1) for (int i = 0; i < 3; ++i) book(b, {-0.38f, 0.56f + 0.035f * static_cast<float>(i), 0.12f}, {0.09f, 0.016f, 0.065f}, b.c.quilts[static_cast<size_t>(i)].first);
}
void hammock(Painter& b, int variant) { // slung fore and aft
    const auto& [one, two] = b.c.quilts[static_cast<size_t>(variant) % b.c.quilts.size()];
    constexpr int kLong = 14, kWide = 8;
    auto at = [&](int i, int k) {
        const float t = static_cast<float>(i) / kLong * 2.0f - 1.0f, u = static_cast<float>(k) / kWide * 2.0f - 1.0f, open = std::sqrt(std::max(1.0f - t * t * 0.96f, 0.0f));
        return vec3(0.34f * u * open, 0.62f + 0.62f * t * t + 0.22f * u * u * open, t * 0.92f);
    };
    for (int i = 0; i < kLong; ++i)
        for (int k = 0; k < kWide; ++k) b.flatQuad(at(i, k), at(i + 1, k), at(i + 1, k + 1), at(i, k + 1), k % 2 ? one : two, kStd);
    for (const float s : {1.0f, -1.0f}) rod(b, {0, 1.24f, s * 0.90f}, {0, 2.2f, s * 1.45f}, 0.018f, 0.018f, kRope);
    cushion(b, {0, 0.98f, -0.55f}, {0.20f, 0.075f, 0.15f}, b.c.white, 3.0f);
    teddy(b, {0.0f, 0.70f, 0.05f});
}
void seaChest(Painter& b, int variant) {
    const vec3 wood = variant ? b.c.teal * 1.2f : b.c.honey;
    b.box({0, 0.17f, 0}, {0.42f, 0.17f, 0.27f}, wood, kStd);
    b.sphere({0, 0.35f, 0}, {0.42f, 0.20f, 0.27f}, 3, [&](vec3) { return wood * 1.15f; }, kStd, [&](vec3 d) {
        const float round = std::hypot(d.y, d.z);
        return d.y < 0.0f ? 0.3f : 1.0f / std::max(std::abs(d.x), round); // half a drum
    });
    for (const float x : {-0.28f, 0.28f}) {
        b.box({x, 0.18f, 0}, {0.035f, 0.18f, 0.285f}, b.c.gold, kStd);
        std::vector<vec3> arch;
        for (int i = 0; i <= 8; ++i) arch.emplace_back(x, 0.35f + 0.205f * std::sin(static_cast<float>(i) * kPi / 8.0f), 0.275f * std::cos(static_cast<float>(i) * kPi / 8.0f));
        b.tube(arch, std::vector<float>(arch.size(), 0.026f), 6, [&](int, int) { return b.c.gold; }, kStd);
    }
    if (!b.c.hearts) b.box({0, 0.32f, 0.285f}, {0.05f, 0.065f, 0.015f}, b.c.gold, kStd);
    heart(b, {0, 0.32f, 0.275f}, 0.062f, b.c.gold);
}
void chair(Painter& b) {
    for (const float x : {-0.18f, 0.18f}) for (const float z : {-0.18f, 0.18f}) lathe(b, {x, 0, z}, {{0.022f, 0.0f}, {0.03f, 0.42f}}, b.c.honey, 7);
    b.box({0, 0.43f, 0}, {0.24f, 0.025f, 0.24f}, b.c.honey, kStd);
    cushion(b, {0, 0.49f, 0}, {0.21f, 0.05f, 0.21f}, b.c.coral, 4.0f);
    for (const float x : {-0.20f, 0.20f}) lathe(b, {x, 0.43f, -0.21f}, {{0.026f, 0.0f}, {0.022f, 0.52f}}, b.c.honey, 7);
    b.sphere({0, 0.85f, -0.21f}, {0.25f, 0.17f, 0.03f}, 2, [&](vec3) { return b.c.honey * 1.15f; }, kStd);
    heart(b, {0, 0.84f, -0.185f}, 0.07f, b.c.coral);
}
void stool(Painter& b, int variant) {
    if (variant) { // a low bench for one, with a cushion
        b.box({0, 0.375f, 0}, {0.19f, 0.022f, 0.17f}, b.c.honey * 1.2f, kStd);
        for (const float x : {-0.15f, 0.15f}) b.box({x, 0.18f, 0}, {0.018f, 0.18f, 0.145f}, b.c.honey, kStd);
        b.box({0, 0.20f, 0}, {0.14f, 0.022f, 0.016f}, b.c.honey * 0.9f, kStd);
        cushion(b, {0, 0.425f, 0}, {0.185f, 0.042f, 0.170f}, variant % 2 ? b.c.sea : b.c.coral, 4.5f, 3);
        return;
    }
    for (int i = 0; i < 3; ++i) rod(b, aroundY(2.1f * static_cast<float>(i), 0.17f, 0.0f), aroundY(2.1f * static_cast<float>(i), 0.10f, 0.42f), 0.022f, 0.028f, b.c.honey);
    lathe(b, {0, 0.40f, 0}, {{0.17f, 0.0f}, {0.19f, 0.03f}, {0.18f, 0.06f}}, b.c.honey * 1.15f);
}
void armChair(Painter& b) {
    const vec3 cloth = b.c.leather;
    cushion(b, {0, 0.22f, 0.02f}, {0.38f, 0.15f, 0.36f}, cloth);
    cushion(b, {0, 0.41f, 0.06f}, {0.27f, 0.08f, 0.30f}, b.c.sun, 4.0f);
    cushion(b, {0, 0.66f, -0.27f}, {0.36f, 0.44f, 0.12f}, cloth, 3.2f, 3);
    for (const float x : {-0.35f, 0.35f}) cushion(b, {x, 0.42f, 0.02f}, {0.095f, 0.21f, 0.35f}, cloth * 1.1f, 3.5f, 3);
    heart(b, {0, 0.60f, -0.12f}, 0.17f, b.c.pink, {1, 0, 0}, {0, 0.95f, -0.3f}, 0.55f);
    for (const float x : {-0.28f, 0.28f}) for (const float z : {-0.25f, 0.30f}) ball(b, {x, 0.04f, z}, vec3(0.045f), b.c.walnut, 1);
}
void lacquerTable(Painter& b) { // with a pot of green tea
    b.box({0, 0.59f, 0}, {0.42f, 0.024f, 0.36f}, vec3(0.110f, 0.034f, 0.024f), MeshMaterial::Metal);
    b.box({0, 0.545f, 0}, {0.37f, 0.026f, 0.31f}, vec3(0.085f, 0.028f, 0.020f), kStd);
    for (const float x : {-0.33f, 0.33f}) for (const float z : {-0.27f, 0.27f}) b.box({x, 0.27f, z}, {0.026f, 0.27f, 0.026f}, vec3(0.085f, 0.028f, 0.020f), kStd);
    b.box({0, 0.622f, 0}, {0.25f, 0.008f, 0.17f}, b.c.honey * 1.6f, kStd); // a tray
    const vec3 iron{0.055f, 0.060f, 0.062f}, glaze{0.24f, 0.33f, 0.25f};
    lathe(b, {-0.10f, 0.630f, 0}, {{0.055f, 0.0f}, {0.088f, 0.035f}, {0.090f, 0.070f}, {0.055f, 0.105f}, {0.018f, 0.112f}, {0.020f, 0.130f}}, iron, 16);
    rod(b, {-0.02f, 0.690f, 0}, {0.035f, 0.735f, 0}, 0.016f, 0.010f, iron, 7);
    std::vector<vec3> grip;
    for (int i = 0; i <= 8; ++i) { const float a = kPi * static_cast<float>(i) / 8.0f; grip.push_back(vec3(-0.10f, 0.705f, 0) + vec3(0.078f * std::cos(a), 0.095f * std::sin(a), 0)); }
    b.tube(grip, std::vector<float>(grip.size(), 0.007f), 5, [&](int, int) { return b.c.sun; }, kStd);
    for (const vec3 p : {vec3(0.11f, 0.630f, 0.08f), vec3(0.14f, 0.630f, -0.06f)}) {
        lathe(b, p, {{0.022f, 0.0f}, {0.032f, 0.020f}, {0.036f, 0.055f}, {0.030f, 0.055f}, {0.028f, 0.045f}}, glaze, 12);
        disc(b, p + vec3(0, 0.046f, 0), {0, 1, 0}, 0.0f, 0.030f, {0.22f, 0.30f, 0.06f}, kStd, 12);
    }
    lathe(b, {0.27f, 0.614f, 0.22f}, {{0.055f, 0.0f}, {0.060f, 0.010f}}, b.c.white, 14); // dumplings: pink, white and green
    for (int i = 0; i < 3; ++i) ball(b, {0.235f + 0.034f * static_cast<float>(i), 0.642f, 0.22f}, vec3(0.020f), i == 0 ? vec3(0.74f, 0.36f, 0.42f) : i == 1 ? b.c.white * 1.1f : vec3(0.36f, 0.46f, 0.18f), 2);
}
void teaTable(Painter& b, int variant) {
    if (variant == 2) return lacquerTable(b);
    lathe(b, {0, 0, 0}, {{0.24f, 0.0f}, {0.22f, 0.04f}, {0.05f, 0.10f}, {0.07f, 0.30f}, {0.05f, 0.54f}, {0.16f, 0.575f}}, b.c.honey);
    lathe(b, {0, 0.575f, 0}, {{0.36f, 0.0f}, {0.40f, 0.015f}, {0.40f, 0.045f}}, b.c.honey * 1.2f, 24);
    disc(b, {0, 0.6225f, 0}, {0, 1, 0}, 0.0f, 0.24f, variant ? b.c.coral : b.c.white);
    disc(b, {0, 0.6215f, 0}, {0, 1, 0}, 0.24f, 0.29f, variant ? b.c.white : b.c.pink);
    if (variant) { // a game of cards and dice
        for (int i = 0; i < 7; ++i) {
            const float a = static_cast<float>(i) * 0.9f;
            b.box({0.22f * std::cos(a), 0.627f + 0.001f * static_cast<float>(i), 0.22f * std::sin(a)}, {0.035f, 0.002f, 0.05f}, i % 3 ? b.c.white : b.c.sky, kStd, {std::cos(a * 2), 0, std::sin(a * 2)});
        }
        for (const float x : {-0.03f, 0.04f}) b.box({x, 0.642f, x * 0.8f}, vec3(0.018f), b.c.white, kStd, {1, 0, x * 9.0f});
        mug(b, {-0.25f, 0.623f, 0.12f}, b.c.sea);
        mug(b, {0.27f, 0.623f, -0.12f}, b.c.sun);
    } else { // tea and cake
        ball(b, {0.02f, 0.70f, -0.08f}, {0.095f, 0.080f, 0.095f}, b.c.sky);
        lathe(b, {0.02f, 0.76f, -0.08f}, {{0.055f, 0.0f}, {0.03f, 0.03f}, {0.012f, 0.035f}, {0.016f, 0.06f}}, b.c.sky * 0.8f, 10);
        rod(b, {0.10f, 0.69f, -0.08f}, {0.19f, 0.76f, -0.08f}, 0.022f, 0.012f, b.c.sky);
        ring(b, {-0.10f, 0.705f, -0.08f}, {0, 0, 1}, 0.042f, 0.010f, b.c.sky * 0.8f, 10);
        for (const float x : {-0.22f, 0.20f}) mug(b, {x, 0.623f, 0.10f}, x > 0 ? b.c.pink : b.c.sun);
        lathe(b, {-0.02f, 0.623f, 0.19f}, {{0.075f, 0.0f}, {0.08f, 0.01f}}, b.c.white);
        lathe(b, {-0.02f, 0.633f, 0.19f}, {{0.055f, 0.0f}, {0.055f, 0.045f}, {0.057f, 0.046f}, {0.05f, 0.065f}}, b.c.pink, 12);
        ball(b, {-0.02f, 0.71f, 0.19f}, vec3(0.016f), b.c.coral, 1);
    }
}
void desk(Painter& b) {
    for (const float x : {-0.66f, 0.66f}) {
        b.box({x, 0.36f, 0}, {0.22f, 0.36f, 0.38f}, b.c.honey, kStd);
        for (const float y : {0.16f, 0.38f, 0.60f}) {
            b.box({x, y, -0.385f}, {0.18f, 0.09f, 0.012f}, b.c.honey * 1.3f, kStd);
            ball(b, {x, y, -0.41f}, vec3(0.018f), b.c.gold, 1);
        }
        heart(b, {x, 0.36f, 0.382f}, 0.12f, b.c.honey * 1.35f);
    }
    b.box({0, 0.76f, 0}, {0.92f, 0.035f, 0.43f}, b.c.walnut * 1.5f, kStd);
    b.box({0, 0.797f, 0}, {0.80f, 0.003f, 0.34f}, b.c.teal * 1.3f, kStd);
    b.box({-0.05f, 0.803f, -0.02f}, {0.34f, 0.003f, 0.23f}, b.c.cream, kStd); // chart with an island and a dotted course
    ball(b, {0.08f, 0.804f, 0.05f}, {0.085f, 0.006f, 0.06f}, kLeaf);
    ball(b, {-0.22f, 0.804f, -0.12f}, {0.05f, 0.006f, 0.04f}, kLeaf);
    for (int i = 0; i < 7; ++i) ball(b, {-0.19f + 0.035f * static_cast<float>(i), 0.807f, -0.09f + 0.015f * static_cast<float>(i)}, vec3(0.006f), b.c.coral, 0);
    for (const float x : {-0.40f, 0.30f}) rod(b, {x, 0.815f, -0.26f}, {x, 0.815f, 0.22f}, 0.022f, 0.022f, b.c.cream * 0.9f, 8);
    book(b, {0.60f, 0.825f, 0.10f}, {0.13f, 0.024f, 0.09f}, b.c.coral);
    book(b, {0.61f, 0.872f, 0.10f}, {0.11f, 0.022f, 0.08f}, b.c.sea);
    lathe(b, {0.52f, 0.80f, -0.18f}, {{0.04f, 0.0f}, {0.045f, 0.04f}, {0.02f, 0.06f}}, kDark, 10); // ink and quill
    b.tube({{0.52f, 0.84f, -0.18f}, {0.56f, 0.98f, -0.16f}, {0.64f, 1.08f, -0.13f}}, {0.004f, 0.022f, 0.004f}, 5, [&](int, int) { return b.c.white; }, kStd);
    lathe(b, {-0.66f, 0.80f, 0.12f}, {{0.075f, 0.0f}, {0.07f, 0.015f}, {0.015f, 0.03f}, {0.015f, 0.08f}, {0.035f, 0.085f}}, b.c.gold, 10); // candle
    rod(b, {-0.66f, 0.88f, 0.12f}, {-0.66f, 1.02f, 0.12f}, 0.022f, 0.021f, b.c.white, 8);
    ball(b, {-0.66f, 1.02f, 0.12f}, vec3(0.012f), kDark, 0);
    b.sphere({-0.66f, 1.055f, 0.12f}, {0.013f, 0.032f, 0.013f}, 1, [&](vec3) { return vec3(0.3f, 0.15f, 0.04f); }, MeshMaterial::Flame);
}
void bookshelf(Painter& b) {
    const vec3 leaf = b.c.toys ? kLeaf : b.c.quilts[3].first;
    b.box({0, 0.95f, -0.16f}, {0.65f, 0.95f, 0.02f}, b.c.walnut * 1.4f, kStd);
    for (const float x : {-0.63f, 0.63f}) b.box({x, 0.95f, 0}, {0.028f, 0.95f, 0.18f}, b.c.honey, kStd);
    const std::array<vec3, 7> colors{b.c.coral, b.c.teal * 1.4f, b.c.sun, b.c.sea, b.c.lilac, b.c.pink, leaf};
    for (int s = 0; s < 5; ++s) {
        const float y = 0.05f + 0.45f * static_cast<float>(s);
        b.box({0, y, 0}, {0.62f, 0.025f, 0.18f}, b.c.honey * 1.15f, kStd);
        if (s == 4) break;
        float x = -0.56f;
        const float end = s == 1 ? 0.10f : s == 2 ? 0.32f : 0.50f;
        while (x < end) {
            const float w = b.rng().range(0.022f, 0.042f), h = b.rng().range(0.11f, 0.175f);
            book(b, {x + w, y + 0.025f + h, 0.0f}, {w - 0.002f, h, 0.12f}, colors[static_cast<size_t>(b.rng().range(0.0f, 6.99f))]);
            x += 2.0f * w;
        }
        if (s == 1) { // ship in a bottle
            b.sphere({0.36f, y + 0.11f, 0.02f}, {0.17f, 0.085f, 0.085f}, 2, [&](vec3 d) { return d.y < -0.2f ? b.c.sea : b.c.sky * 1.3f; }, kStd);
            rod(b, {0.20f, y + 0.11f, 0.02f}, {0.13f, y + 0.11f, 0.02f}, 0.03f, 0.03f, b.c.sky);
        }
        if (s == 2) { planter(b, {0.46f, y + 0.025f, 0.02f}, 0.065f, b.c.pink); blossoms(b, {0.46f, y + 0.18f, 0.02f}, 0.07f, 6, 0.032f); }
    }
    ball(b, {-0.35f, 1.98f, 0}, {0.10f, 0.10f, 0.10f}, b.c.pink * 1.1f); // a shell and a starfish on top
    star(b, {0.25f, 1.98f, 0.0f}, 0.12f, b.c.sun);
}
void globe(Painter& b) {
    const vec3 leaf = b.c.toys ? kLeaf : b.c.quilts[3].first;
    for (int i = 0; i < 3; ++i) rod(b, aroundY(2.1f * static_cast<float>(i), 0.23f, 0.0f), aroundY(2.1f * static_cast<float>(i), 0.05f, 0.42f), 0.022f, 0.028f, b.c.walnut * 1.5f);
    lathe(b, {0, 0.40f, 0}, {{0.06f, 0.0f}, {0.025f, 0.08f}, {0.025f, 0.24f}}, b.c.gold, 10);
    b.sphere({0, 0.86f, 0}, vec3(0.23f), 4, [&](vec3 d) {
        const float land = std::sin(4.1f * d.x + 1.0f) * std::cos(3.7f * d.z) + 0.7f * std::sin(5.3f * d.y + 2.0f * d.x);
        return std::abs(d.y) > 0.88f ? b.c.white : land > 0.55f ? leaf * 1.4f : land > 0.40f ? b.c.sun : b.c.sea;
    }, kStd);
    ring(b, {0, 0.86f, 0}, glm::normalize(vec3(1, 0.35f, 0)), 0.255f, 0.012f, b.c.gold, 28);
}
void rug(Painter& b, int variant) {
    const float y = 0.012f;
    if (variant < 3) {
        const float size = variant == 0 ? 1.15f : variant == 1 ? 0.55f : 0.48f;
        const std::array<std::array<vec3, 4>, 3> colors{{{b.c.coral, b.c.cream, b.c.teal * 1.4f, b.c.sun}, {b.c.pink, b.c.white, b.c.pink, b.c.white}, {b.c.sea, b.c.white, b.c.sky, b.c.white}}};
        for (int i = 0; i < 4; ++i) disc(b, {0, y, 0}, {0, 1, 0}, size * (0.75f - 0.25f * static_cast<float>(i)), size * (1.0f - 0.25f * static_cast<float>(i)), colors[static_cast<size_t>(variant)][static_cast<size_t>(i)], kStd, 32);
        for (int i = 0; i < 28 && variant == 0; ++i) ball(b, aroundY(2.0f * kPi * static_cast<float>(i) / 28.0f, size + 0.04f, y), {0.05f, 0.014f, 0.05f}, i % 2 ? b.c.sun : b.c.coral, 1);
        return;
    }
    const float w = variant == 3 ? 0.9f : 1.55f, l = variant == 3 ? 0.55f : 1.15f;
    b.box({0, y * 0.5f, 0}, {w, y * 0.5f, l}, b.c.teal * 1.4f, kStd);
    b.box({0, y * 0.5f + 0.003f, 0}, {w - 0.09f, y * 0.5f, l - 0.09f}, b.c.sun, kStd);
    b.box({0, y * 0.5f + 0.006f, 0}, {w - 0.13f, y * 0.5f, l - 0.13f}, b.c.coral, kStd);
    for (int i = -2; i <= 2; ++i) star(b, {0.3f * static_cast<float>(i) * w, y + 0.004f, 0}, 0.13f, b.c.cream, {1, 0, 0}, {0, 0.02f, -1});
    for (int i = 0; i < 18; ++i) for (const float s : {1.0f, -1.0f}) b.box({s * (w + 0.04f), 0.005f, l * (static_cast<float>(i) / 8.5f - 1.0f)}, {0.05f, 0.005f, 0.016f}, b.c.cream, kStd);
}
void plant(Painter& b, int variant) {
    if (variant == 2) { planter(b, {0, 0, 0}, 0.22f, b.c.coral); blossoms(b, {0, 0.40f, 0}, 0.24f, 14, 0.065f); return; }
    planter(b, {0, 0, 0}, 0.18f, variant ? b.c.pink : b.c.sun);
    if (variant == 1) { // cactus with a flower
        cushion(b, {0, 0.52f, 0}, {0.10f, 0.27f, 0.10f}, [&](vec3 d) { return kLeaf * (std::sin(std::atan2(d.x, d.z) * 9.0f) > 0 ? 1.5f : 1.1f); }, 2.6f);
        for (const float s : {1.0f, -1.0f}) {
            b.tube({{s * 0.07f, 0.48f + 0.06f * s, 0}, {s * 0.17f, 0.50f + 0.06f * s, 0}, {s * 0.19f, 0.62f + 0.06f * s, 0}}, {0.045f, 0.05f, 0.045f}, 9, [&](int, int) { return kLeaf * 1.3f; }, kStd);
            ball(b, {s * 0.19f, 0.625f + 0.06f * s, 0}, vec3(0.045f), kLeaf * 1.3f, 1);
        }
        blossoms(b, {0, 0.79f, 0}, 0.03f, 2, 0.05f);
        return;
    }
    for (int i = 0; i < 9; ++i) { // broad leaves
        const float a = 2.4f * static_cast<float>(i), lean = 0.10f + 0.026f * static_cast<float>(i), top = 0.95f - 0.055f * static_cast<float>(i);
        const vec3 tip = aroundY(a, lean + 0.05f, top), side = aroundY(a + 0.5f * kPi);
        rod(b, {0, 0.28f, 0}, tip, 0.010f, 0.007f, kLeaf, 4);
        for (const float s : {1.0f, -1.0f}) b.flatQuad(tip - aroundY(a, 0.04f, 0.05f), tip + side * (0.07f * s) + vec3(0, 0.02f, 0), tip + aroundY(a, 0.16f, -0.02f), tip + aroundY(a, 0.05f), kLeaf * (s > 0 ? 1.5f : 1.2f), kStd);
    }
}
void cat(Painter& b, int variant) { // curled up asleep
    const vec3 fur = variant == 0 ? vec3(0.72f, 0.30f, 0.07f) : variant == 1 ? vec3(0.30f, 0.31f, 0.34f) : vec3(0.035f), pale = variant == 2 ? kWhite : fur * 1.3f;
    b.sphere({0, 0.095f, 0}, {0.20f, 0.10f, 0.155f}, 3, [&](vec3 d) { return variant != 2 && std::sin(d.x * 16.0f) > 0.55f && d.y > 0.1f ? fur * 0.65f : fur; }, kStd);
    const vec3 head{0.135f, 0.115f, 0.115f};
    ball(b, head, {0.085f, 0.074f, 0.078f}, fur);
    ball(b, head + vec3(0.0f, -0.018f, 0.062f), {0.036f, 0.026f, 0.026f}, pale, 1);
    ball(b, head + vec3(0, -0.004f, 0.088f), vec3(0.008f), kPink, 0);
    for (const float s : {1.0f, -1.0f}) {
        b.cone(head + vec3(s * 0.048f, 0.05f, 0), head + vec3(s * 0.062f, 0.115f, 0), 0.032f, 4, fur * 0.9f, kStd);
        b.box(head + vec3(s * 0.034f, 0.014f, 0.071f), {0.015f, 0.004f, 0.004f}, kDark * 0.4f, kStd, {1, s * 0.3f, 0}); // closed eyes
    }
    std::vector<vec3> tail;
    for (int i = 0; i <= 9; ++i) tail.push_back(vec3(-0.02f, 0.035f, 0.02f) + aroundY(3.4f - 0.24f * static_cast<float>(i), 0.20f));
    b.tube(tail, std::vector<float>(tail.size(), 0.028f), 7, [&](int r, int) { return r > 7 ? pale : fur; }, kStd);
}
void stove(Painter& b) {
    b.box({0, 0.50f, -0.02f}, {0.64f, 0.38f, 0.40f}, b.c.stove, kStd);
    for (const float x : {-0.56f, 0.56f}) for (const float z : {-0.34f, 0.32f}) lathe(b, {x, 0, z}, {{0.035f, 0.0f}, {0.055f, 0.13f}}, kIron * 2.0f, 8);
    b.box({0, 0.90f, 0}, {0.68f, 0.035f, 0.45f}, kIron * 2.0f, kStd);
    for (const float x : {-0.31f, 0.31f}) { // two doors: fire and oven
        b.box({x, 0.50f, 0.39f}, {0.26f, 0.24f, 0.025f}, b.c.stove * 0.75f, kStd);
        ring(b, {x, 0.50f, 0.418f}, {0, 0, 1}, 0.15f, 0.018f, b.c.gold);
        if (x < 0) disc(b, {x, 0.50f, 0.419f}, {0, 0, 1}, 0.0f, 0.145f, {0.14f, 0.040f, 0.006f}, MeshMaterial::Flame);
        else disc(b, {x, 0.50f, 0.419f}, {0, 0, 1}, 0.0f, 0.145f, kDark * 0.7f);
        rod(b, {x - 0.14f, 0.70f, 0.44f}, {x + 0.14f, 0.70f, 0.44f}, 0.014f, 0.014f, b.c.gold);
    }
    heart(b, {0, 0.80f, 0.385f}, 0.05f, b.c.gold);
    pot(b, {-0.30f, 0.935f, 0.08f}, 0.18f, b.c.sea, false);
    rod(b, {-0.34f, 1.10f, 0.10f}, {-0.20f, 1.42f, 0.02f}, 0.012f, 0.016f, b.c.honey); // spoon
    ball(b, {0.32f, 1.05f, 0.05f}, {0.15f, 0.12f, 0.15f}, b.c.sun); // kettle
    rod(b, {0.44f, 1.04f, 0.05f}, {0.55f, 1.14f, 0.05f}, 0.03f, 0.016f, b.c.sun);
    ring(b, {0.32f, 1.17f, 0.05f}, {0, 0, 1}, 0.10f, 0.012f, b.c.walnut, 14);
    lathe(b, {0, 0.93f, -0.30f}, {{0.13f, 0.0f}, {0.085f, 0.08f}, {0.085f, 0.7f}, {0.11f, 0.71f}, {0.11f, 0.77f}, {0.085f, 0.78f}, {0.085f, 1.30f}}, kIron * 2.2f, 12); // chimney
}
void bread(Painter& b, vec3 at) {
    ball(b, at + vec3(0, 0.045f, 0), {0.15f, 0.06f, 0.075f}, kBread);
    for (const float x : {-0.07f, 0.0f, 0.07f}) b.box(at + vec3(x, 0.10f, 0), {0.010f, 0.006f, 0.045f}, kCream, kStd, {1, 0, 0.5f});
}
void plate(Painter& b, vec3 at, vec3 color) {
    lathe(b, at, {{0.08f, 0.0f}, {0.115f, 0.014f}, {0.108f, 0.016f}}, b.c.white, 18);
    disc(b, at + vec3(0, 0.0175f, 0), {0, 1, 0}, 0.075f, 0.095f, color, kStd, 18);
}
void counter(Painter& b, int variant) {
    b.box({0, 0.42f, -0.01f}, {0.88f, 0.42f, 0.28f}, b.c.panel * 1.15f, kStd);
    b.box({0, 0.87f, 0}, {0.92f, 0.03f, 0.32f}, b.c.honey * 1.35f, kStd);
    for (const float x : {-0.58f, 0.0f, 0.58f}) {
        b.box({x, 0.36f, 0.275f}, {0.25f, 0.28f, 0.015f}, b.c.front, kStd);
        b.box({x, 0.74f, 0.275f}, {0.25f, 0.065f, 0.015f}, b.c.front, kStd);
        ball(b, {x, 0.74f, 0.30f}, vec3(0.018f), b.c.gold, 1);
        heart(b, {x, 0.40f, 0.288f}, 0.075f, b.c.sea);
    }
    if (variant == 0) { // baking
        b.box({-0.35f, 0.915f, 0.05f}, {0.26f, 0.014f, 0.17f}, b.c.honey * 0.9f, kStd);
        bread(b, {-0.40f, 0.93f, 0.02f});
        b.box({-0.16f, 0.935f, 0.08f}, {0.09f, 0.004f, 0.018f}, b.c.steel * 2.0f, kStd);
        for (int i = 0; i < 3; ++i) lathe(b, {0.18f + 0.20f * static_cast<float>(i), 0.90f, -0.10f}, {{0.07f - 0.008f * static_cast<float>(i), 0.0f}, {0.075f - 0.008f * static_cast<float>(i), 0.17f - 0.02f * static_cast<float>(i)}, {0.045f, 0.19f - 0.02f * static_cast<float>(i)}, {0.05f, 0.22f - 0.02f * static_cast<float>(i)}}, i == 0 ? b.c.coral : i == 1 ? b.c.sun : b.c.pink);
        rod(b, {0.20f, 0.93f, 0.17f}, {0.58f, 0.93f, 0.13f}, 0.032f, 0.032f, b.c.honey, 9); // rolling pin
    } else { // washing up, and a cake
        lathe(b, {-0.45f, 0.885f, 0.02f}, {{0.22f, 0.0f}, {0.25f, 0.10f}, {0.22f, 0.105f}}, b.c.white, 20);
        disc(b, {-0.45f, 0.975f, 0.02f}, {0, 1, 0}, 0.0f, 0.23f, b.c.sky);
        for (int i = 0; i < 6; ++i) ball(b, vec3(-0.45f, 0.99f, 0.02f) + aroundY(1.9f * static_cast<float>(i), 0.13f), vec3(0.03f + 0.006f * static_cast<float>(i % 3)), b.c.white, 1);
        b.tube({{-0.45f, 0.90f, -0.25f}, {-0.45f, 1.18f, -0.25f}, {-0.45f, 1.24f, -0.17f}, {-0.45f, 1.17f, -0.10f}}, {0.022f, 0.022f, 0.022f, 0.022f}, 8, [&](int, int) { return b.c.gold; }, kStd);
        lathe(b, {0.30f, 0.90f, 0.0f}, {{0.09f, 0.0f}, {0.03f, 0.02f}, {0.03f, 0.09f}, {0.20f, 0.10f}, {0.20f, 0.115f}}, b.c.sky, 20);
        lathe(b, {0.30f, 1.015f, 0.0f}, {{0.155f, 0.0f}, {0.155f, 0.06f}, {0.16f, 0.061f}, {0.16f, 0.12f}}, b.c.pink, 20);
        disc(b, {0.30f, 1.1355f, 0.0f}, {0, 1, 0}, 0.0f, 0.16f, b.c.white);
        for (int i = 0; i < 7; ++i) ball(b, vec3(0.30f, 1.15f, 0) + aroundY(0.9f * static_cast<float>(i), 0.115f), vec3(0.022f), b.c.coral, 1);
    }
}
void dresser(Painter& b) {
    b.box({0, 0.42f, 0}, {0.62f, 0.42f, 0.24f}, b.c.front, kStd);
    b.box({0, 0.86f, 0}, {0.65f, 0.025f, 0.26f}, b.c.honey * 1.3f, kStd);
    for (const float x : {-0.30f, 0.30f}) { b.box({x, 0.40f, 0.235f}, {0.26f, 0.34f, 0.015f}, b.c.panel * 1.1f, kStd); heart(b, {x, 0.44f, 0.25f}, 0.10f, b.c.cream); ball(b, {x * 0.35f, 0.40f, 0.265f}, vec3(0.018f), b.c.gold, 1); }
    b.box({0, 1.33f, -0.21f}, {0.62f, 0.47f, 0.02f}, b.c.panel, kStd);
    for (const float x : {-0.60f, 0.60f}) b.box({x, 1.33f, -0.10f}, {0.022f, 0.47f, 0.12f}, b.c.front, kStd);
    const std::array<vec3, 4> colors{b.c.coral, b.c.sea, b.c.sun, b.c.pink};
    for (int s = 0; s < 3; ++s) {
        const float y = 1.10f + 0.34f * static_cast<float>(s);
        b.box({0, y, -0.10f}, {0.62f, 0.018f, 0.12f}, b.c.front, kStd);
        if (s == 2) break;
        for (int i = 0; i < 4; ++i) { // plates standing up
            const vec3 p{-0.42f + 0.28f * static_cast<float>(i), y + 0.135f, -0.155f}, n = glm::normalize(vec3(0, 0.2f, 1));
            disc(b, p, n, 0.0f, 0.075f, b.c.white, kStd, 18);
            disc(b, p, n, 0.075f, 0.115f, colors[static_cast<size_t>(i + s) % 4], kStd, 18);
        }
        for (int i = 0; i < 3; ++i) mug(b, {-0.30f + 0.28f * static_cast<float>(i), y + 0.018f, -0.03f}, colors[static_cast<size_t>(i + s + 1) % 4]);
    }
    lathe(b, {-0.32f, 0.885f, 0.02f}, {{0.10f, 0.0f}, {0.17f, 0.09f}, {0.16f, 0.092f}}, b.c.sky, 18); // fruit bowl
    for (int i = 0; i < 6; ++i) ball(b, vec3(-0.32f, 0.99f, 0.02f) + aroundY(1.05f * static_cast<float>(i), 0.085f), vec3(0.05f), i % 3 == 0 ? kCoral : i % 3 == 1 ? b.c.sun : kLeaf * 2.0f, 1);
    lathe(b, {0.32f, 0.885f, 0.02f}, {{0.06f, 0.0f}, {0.075f, 0.08f}, {0.04f, 0.15f}, {0.05f, 0.18f}}, b.c.pink);
    blossoms(b, {0.32f, 1.09f, 0.02f}, 0.09f, 8, 0.036f);
}
void messTable(Painter& b) {
    for (const float x : {-0.92f, 0.92f}) for (const float z : {-0.28f, 0.28f}) lathe(b, {x, 0, z}, {{0.04f, 0.0f}, {0.055f, 0.12f}, {0.035f, 0.2f}, {0.055f, 0.70f}}, b.c.honey, 9);
    b.box({0, 0.735f, 0}, {1.20f, 0.035f, 0.42f}, b.c.honey * 1.2f, kStd);
    for (int i = -6; i <= 6; ++i) b.box({0.18f * static_cast<float>(i), 0.773f, 0}, {0.09f, 0.004f, 0.17f}, i % 2 ? b.c.white : b.c.coral, kStd); // runner
    const std::array<vec3, 3> colors{b.c.sea, b.c.pink, b.c.sun};
    for (int i = 0; i < 3; ++i)
        for (const float z : {-0.29f, 0.29f}) {
            const float x = -0.75f + 0.75f * static_cast<float>(i);
            plate(b, {x, 0.772f, z}, colors[static_cast<size_t>(i)]);
            mug(b, {x + 0.20f, 0.772f, z * 0.9f}, colors[static_cast<size_t>(i + 1) % 3]);
            if (z > 0) ball(b, {x, 0.80f, z}, {0.045f, 0.022f, 0.032f}, kBread, 1);
            for (const float s : {-0.15f, 0.15f}) b.box({x + s, 0.775f, z}, {0.007f, 0.003f, 0.06f}, b.c.steel * 2.2f, kStd);
        }
    bread(b, {-0.38f, 0.777f, 0});
    // Cheese with a slice out of it
    for (int i = 0; i < 9; ++i) {
        const float a0 = 0.6f * static_cast<float>(i), a1 = a0 + 0.6f;
        const vec3 c{0.38f, 0.777f, 0}, up{0, 0.08f, 0};
        b.flatTri(c + up, c + aroundY(a1, 0.13f) + up, c + aroundY(a0, 0.13f) + up, b.c.sun * 1.1f, kStd);
        b.flatQuad(c + aroundY(a0, 0.13f), c + aroundY(a0, 0.13f) + up, c + aroundY(a1, 0.13f) + up, c + aroundY(a1, 0.13f), b.c.sun * 0.85f, kStd);
        if (i == 0 || i == 8) { const float a = i ? a1 : a0; b.flatQuad(c, c + up, c + aroundY(a, 0.13f) + up, c + aroundY(a, 0.13f), b.c.sun * 1.2f, kStd); }
    }
    lathe(b, {0.0f, 0.777f, 0}, {{0.05f, 0.0f}, {0.065f, 0.06f}, {0.03f, 0.12f}, {0.04f, 0.15f}}, b.c.sky);
    blossoms(b, {0.0f, 0.96f, 0}, 0.075f, 7, 0.032f);
}
void bench(Painter& b) {
    b.box({0, 0.41f, 0}, {1.10f, 0.03f, 0.16f}, b.c.honey * 1.15f, kStd);
    for (const float x : {-0.8f, 0.8f}) b.box({x, 0.19f, 0}, {0.035f, 0.19f, 0.12f}, b.c.honey, kStd);
    for (const float x : {-0.70f, 0.0f, 0.70f}) cushion(b, {x, 0.455f, 0}, {0.26f, 0.03f, 0.145f}, x == 0.0f ? b.c.cream : b.c.coral, 4.0f);
}
void barrel(Painter& b, int open) { // open: 1 apples, 2 oranges
    b.tube({{0, 0.0f, 0}, {0, 0.12f, 0}, {0, 0.42f, 0}, {0, 0.72f, 0}, {0, 0.84f, 0}}, {0.25f, 0.29f, 0.325f, 0.29f, 0.25f}, 16, [&](int, int k) { return b.c.honey * (k % 2 ? 0.88f : 1.08f); }, kStd);
    for (const float y : {0.10f, 0.27f, 0.57f, 0.74f}) { const float r = 0.327f - 0.42f * (y - 0.42f) * (y - 0.42f); lathe(b, {0, y - 0.022f, 0}, {{r - 0.02f, 0.0f}, {r + 0.008f, 0.004f}, {r + 0.008f, 0.040f}, {r - 0.02f, 0.044f}}, b.c.steel, 18); }
    if (!open) return;
    for (int i = 0; i < 14; ++i) {
        const vec3 p = aroundY(2.4f * static_cast<float>(i), 0.055f * std::sqrt(static_cast<float>(i)), 0.90f - 0.004f * static_cast<float>(i));
        ball(b, p, vec3(0.068f), open == 1 ? (i % 4 ? kCoral : kLeaf * 2.0f) : vec3(0.80f, 0.33f, 0.05f), 1);
        if (open == 1) rod(b, p + vec3(0, 0.05f, 0), p + vec3(0.01f, 0.095f, 0), 0.006f, 0.005f, b.c.walnut, 4);
    }
}
void crate(Painter& b, int variant) {
    b.box({0, 0.36f, 0}, {0.33f, 0.33f, 0.33f}, b.c.honey * 0.9f, kStd);
    for (const float x : {-0.31f, 0.31f}) for (const float z : {-0.31f, 0.31f}) b.box({x, 0.36f, z}, {0.05f, 0.36f, 0.05f}, b.c.honey * 1.25f, kStd);
    for (const float y : {0.05f, 0.67f}) for (const float s : {-0.32f, 0.32f}) { b.box({0, y, s}, {0.35f, 0.05f, 0.04f}, b.c.honey * 1.25f, kStd); b.box({s, y, 0}, {0.04f, 0.05f, 0.35f}, b.c.honey * 1.25f, kStd); }
    if (variant && b.c.hearts) heart(b, {0, 0.34f, 0.335f}, 0.14f, b.c.coral); else star(b, {0, 0.36f, 0.335f}, 0.16f, b.c.teal * 1.4f);
}
void sacks(Painter& b) {
    for (const float x : {-0.20f, 0.20f}) {
        b.sphere({x, 0.24f, 0.02f * x}, {0.21f, 0.27f, 0.22f}, 3, [&](vec3) { return b.c.cream * 0.8f; }, kStd, [&](vec3 d) { return 1.0f / std::pow(std::pow(std::abs(d.x), 3.0f) + std::pow(std::abs(d.y), 3.0f) + std::pow(std::abs(d.z), 3.0f), 0.25f); });
        lathe(b, {x, 0.47f, 0}, {{0.07f, 0.0f}, {0.045f, 0.05f}, {0.10f, 0.14f}}, b.c.cream * 0.9f, 10);
        ring(b, {x, 0.52f, 0}, {0, 1, 0}, 0.055f, 0.014f, b.c.coral, 10);
    }
    heart(b, {-0.20f, 0.25f, 0.215f}, 0.08f, b.c.coral);
}
void toilet(Painter& b) { // bench with a round seat, lid up; a hole over the sea in truth
    b.box({0, 0.21f, 0}, {0.42f, 0.21f, 0.32f}, b.c.enamel, kStd);
    b.box({0, 0.44f, 0}, {0.45f, 0.025f, 0.34f}, b.c.honey * 1.3f, kStd);
    ring(b, {0, 0.475f, 0.06f}, {0, 1, 0}, 0.165f, 0.038f, b.c.seat, 24);
    disc(b, {0, 0.468f, 0.06f}, {0, 1, 0}, 0.0f, 0.15f, kDark * 0.5f);
    b.sphere({0, 0.70f, -0.17f}, {0.20f, 0.22f, 0.03f}, 3, [&](vec3) { return b.c.seat; }, kStd);
    heart(b, {0, 0.70f, -0.135f}, 0.09f, b.c.white);
    heart(b, {0, 0.20f, 0.322f}, 0.10f, b.c.seat);
    // paper on a hook, and a bucket with a brush
    rod(b, {0.34f, 0.58f, -0.05f}, {0.34f, 0.58f, 0.12f}, 0.055f, 0.055f, b.c.white * 1.05f, 12);
    b.box({0.34f, 0.52f, 0.118f}, {0.004f, 0.07f, 0.05f}, b.c.white, kStd);
    rod(b, {0.34f, 0.46f, -0.08f}, {0.34f, 0.60f, -0.08f}, 0.012f, 0.012f, b.c.gold);
}
void washStand(Painter& b, int variant) {
    const vec3 paint = variant ? b.c.sky : b.c.pink;
    b.box({0, 0.38f, 0}, {0.34f, 0.38f, 0.20f}, b.c.enamel, kStd);
    for (const float x : {-0.16f, 0.16f}) { b.box({x, 0.36f, 0.20f}, {0.14f, 0.28f, 0.01f}, b.c.toys ? paint : b.c.panel, kStd); ball(b, {x * 0.3f, 0.38f, 0.22f}, vec3(0.015f), b.c.gold, 1); }
    b.box({0, 0.78f, 0}, {0.37f, 0.022f, 0.23f}, b.c.honey * 1.3f, kStd);
    lathe(b, {0, 0.79f, 0.02f}, {{0.09f, 0.0f}, {0.17f, 0.10f}, {0.155f, 0.105f}}, b.c.white, 20);
    disc(b, {0, 0.875f, 0.02f}, {0, 1, 0}, 0.0f, 0.15f, b.c.sky, kStd, 20);
    lathe(b, {0.27f, 0.80f, -0.06f}, {{0.045f, 0.0f}, {0.06f, 0.08f}, {0.03f, 0.16f}, {0.045f, 0.20f}}, paint, 12);
    ball(b, {-0.27f, 0.82f, 0.05f}, {0.045f, 0.022f, 0.03f}, b.c.pink, 1); // soap
    ring(b, {0, 1.40f, -0.17f}, {0, 0, 1}, 0.21f, 0.026f, b.c.gold, 26); // mirror
    disc(b, {0, 1.40f, -0.168f}, {0, 0, 1}, 0.0f, 0.205f, b.c.sky * 1.25f);
    b.box({-0.05f, 1.44f, -0.166f}, {0.10f, 0.012f, 0.001f}, b.c.white * 1.1f, kStd, {1, 1, 0});
    heart(b, {0, 1.64f, -0.165f}, 0.055f, b.c.coral);
}
void bathtub(Painter& b) {
    // An oval tub on lion's feet, full to the brim with bubbles
    constexpr int kSteps = 28;
    const std::array<glm::vec2, 6> profile{{{0.62f, 0.10f}, {0.80f, 0.20f}, {0.93f, 0.55f}, {1.0f, 0.60f}, {0.94f, 0.62f}, {0.86f, 0.50f}}};
    for (size_t r = 0; r + 1 < profile.size(); ++r)
        for (int i = 0; i < kSteps; ++i) {
            auto at = [&](size_t k, int s) { const float a = 2.0f * kPi * static_cast<float>(s) / kSteps; return vec3(0.43f * std::cos(a) * profile[k].x, profile[k].y, 0.84f * std::sin(a) * profile[k].x); };
            b.flatQuad(at(r, i), at(r + 1, i), at(r + 1, i + 1), at(r, i + 1), r < 2 ? b.c.tub : b.c.enamel, kStd);
        }
    ball(b, {0, 0.50f, 0}, {0.37f, 0.015f, 0.72f}, b.c.sky, 3);
    for (int i = 0; i < 26; ++i) {
        const vec3 p = aroundY(2.4f * static_cast<float>(i), 0.062f * std::sqrt(static_cast<float>(i)));
        ball(b, {p.x, 0.52f + b.rng().range(0.0f, 0.06f), 1.55f * p.z - 0.18f}, vec3(b.rng().range(0.045f, 0.10f)), b.c.white * 1.08f, 1);
    }
    for (const float x : {-0.26f, 0.26f}) for (const float z : {-0.50f, 0.50f}) ball(b, {x, 0.06f, z}, {0.055f, 0.065f, 0.055f}, b.c.gold, 1);
    if (b.c.toys) { // the duck
    const vec3 d{0.16f, 0.555f, -0.46f};
    ball(b, d, {0.075f, 0.055f, 0.095f}, vec3(0.90f, 0.62f, 0.06f));
    ball(b, d + vec3(0, 0.085f, 0.045f), vec3(0.052f), vec3(0.90f, 0.62f, 0.06f));
    ball(b, d + vec3(0, 0.077f, 0.100f), {0.026f, 0.012f, 0.026f}, vec3(0.85f, 0.25f, 0.04f), 1);
    for (const float s : {1.0f, -1.0f}) ball(b, d + vec3(s * 0.024f, 0.10f, 0.086f), vec3(0.009f), kDark * 0.2f, 0);
    }
    b.tube({{0, 0.45f, -0.86f}, {0, 0.88f, -0.86f}, {0, 0.95f, -0.78f}, {0, 0.88f, -0.70f}}, {0.024f, 0.024f, 0.024f, 0.026f}, 8, [&](int, int) { return b.c.gold; }, kStd);
}
void towelRack(Painter& b) {
    for (const float x : {-0.33f, 0.33f}) lathe(b, {x, 0, 0}, {{0.03f, 0.0f}, {0.022f, 1.0f}}, b.c.honey, 8);
    for (const float y : {0.55f, 0.95f}) rod(b, {-0.35f, y, 0}, {0.35f, y, 0}, 0.018f, 0.018f, b.c.honey);
    b.box({-0.14f, 0.76f, 0}, {0.15f, 0.21f, 0.03f}, b.c.pink, kStd);
    b.box({0.18f, 0.80f, 0}, {0.12f, 0.17f, 0.03f}, b.c.sea, kStd);
    for (const float y : {0.62f, 0.68f}) b.box({-0.14f, y, 0}, {0.152f, 0.012f, 0.032f}, b.c.white, kStd);
}
void treasure(Painter& b) {
    b.box({0, 0.19f, -0.30f}, {0.48f, 0.19f, 0.28f}, kWalnut * 1.8f, kStd);
    for (const float x : {-0.34f, 0.34f}) b.box({x, 0.19f, -0.30f}, {0.045f, 0.20f, 0.295f}, kGold, kStd);
    b.box({0, 0.60f, -0.60f}, {0.48f, 0.24f, 0.035f}, kWalnut * 1.8f, kStd, {1, 0, 0}, {0, 1, -0.25f});
    b.sphere({0, 0.38f, -0.30f}, {0.43f, 0.16f, 0.24f}, 3, [&](vec3) { return kSun; }, kStd);
    b.sphere({0.05f, 0.0f, 0.25f}, {0.80f, 0.20f, 0.36f}, 3, [&](vec3) { return kSun; }, kStd);
    const std::array<vec3, 4> gems{kCoral * 1.2f, kSea * 1.3f, kLilac * 1.3f, kWhite};
    for (int i = 0; i < 70; ++i) {
        const float a = 2.4f * static_cast<float>(i), r = std::sqrt(static_cast<float>(i) / 70.0f);
        const bool chest = i % 3 == 0;
        const float h = std::sqrt(std::max(1.0f - 0.9f * r * r, 0.0f));
        const vec3 p = chest ? vec3(0.40f * r * std::cos(a), 0.39f + 0.16f * h, -0.30f + 0.22f * r * std::sin(a)) : vec3(0.05f + 0.80f * r * std::cos(a), 0.20f * h + 0.01f, 0.25f + 0.36f * r * std::sin(a));
        if (i % 7 == 0) ball(b, p, vec3(0.036f), gems[static_cast<size_t>(i / 7) % 4], 0);
        else disc(b, p + vec3(0, 0.008f, 0), glm::normalize(vec3(0.5f * std::cos(a * 3), 1, 0.5f * std::sin(a * 5))), 0.0f, 0.042f, kGold * (i % 2 ? 1.25f : 1.0f), kStd, 10);
    }
    lathe(b, {0.55f, 0.13f, 0.22f}, {{0.055f, 0.0f}, {0.018f, 0.02f}, {0.018f, 0.10f}, {0.075f, 0.16f}, {0.08f, 0.23f}}, kGold * 1.2f, 12); // goblet
    lathe(b, {-0.45f, 0.17f, 0.25f}, {{0.10f, 0.0f}, {0.105f, 0.07f}}, kGold * 1.25f, 14); // crown
    for (int i = 0; i < 6; ++i) { const vec3 p = vec3(-0.45f, 0.24f, 0.25f) + aroundY(1.047f * static_cast<float>(i), 0.10f); b.cone(p, p + vec3(0, 0.08f, 0), 0.04f, 4, kGold * 1.2f, kStd); ball(b, p + vec3(0, 0.09f, 0), vec3(0.016f), gems[static_cast<size_t>(i) % 3], 0); }
}

// --- Household things

void flames(Painter& b, vec3 at, float size) {
    const uint32_t first = b.vertexCount();
    b.cone(at, at + vec3(0, size, 0), size * 0.30f, 7, {1.0f, 0.38f, 0.07f}, MeshMaterial::Flame, true);
    b.cone(at + vec3(size * 0.30f, 0, size * 0.05f), at + vec3(size * 0.26f, size * 0.66f, 0), size * 0.19f, 6, {1.0f, 0.55f, 0.14f}, MeshMaterial::Flame, true);
    b.cone(at + vec3(-size * 0.28f, 0, 0), at + vec3(-size * 0.22f, size * 0.74f, 0), size * 0.20f, 6, {1.0f, 0.48f, 0.10f}, MeshMaterial::Flame, true);
    b.cone(at + vec3(0, 0, size * 0.12f), at + vec3(0, size * 0.55f, size * 0.10f), size * 0.15f, 6, {1.0f, 0.80f, 0.36f}, MeshMaterial::Flame, true);
    b.setSway(first, [&](vec3 p) { return std::max(p.y - at.y, 0.0f) * 0.4f; });
}
void candle(Painter& b, vec3 at, float height = 0.11f) {
    lathe(b, at, {{0.045f, 0.0f}, {0.05f, 0.012f}, {0.02f, 0.016f}}, b.c.gold, 10);
    rod(b, at, at + vec3(0, height, 0), 0.017f, 0.016f, b.c.white, 7);
    b.sphere(at + vec3(0, height + 0.030f, 0), {0.010f, 0.026f, 0.010f}, 1, [](vec3) { return vec3(0.5f, 0.26f, 0.07f); }, MeshMaterial::Flame);
}
void hearth(Painter& b) { // against a wall behind it; the chimney above belongs to the house
    const vec3 stone{0.30f, 0.275f, 0.24f};
    for (const float s : {-1.0f, 1.0f}) masonryBlock(b, {s * 0.64f, 0.50f, 0.0f}, {0.17f, 0.50f, 0.33f}, stone, 0.17f);
    masonryBlock(b, {0, 1.07f, 0.0f}, {0.81f, 0.11f, 0.33f}, stone * 1.05f, 0.22f);
    b.box({0, 0.5f, -0.29f}, {0.48f, 0.5f, 0.04f}, {0.035f, 0.030f, 0.028f}, kStd); // sooty back
    b.box({0, 0.03f, 0.20f}, {0.86f, 0.035f, 0.50f}, stone * 0.8f, kStd);
    b.box({0, 1.22f, 0.04f}, {0.92f, 0.045f, 0.38f}, b.c.walnut * 1.7f, kStd); // mantelpiece
    for (int i = 0; i < 4; ++i) {
        const float x = -0.21f + 0.14f * static_cast<float>(i);
        rod(b, {x, 0.13f, -0.20f}, {x * 0.5f, 0.17f + 0.02f * static_cast<float>(i % 2), 0.16f}, 0.05f, 0.045f, {0.11f, 0.06f, 0.035f}, 7);
    }
    b.sphere({0, 0.09f, 0}, {0.30f, 0.05f, 0.18f}, 2, [](vec3) { return vec3(0.30f, 0.055f, 0.008f); }, MeshMaterial::Flame);
    flames(b, {0, 0.16f, 0.0f}, 0.42f);
    for (const float s : {-1.0f, 1.0f}) rod(b, {s * 0.32f, 0.05f, 0.27f}, {s * 0.32f, 0.36f, 0.27f}, 0.018f, 0.012f, kIron * 1.6f), ball(b, {s * 0.32f, 0.38f, 0.27f}, vec3(0.030f), b.c.gold, 1);
    // A kettle over the fire, and keepsakes on the mantelpiece
    rod(b, {0.0f, 0.95f, 0.02f}, {0.0f, 0.79f, 0.02f}, 0.008f, 0.008f, kIron, 4);
    ball(b, {0.0f, 0.70f, 0.02f}, {0.11f, 0.095f, 0.11f}, kIron * 1.8f);
    candle(b, {-0.72f, 1.265f, 0.10f}, 0.16f);
    candle(b, {0.72f, 1.265f, 0.10f}, 0.12f);
    lathe(b, {0.42f, 1.265f, 0.08f}, {{0.05f, 0.0f}, {0.07f, 0.06f}, {0.03f, 0.13f}, {0.04f, 0.16f}}, b.c.sea, 12);
    blossoms(b, {0.42f, 1.45f, 0.08f}, 0.07f, 6, 0.028f);
    lathe(b, {0, 1.265f, 0.05f}, {{0.12f, 0.0f}, {0.12f, 0.02f}, {0.10f, 0.03f}, {0.10f, 0.16f}, {0.05f, 0.23f}}, b.c.walnut * 1.6f, 6); // clock
    disc(b, {0, 1.385f, 0.150f}, {0, 0, 1}, 0.0f, 0.06f, b.c.white, kStd, 16);
    for (int i = 0; i < 3; ++i) book(b, {-0.40f + 0.06f * static_cast<float>(i), 1.35f, 0.04f}, {0.024f, 0.085f, 0.07f}, b.c.quilts[static_cast<size_t>(i)].first);
}
void bed(Painter& b, int variant) {
    const auto& [one, two] = b.c.quilts[static_cast<size_t>(variant) % b.c.quilts.size()];
    for (const float z : {-1.04f, 1.02f})
        for (const float x : {-0.72f, 0.72f}) {
            lathe(b, {x, 0, z}, {{0.045f, 0.0f}, {0.055f, 0.2f}, {0.04f, 0.3f}, {0.05f, z < 0 ? 1.05f : 0.70f}}, b.c.honey, 9);
            ball(b, {x, z < 0 ? 1.10f : 0.75f, z}, vec3(0.06f), b.c.honey * 1.2f, 1);
        }
    for (int i = 0; i < 7; ++i) b.box({-0.60f + 0.20f * static_cast<float>(i), 0.66f, -1.04f}, {0.085f, 0.34f - 0.030f * std::abs(static_cast<float>(i) - 3.0f), 0.022f}, b.c.honey * (i % 2 ? 1.05f : 1.18f), kStd);
    b.box({0, 0.46f, 1.02f}, {0.70f, 0.18f, 0.025f}, b.c.honey * 1.1f, kStd);
    b.box({0, 0.26f, 0}, {0.72f, 0.07f, 1.02f}, b.c.honey, kStd);
    cushion(b, {0, 0.42f, 0}, {0.72f, 0.13f, 1.00f}, b.c.white, 7.0f, 3);
    quilt(b, {0, 0.49f, 0.26f}, {0.77f, 0.13f, 0.76f}, one, two);
    cushion(b, {0, 0.58f, -0.44f}, {0.75f, 0.05f, 0.12f}, b.c.white * 0.95f, 5.0f, 3);
    for (const float x : {-0.34f, 0.34f}) cushion(b, {x, 0.61f, -0.76f}, {0.30f, 0.10f, 0.19f}, b.c.cream * 1.1f, 3.0f, 3);
    cushion(b, {0.05f, 0.70f, -0.56f}, {0.18f, 0.08f, 0.13f}, one * 1.3f, 3.0f, 3);
}
void bottle(Painter& b, vec3 at, vec3 color, float size = 1.0f) {
    lathe(b, at, {{0.036f * size, 0.0f}, {0.038f * size, 0.13f * size}, {0.013f * size, 0.18f * size}, {0.013f * size, 0.24f * size}}, color, 9);
}
const std::array<vec3, 5> kGlass{vec3(0.05f, 0.13f, 0.06f), vec3(0.22f, 0.10f, 0.03f), vec3(0.08f, 0.17f, 0.18f), vec3(0.26f, 0.21f, 0.09f), vec3(0.16f, 0.04f, 0.04f)};
void barCounter(Painter& b, int variant) {
    b.box({0, 0.48f, 0}, {1.46f, 0.48f, 0.27f}, b.c.walnut * 1.35f, kStd);
    for (int i = 0; i < 9; ++i) b.box({-1.29f + 0.3225f * static_cast<float>(i), 0.50f, 0.28f}, {0.145f, 0.38f, 0.014f}, b.c.honey * (i % 2 ? 0.92f : 1.05f), kStd);
    b.box({0, 0.99f, 0.02f}, {1.55f, 0.035f, 0.36f}, b.c.honey * 1.35f, kStd);
    rod(b, {-1.45f, 0.18f, 0.40f}, {1.45f, 0.18f, 0.40f}, 0.022f, 0.022f, b.c.gold, 8);
    for (const float x : {-1.3f, 0.0f, 1.3f}) rod(b, {x, 0.18f, 0.28f}, {x, 0.18f, 0.40f}, 0.014f, 0.014f, b.c.gold);
    if (variant == 0) { // taps, mugs, and something to eat
        lathe(b, {-0.95f, 1.025f, 0.0f}, {{0.13f, 0.0f}, {0.15f, 0.10f}, {0.15f, 0.26f}, {0.13f, 0.36f}}, b.c.honey, 16);
        rod(b, {-0.95f, 1.12f, 0.15f}, {-0.95f, 1.12f, 0.24f}, 0.016f, 0.012f, b.c.gold);
        for (int i = 0; i < 5; ++i) mug(b, {-0.45f + 0.16f * static_cast<float>(i), 1.025f, 0.12f - 0.10f * static_cast<float>(i % 2)}, i % 2 ? b.c.steel : b.c.quilts[1].first * 1.6f);
        bread(b, {0.62f, 1.025f, 0.02f});
        for (int i = 0; i < 3; ++i) bottle(b, {1.02f + 0.13f * static_cast<float>(i), 1.025f, -0.08f}, kGlass[static_cast<size_t>(i)]);
        candle(b, {0.90f, 1.025f, 0.18f});
    } else { // scales, a ledger and wares
        rod(b, {-0.8f, 1.025f, 0}, {-0.8f, 1.42f, 0}, 0.018f, 0.012f, b.c.gold);
        rod(b, {-1.02f, 1.40f, 0}, {-0.58f, 1.44f, 0}, 0.010f, 0.010f, b.c.gold);
        for (const float s : {-1.0f, 1.0f}) { rod(b, {-0.8f + s * 0.22f, 1.42f, 0}, {-0.8f + s * 0.22f, 1.18f, 0}, 0.004f, 0.004f, b.c.gold, 4); lathe(b, {-0.8f + s * 0.22f, 1.155f, 0}, {{0.02f, 0.0f}, {0.09f, 0.03f}}, b.c.gold, 14); }
        b.box({0.0f, 1.035f, 0.05f}, {0.20f, 0.012f, 0.14f}, b.c.white, kStd);
        b.box({0.0f, 1.045f, 0.05f}, {0.008f, 0.006f, 0.14f}, b.c.coral, kStd);
        for (int i = 0; i < 4; ++i) lathe(b, {0.55f + 0.21f * static_cast<float>(i), 1.025f, -0.06f}, {{0.065f, 0.0f}, {0.08f, 0.02f}, {0.08f, 0.15f}, {0.055f, 0.18f}, {0.06f, 0.21f}}, b.c.quilts[static_cast<size_t>(i)].first * 1.5f, 12);
        candle(b, {0.36f, 1.025f, -0.12f}, 0.14f);
    }
}
void wallShelf(Painter& b, int variant) { // hangs at chest height, back at local z = 0
    const std::array<vec3, 4> jam{b.c.coral, b.c.sun, kLeaf * 1.2f, b.c.lilac};
    for (const float y : {1.42f, 1.80f}) {
        b.box({0, y, 0.12f}, {0.62f, 0.022f, 0.12f}, b.c.honey * 1.15f, kStd);
        for (const float x : {-0.5f, 0.5f}) b.box({x, y - 0.08f, 0.07f}, {0.02f, 0.07f, 0.07f}, b.c.walnut * 1.4f, kStd);
        const bool upper = y > 1.6f;
        for (int i = 0; i < 6; ++i) {
            const vec3 p{-0.50f + 0.20f * static_cast<float>(i), y + 0.022f, 0.13f};
            const int k = i + (upper ? 3 : 0);
            if (variant == 1) bottle(b, p, kGlass[static_cast<size_t>(k) % 5], 0.95f + 0.1f * static_cast<float>(k % 3));
            else if (variant == 2 && i % 3 != 2) for (int n = 0; n < 3; ++n) book(b, p + vec3(-0.055f + 0.052f * static_cast<float>(n), 0.10f, 0), {0.022f, 0.09f + 0.01f * static_cast<float>((k + n) % 3), 0.075f}, b.c.quilts[static_cast<size_t>(k + n) % 5].first);
            else if (k % 4 == 3) { planter(b, p, 0.055f, b.c.pink); blossoms(b, p + vec3(0, 0.13f, 0), 0.06f, 5, 0.026f); }
            else if (k % 4 == 1) mug(b, p, b.c.quilts[static_cast<size_t>(k) % 5].first * 1.5f);
            else { lathe(b, p, {{0.05f, 0.0f}, {0.06f, 0.015f}, {0.06f, 0.13f}, {0.045f, 0.15f}}, jam[static_cast<size_t>(k) % 4], 10); lathe(b, p + vec3(0, 0.15f, 0), {{0.056f, 0.0f}, {0.052f, 0.025f}}, b.c.cream, 10); }
        }
    }
}
void hangingLamp(Painter& b, int variant) { // 1.95 m up, on a chain from a beam at 2.45 m
    if (variant) {
        hoopLantern(b, {0, 2.02f, 0}, 0.185f, kPaperGlow);
        return rod(b, {0, 2.20f, 0}, {0, 2.46f, 0}, 0.007f, 0.007f, kDark, 4);
    }
    cabinLantern(b, {0, 1.95f, 0}, 2.46f);
    lathe(b, {0, 2.065f, 0}, {{0.20f, 0.0f}, {0.19f, 0.012f}, {0.06f, 0.085f}}, b.c.gold * 0.8f, 16);
}
void wardrobe(Painter& b) {
    b.box({0, 0.95f, 0}, {0.52f, 0.87f, 0.26f}, b.c.honey * 0.9f, kStd);
    for (const float x : {-0.25f, 0.25f}) {
        b.box({x, 0.98f, 0.265f}, {0.235f, 0.76f, 0.014f}, b.c.honey * 1.15f, kStd);
        for (const float y : {0.62f, 1.34f}) b.box({x, y, 0.282f}, {0.165f, 0.29f, 0.008f}, b.c.panel * 1.1f, kStd);
        ball(b, {x * 0.16f, 0.98f, 0.295f}, vec3(0.020f), b.c.gold, 1);
    }
    b.box({0, 1.86f, 0.01f}, {0.58f, 0.045f, 0.31f}, b.c.walnut * 1.6f, kStd);
    b.box({0, 0.06f, 0.01f}, {0.55f, 0.06f, 0.28f}, b.c.walnut * 1.6f, kStd);
    b.box({-0.15f, 1.99f, 0}, {0.26f, 0.085f, 0.18f}, b.c.cream * 0.7f, kStd); // a hat box on top
    lathe(b, {0.32f, 1.905f, 0}, {{0.14f, 0.0f}, {0.15f, 0.14f}, {0.16f, 0.15f}, {0.15f, 0.17f}}, b.c.coral, 16);
}
// --- Of Japanese houses
void futon(Painter& b, int variant) { // two, side by side on the mats
    for (const float x : {-0.40f, 0.40f}) {
        const auto& [one, two] = b.c.quilts[static_cast<size_t>(variant + (x > 0.0f)) % b.c.quilts.size()];
        cushion(b, {x, 0.060f, 0}, {0.375f, 0.065f, 1.03f}, b.c.white * 1.05f, 8.0f, 3);
        cushion(b, {x, 0.130f, 0.24f}, {0.385f, 0.065f, 0.78f}, one, 7.0f, 3);
        cushion(b, {x, 0.155f, -0.44f}, {0.380f, 0.045f, 0.11f}, two * 1.05f, 5.0f, 3);
        cushion(b, {x, 0.165f, -0.80f}, {0.215f, 0.055f, 0.125f}, two * 0.95f, 3.4f, 3);
        for (int i = 0; i < 9; ++i) { // blossoms printed on it
            const vec3 p{x - 0.24f + 0.24f * static_cast<float>(i % 3), 0.1965f, -0.12f + 0.30f * static_cast<float>(i / 3)};
            for (int k = 0; k < 5; ++k) ball(b, p + aroundY(1.257f * static_cast<float>(k) + 0.4f * static_cast<float>(i), 0.024f), {0.015f, 0.002f, 0.015f}, two * 1.1f, 0);
        }
    }
}
void irori(Painter& b) { // a hearth sunk into the floor, a kettle over it
    const vec3 frame = b.c.walnut * 1.4f, iron{0.045f, 0.045f, 0.047f};
    for (const float s : {-1.0f, 1.0f}) b.box({s * 0.50f, 0.035f, 0}, {0.05f, 0.035f, 0.55f}, frame, kStd), b.box({0, 0.035f, s * 0.50f}, {0.45f, 0.035f, 0.05f}, frame, kStd);
    b.box({0, 0.010f, 0}, {0.45f, 0.010f, 0.45f}, {0.33f, 0.31f, 0.28f}, kStd); // ash, raked
    for (int i = 0; i < 4; ++i) ring(b, {0, 0.020f, 0}, {0, 1, 0}, 0.22f + 0.055f * static_cast<float>(i), 0.007f, {0.40f, 0.38f, 0.34f}, 24);
    for (int i = 0; i < 7; ++i) { const vec3 p = aroundY(0.9f * static_cast<float>(i), i ? 0.075f : 0.0f, 0.04f); ball(b, p, {0.042f, 0.030f, 0.036f}, i % 2 ? vec3(0.05f) : vec3(0.10f, 0.05f, 0.03f), 1); }
    for (int i = 0; i < 5; ++i) b.sphere(aroundY(1.257f * static_cast<float>(i) + 0.4f, 0.052f, 0.062f), {0.024f, 0.016f, 0.022f}, 1, [](vec3) { return vec3(0.10f, 0.022f, 0.004f); }, MeshMaterial::Flame);
    for (int i = 0; i < 3; ++i) { const float a = 2.1f * static_cast<float>(i); rod(b, aroundY(a, 0.15f, 0.02f), aroundY(a, 0.15f, 0.13f), 0.009f, 0.009f, iron, 5); }
    ring(b, {0, 0.13f, 0}, {0, 1, 0}, 0.15f, 0.010f, iron, 20);
    lathe(b, {0, 0.14f, 0}, {{0.06f, 0.0f}, {0.125f, 0.035f}, {0.145f, 0.095f}, {0.120f, 0.155f}, {0.060f, 0.185f}, {0.060f, 0.195f}, {0.016f, 0.210f}, {0.022f, 0.235f}}, iron * 1.3f, 20);
    rod(b, {0.12f, 0.25f, 0}, {0.20f, 0.33f, 0}, 0.026f, 0.014f, iron * 1.3f, 8);
    std::vector<vec3> grip;
    for (int i = 0; i <= 10; ++i) { const float a = kPi * static_cast<float>(i) / 10.0f; grip.push_back({0, 0.30f + 0.17f * std::sin(a), 0.115f * std::cos(a)}); }
    b.tube(grip, std::vector<float>(grip.size(), 0.009f), 6, [&](int, int) { return iron * 1.2f; }, kStd);
}
void tansu(Painter& b) { // a chest of drawers in steps, bound in iron
    const vec3 wood{0.265f, 0.125f, 0.062f}, iron{0.050f, 0.050f, 0.054f};
    for (int i = 0; i < 3; ++i) {
        const float x = -0.385f + 0.385f * static_cast<float>(i), top = 0.40f + 0.36f * static_cast<float>(i);
        b.box({x, 0.5f * top, 0}, {0.191f, 0.5f * top, 0.225f}, wood * 0.8f, kStd);
        b.box({x, top + 0.012f, 0.005f}, {0.194f, 0.014f, 0.235f}, wood * 1.25f, kStd);
        for (int k = 0; k <= i; ++k) {
            const float y = 0.215f + 0.36f * static_cast<float>(k);
            b.box({x, y, 0.228f}, {0.170f, 0.155f, 0.010f}, wood * 1.15f, kStd);
            for (const float s : {-1.0f, 1.0f}) for (const float u : {-1.0f, 1.0f}) b.box({x + 0.148f * s, y + 0.133f * u, 0.240f}, {0.022f, 0.022f, 0.003f}, iron, kStd);
            disc(b, {x, y, 0.2395f}, {0, 0, 1}, 0.0f, 0.040f, iron, kStd, 14);
            ring(b, {x, y - 0.022f, 0.248f}, {0, 0, 1}, 0.026f, 0.005f, iron * 1.8f, 12);
        }
    }
    lathe(b, {-0.385f, 0.426f, 0}, {{0.045f, 0.0f}, {0.070f, 0.06f}, {0.028f, 0.135f}, {0.040f, 0.160f}}, {0.13f, 0.20f, 0.27f}, 14); // a sprig in a vase
    std::vector<vec3> twig{{-0.385f, 0.57f, 0}, {-0.40f, 0.72f, 0.02f}, {-0.34f, 0.84f, 0.02f}, {-0.36f, 0.96f, 0.0f}};
    b.tube(twig, {0.009f, 0.008f, 0.006f, 0.003f}, 5, [&](int, int) { return vec3(0.10f, 0.062f, 0.042f); }, kStd);
    for (int i = 0; i < 14; ++i) ball(b, glm::mix(twig[1], twig[3], b.rng().uniform()) + vec3(b.rng().range(-0.05f, 0.05f), 0, b.rng().range(-0.04f, 0.04f)), vec3(0.017f), i % 3 ? vec3(0.78f, 0.42f, 0.50f) : vec3(0.84f, 0.70f, 0.70f), 0);
}
void hangingScroll(Painter& b, int variant) { // its back at z = 0, its middle 1.45 m up
    const vec3 silk = variant ? vec3(0.23f, 0.29f, 0.22f) : vec3(0.31f, 0.13f, 0.12f), ink{0.055f, 0.052f, 0.055f};
    b.box({0, 1.42f, 0.010f}, {0.24f, 0.56f, 0.004f}, silk, kStd);
    b.box({0, 1.44f, 0.016f}, {0.19f, 0.40f, 0.004f}, b.c.white * 1.08f, kStd);
    for (const float y : {0.86f, 1.98f}) rod(b, {-0.275f, y, 0.018f}, {0.275f, y, 0.018f}, 0.016f, 0.016f, b.c.walnut, 8);
    rod(b, {-0.20f, 1.98f, 0.012f}, {0, 2.09f, 0.012f}, 0.004f, 0.004f, ink, 3), rod(b, {0.20f, 1.98f, 0.012f}, {0, 2.09f, 0.012f}, 0.004f, 0.004f, ink, 3);
    if (variant) { // a mountain under the sun
        disc(b, {0.07f, 1.66f, 0.0212f}, {0, 0, 1}, 0.0f, 0.052f, b.c.coral, kStd, 20);
        b.flatTri({-0.18f, 1.24f, 0.0215f}, {0.17f, 1.24f, 0.0215f}, {-0.02f, 1.56f, 0.0215f}, {0.17f, 0.22f, 0.29f}, kStd);
        b.flatTri({-0.075f, 1.462f, 0.0220f}, {0.045f, 1.462f, 0.0220f}, {-0.02f, 1.565f, 0.0220f}, b.c.white * 1.2f, kStd);
        for (int i = 0; i < 3; ++i) b.box({-0.03f + 0.05f * static_cast<float>(i), 1.20f - 0.035f * static_cast<float>(i), 0.0215f}, {0.12f, 0.007f, 0.0008f}, {0.20f, 0.29f, 0.33f}, kStd);
    } else { // bamboo, in five strokes
        for (int i = 0; i < 3; ++i) {
            const float x = -0.09f + 0.075f * static_cast<float>(i);
            for (int k = 0; k < 4; ++k) b.box({x + 0.012f * static_cast<float>(k), 1.17f + 0.165f * static_cast<float>(k), 0.0212f}, {0.009f - 0.002f * static_cast<float>(i), 0.076f, 0.0008f}, ink * (1.0f + 1.4f * static_cast<float>(i)), kStd, {1, 0.02f, 0});
            for (int k = 0; k < 6; ++k) {
                const vec3 p{x + 0.03f, 1.34f + 0.075f * static_cast<float>(k), 0.0220f}, d = glm::normalize(vec3(k % 2 ? 1.0f : -1.0f, -0.55f, 0)), q{-d.y, d.x, 0};
                const vec3 l = p + d * 0.035f + q * 0.010f, r = p + d * 0.035f - q * 0.010f;
                b.flatTri(p, r, p + d * 0.09f, ink * (1.0f + static_cast<float>(i)), kStd), b.flatTri(p, p + d * 0.09f, l, ink * (1.0f + static_cast<float>(i)), kStd);
            }
        }
        b.box({0.13f, 1.12f, 0.0215f}, {0.016f, 0.016f, 0.0008f}, b.c.coral, kStd); // the painter's seal
    }
}
void andon(Painter& b) { // a lamp of paper in a wooden frame
    const vec3 wood = b.c.walnut;
    b.box({0, 0.42f, 0}, {0.105f, 0.27f, 0.105f}, kPaperGlow * 0.9f, MeshMaterial::Lantern);
    for (const float x : {-1.0f, 1.0f}) for (const float z : {-1.0f, 1.0f}) b.box({x * 0.115f, 0.37f, z * 0.115f}, {0.011f, 0.37f, 0.011f}, wood, kStd);
    for (const float y : {0.14f, 0.33f, 0.52f, 0.70f}) for (const float s : {-1.0f, 1.0f}) b.box({0, y, s * 0.113f}, {0.115f, 0.007f, 0.006f}, wood, kStd), b.box({s * 0.113f, y, 0}, {0.006f, 0.007f, 0.115f}, wood, kStd);
    b.box({0, 0.012f, 0}, {0.150f, 0.012f, 0.150f}, wood * 1.3f, kStd);
}
void bonsai(Painter& b) { // on a stand
    const vec3 wood = b.c.walnut * 1.3f;
    b.box({0, 0.50f, 0}, {0.25f, 0.018f, 0.18f}, wood, kStd);
    for (const float x : {-0.21f, 0.21f}) for (const float z : {-0.14f, 0.14f}) b.box({x, 0.24f, z}, {0.016f, 0.24f, 0.016f}, wood, kStd);
    b.box({0, 0.555f, 0}, {0.18f, 0.035f, 0.115f}, {0.085f, 0.15f, 0.19f}, kStd);
    b.box({0, 0.590f, 0}, {0.165f, 0.006f, 0.100f}, {0.13f, 0.17f, 0.055f}, kStd);
    b.tube({{-0.05f, 0.58f, 0}, {-0.09f, 0.66f, 0.01f}, {-0.01f, 0.74f, 0.0f}, {0.05f, 0.80f, -0.01f}, {0.01f, 0.90f, 0}}, {0.032f, 0.026f, 0.021f, 0.016f, 0.008f}, 8, [](int i, int) { return vec3(0.17f, 0.105f, 0.066f) * (i % 2 ? 0.85f : 1.05f); }, kStd);
    for (const auto& [p, r] : {std::pair(vec3(-0.15f, 0.76f, 0.03f), 0.085f), std::pair(vec3(0.14f, 0.83f, -0.02f), 0.095f), std::pair(vec3(0.0f, 0.93f, 0.0f), 0.105f)}) {
        rod(b, vec3(0.0f, p.y - 0.06f, 0), p, 0.010f, 0.006f, {0.15f, 0.09f, 0.06f}, 5);
        for (int i = 0; i < 9; ++i) ball(b, p + aroundY(2.4f * static_cast<float>(i), r * 0.27f * std::sqrt(static_cast<float>(i)), 0.012f * static_cast<float>(i % 3)), {0.44f * r, 0.28f * r, 0.44f * r}, vec3(0.085f, 0.185f, 0.060f) * b.rng().range(0.8f, 1.25f), 1);
    }
}
void woodBasket(Painter& b) {
    lathe(b, {0, 0, 0}, {{0.21f, 0.0f}, {0.25f, 0.10f}, {0.24f, 0.11f}, {0.27f, 0.22f}, {0.26f, 0.23f}, {0.28f, 0.30f}}, b.c.cream * 0.6f, 16);
    for (int i = 0; i < 7; ++i) {
        const vec3 p = aroundY(2.4f * static_cast<float>(i), 0.055f * std::sqrt(static_cast<float>(i)));
        const vec3 lean = aroundY(1.7f * static_cast<float>(i), 0.09f, 0.44f + 0.03f * static_cast<float>(i % 3));
        rod(b, p * 1.6f + vec3(0, 0.05f, 0), p + lean, 0.052f, 0.050f, {0.16f, 0.092f, 0.052f}, 8);
        ball(b, p + lean, {0.046f, 0.008f, 0.046f}, b.c.honey * 1.4f, 1);
    }
}
void herbs(Painter& b) { // bundles drying on a rail under the ceiling
    rod(b, {-0.6f, 2.22f, 0}, {0.6f, 2.22f, 0}, 0.014f, 0.014f, b.c.walnut * 1.5f);
    for (const float x : {-0.58f, 0.58f}) rod(b, {x, 2.22f, 0}, {x, 2.46f, 0}, 0.006f, 0.006f, kRope, 4);
    const std::array<vec3, 5> color{kLeaf * 0.9f, vec3(0.24f, 0.17f, 0.27f), vec3(0.42f, 0.30f, 0.09f), kLeaf * 1.25f, vec3(0.34f, 0.10f, 0.05f)};
    for (int i = 0; i < 5; ++i) {
        const vec3 p{-0.44f + 0.22f * static_cast<float>(i), 2.21f, 0};
        rod(b, p, p - vec3(0, 0.12f, 0), 0.012f, 0.02f, kLeaf * 0.7f);
        if (i == 4) for (int k = 0; k < 6; ++k) ball(b, p - vec3(0, 0.10f + 0.045f * static_cast<float>(k), 0) + aroundY(2.3f * static_cast<float>(k), 0.03f), vec3(0.036f), color[4], 1);
        else for (int k = 0; k < 9; ++k) b.cone(p - vec3(0, 0.12f, 0) + aroundY(0.7f * static_cast<float>(k), 0.02f), p - vec3(0, 0.33f, 0) + aroundY(0.7f * static_cast<float>(k), 0.075f), 0.022f, 4, color[static_cast<size_t>(i)] * (k % 2 ? 1.0f : 1.35f), kStd);
    }
}
void kegRack(Painter& b) {
    for (const float x : {-1.25f, 0.0f, 1.25f}) b.box({x, 0.5f, 0}, {0.05f, 0.5f, 0.30f}, b.c.walnut * 1.4f, kStd);
    for (int level = 0; level < 2; ++level)
        for (int i = 0; i < 4; ++i) {
            const float x = -0.95f + 0.62f * static_cast<float>(i) + 0.02f, y = 0.30f + 0.56f * static_cast<float>(level);
            b.box({x, y - 0.27f, 0}, {0.28f, 0.03f, 0.28f}, b.c.walnut * 1.3f, kStd);
            b.tube({{x, y, -0.29f}, {x, y, -0.15f}, {x, y, 0.15f}, {x, y, 0.29f}}, {0.20f, 0.25f, 0.25f, 0.20f}, 14, [&](int, int k) { return b.c.honey * (k % 2 ? 0.9f : 1.08f); }, kStd);
            for (const float z : {-0.18f, 0.18f}) ring(b, {x, y, z}, {0, 0, 1}, 0.246f, 0.014f, b.c.steel, 16);
            rod(b, {x, y - 0.10f, 0.28f}, {x, y - 0.10f, 0.37f}, 0.017f, 0.014f, b.c.gold);
        }
}
void wallNet(Painter& b) { // a fishing net with floats, shells and an oar; back at local z = 0
    auto at = [](float u, float v) { return vec3(-0.75f + 1.5f * u, 2.05f - 0.75f * v - 0.35f * u * (1.0f - u) * 4.0f * (1.0f - 0.4f * v), 0.03f); };
    for (int i = 0; i <= 10; ++i) {
        const float t = static_cast<float>(i) / 10.0f;
        for (int k = 0; k < 6; ++k) {
            const float s = static_cast<float>(k) / 6.0f, e = static_cast<float>(k + 1) / 6.0f;
            rod(b, at(t, s), at(t, e), 0.006f, 0.006f, kRope * 0.9f, 3);
            if (i % 2 == 0) rod(b, at(s, t), at(e, t), 0.006f, 0.006f, kRope * 0.9f, 3);
        }
    }
    for (int i = 0; i < 6; ++i) ball(b, at(0.1f + 0.16f * static_cast<float>(i), 1.0f) + vec3(0, 0, 0.03f), vec3(0.045f), i % 2 ? b.c.coral : b.c.sea, 1);
    star(b, at(0.28f, 0.45f) + vec3(0, 0, 0.02f), 0.09f, b.c.sun);
    star(b, at(0.72f, 0.60f) + vec3(0, 0, 0.02f), 0.07f, b.c.coral);
    rod(b, {-0.85f, 1.25f, 0.06f}, {0.55f, 2.15f, 0.06f}, 0.020f, 0.020f, b.c.honey);
    b.box({0.70f, 2.245f, 0.06f}, {0.24f, 0.075f, 0.012f}, b.c.honey * 1.1f, kStd, {0.84f, 0.54f, 0});
}

// --- Upgrades for a ship

const vec3 kCopper{0.46f, 0.21f, 0.10f}, kMarble{0.66f, 0.65f, 0.62f};
void turnedLeg(Painter& b, vec3 at, float height, vec3 color, float r = 0.03f) {
    lathe(b, at, {{r * 0.7f, 0.0f}, {r * 1.3f, 0.10f * height}, {r * 0.8f, 0.2f * height}, {r * 1.2f, 0.75f * height}, {r * 1.5f, height}}, color, 9);
}
void range(Painter& b) { // two ovens, a rail for the towels, and a copper hood above
    b.box({0, 0.48f, 0}, {0.92f, 0.36f, 0.42f}, b.c.stove, kStd);
    b.box({0, 0.06f, -0.02f}, {0.88f, 0.06f, 0.36f}, kIron, kStd);
    b.box({0, 0.875f, 0}, {0.95f, 0.035f, 0.46f}, kIron * 2.2f, kStd);
    for (const float x : {-0.60f, 0.02f, 0.62f}) {
        const float w = x == 0.02f ? 0.24f : 0.27f;
        b.box({x, 0.46f, 0.42f}, {w, 0.25f, 0.022f}, b.c.stove * 1.25f, kStd);
        for (const float s : {-1.0f, 1.0f}) b.box({x + s * (w - 0.02f), 0.46f, 0.446f}, {0.012f, 0.25f, 0.006f}, kCopper, kStd);
        rod(b, {x - 0.15f, 0.66f, 0.475f}, {x + 0.15f, 0.66f, 0.475f}, 0.013f, 0.013f, kCopper * 1.2f);
        if (x < 0) disc(b, {x + 0.06f, 0.44f, 0.448f}, {0, 0, 1}, 0.0f, 0.13f, {0.15f, 0.042f, 0.006f}, MeshMaterial::Flame), ring(b, {x + 0.06f, 0.44f, 0.448f}, {0, 0, 1}, 0.135f, 0.014f, kCopper);
        else for (const float y : {0.38f, 0.44f, 0.50f}) b.box({x, y, 0.445f}, {0.13f, 0.010f, 0.004f}, kIron * 1.4f, kStd);
    }
    rod(b, {-0.88f, 0.80f, 0.52f}, {0.88f, 0.80f, 0.52f}, 0.013f, 0.013f, kCopper * 1.2f);
    b.box({0.40f, 0.66f, 0.535f}, {0.11f, 0.14f, 0.010f}, b.c.cream, kStd);
    b.box({0.40f, 0.57f, 0.546f}, {0.11f, 0.016f, 0.003f}, b.c.coral, kStd);
    // Hood: a pyramid on two brackets, with a band of rivets
    const float y0 = 1.62f, y1 = 1.92f, y2 = 2.08f;
    const std::array<std::array<vec3, 4>, 3> loop{{{vec3(-0.90f, y0, -0.46f), vec3(-0.90f, y0, 0.40f), vec3(0.90f, y0, 0.40f), vec3(0.90f, y0, -0.46f)},
                                                    {vec3(-0.34f, y1, -0.46f), vec3(-0.34f, y1, 0.02f), vec3(0.34f, y1, 0.02f), vec3(0.34f, y1, -0.46f)},
                                                    {vec3(-0.30f, y2, -0.46f), vec3(-0.30f, y2, -0.02f), vec3(0.30f, y2, -0.02f), vec3(0.30f, y2, -0.46f)}}};
    for (size_t r = 0; r < 2; ++r)
        for (size_t k = 0; k < 4; ++k) {
            b.flatQuad(loop[r][k], loop[r][(k + 1) % 4], loop[r + 1][(k + 1) % 4], loop[r + 1][k], kCopper * (k == 1 ? 1.15f : 0.95f), kStd);
            b.flatQuad(loop[r][k], loop[r + 1][k], loop[r + 1][(k + 1) % 4], loop[r][(k + 1) % 4], kCopper * 0.4f, kStd);
        }
    b.box({0, y0 - 0.02f, 0.40f}, {0.93f, 0.035f, 0.02f}, kCopper * 1.3f, kStd);
    for (const float s : {-1.0f, 1.0f}) b.box({s * 0.91f, y0 - 0.02f, -0.03f}, {0.02f, 0.035f, 0.43f}, kCopper * 1.3f, kStd);
    for (int i = 0; i < 11; ++i) ball(b, {-0.85f + 0.17f * static_cast<float>(i), y0 - 0.02f, 0.424f}, vec3(0.012f), b.c.gold, 0);
    b.box({0, 1.27f, -0.44f}, {0.92f, 0.37f, 0.018f}, b.c.enamel, kStd); // tiled back
    for (int i = 0; i < 9; ++i) for (int j = 0; j < 4; ++j) b.box({-0.80f + 0.20f * static_cast<float>(i), 0.99f + 0.18f * static_cast<float>(j), -0.418f}, {0.092f, 0.082f, 0.006f}, (i + j) % 3 ? b.c.white * 0.95f : b.c.sea * 1.1f, kStd);
    pot(b, {-0.50f, 0.91f, 0.02f}, 0.17f, kCopper, true);
    pot(b, {0.08f, 0.91f, -0.10f}, 0.13f, b.c.teal * 1.4f, false);
    lathe(b, {0.55f, 0.91f, 0.05f}, {{0.17f, 0.0f}, {0.19f, 0.045f}, {0.175f, 0.046f}, {0.16f, 0.012f}}, kIron * 1.6f, 18); // frying pan with eggs
    rod(b, {0.55f, 0.945f, 0.22f}, {0.60f, 0.965f, 0.45f}, 0.014f, 0.016f, b.c.walnut);
    for (const vec3 e : {vec3(0.50f, 0.927f, 0.08f), vec3(0.61f, 0.927f, 0.00f)}) ball(b, e, {0.062f, 0.008f, 0.055f}, b.c.white * 1.1f, 1), ball(b, e + vec3(0, 0.010f, 0), {0.025f, 0.014f, 0.025f}, b.c.sun * 1.1f, 1);
}
void farmSink(Painter& b) {
    b.box({0, 0.32f, -0.02f}, {0.70f, 0.32f, 0.28f}, b.c.front, kStd);
    for (const float x : {-0.35f, 0.35f}) { b.box({x, 0.30f, 0.265f}, {0.31f, 0.25f, 0.012f}, b.c.panel * 1.1f, kStd); ball(b, {x * 0.25f, 0.34f, 0.29f}, vec3(0.018f), b.c.gold, 1); }
    // The trough, open at the top
    for (const float s : {-1.0f, 1.0f}) { b.box({s * 0.66f, 0.76f, 0.02f}, {0.06f, 0.13f, 0.30f}, kMarble, kStd); b.box({0, 0.76f, 0.02f + s * 0.26f}, {0.62f, 0.13f, 0.045f}, kMarble * 1.05f, kStd); }
    b.box({0, 0.80f, 0.02f}, {0.61f, 0.012f, 0.23f}, b.c.sky * 0.9f, kStd);
    for (int i = 0; i < 7; ++i) ball(b, vec3(-0.25f, 0.82f, 0.02f) + aroundY(2.4f * static_cast<float>(i), 0.05f * std::sqrt(static_cast<float>(i))), vec3(0.035f), b.c.white, 1);
    b.box({0, 0.97f, -0.29f}, {0.72f, 0.09f, 0.025f}, kMarble, kStd);
    lathe(b, {0.12f, 0.88f, -0.25f}, {{0.05f, 0.0f}, {0.035f, 0.03f}, {0.035f, 0.24f}, {0.05f, 0.26f}, {0.02f, 0.31f}}, kIron * 1.8f, 12); // hand pump
    b.tube({{0.12f, 1.06f, -0.25f}, {0.12f, 1.09f, -0.15f}, {0.12f, 1.03f, -0.08f}}, {0.026f, 0.026f, 0.022f}, 8, [](int, int) { return kIron * 1.8f; }, kStd);
    b.tube({{0.12f, 1.17f, -0.25f}, {0.24f, 1.25f, -0.25f}, {0.36f, 1.12f, -0.25f}}, {0.014f, 0.014f, 0.018f}, 7, [](int, int) { return kIron * 1.8f; }, kStd);
    for (int i = 0; i < 4; ++i) disc(b, {-0.50f + 0.035f * static_cast<float>(i), 1.00f, -0.20f + 0.01f * static_cast<float>(i)}, glm::normalize(vec3(1, 0.2f, 0.3f)), 0.0f, 0.10f, i % 2 ? b.c.white : b.c.sea, kStd, 18);
}
void iceBox(Painter& b) {
    b.box({0, 0.75f, 0}, {0.42f, 0.67f, 0.30f}, b.c.honey * 0.95f, kStd);
    b.box({0, 1.43f, 0.005f}, {0.45f, 0.025f, 0.325f}, b.c.honey * 1.3f, kStd);
    b.box({0, 0.05f, 0}, {0.43f, 0.05f, 0.31f}, b.c.walnut * 1.5f, kStd);
    for (const auto& [y, h] : {std::pair(1.17f, 0.20f), std::pair(0.52f, 0.37f)}) {
        b.box({0, y, 0.305f}, {0.37f, h, 0.016f}, b.c.honey * 1.2f, kStd);
        b.box({0, y, 0.322f}, {0.27f, h - 0.09f, 0.006f}, b.c.honey * 1.0f, kStd);
        for (const float s : {-1.0f, 1.0f}) b.box({-0.34f, y + s * (h - 0.07f), 0.326f}, {0.05f, 0.025f, 0.008f}, b.c.gold, kStd);
        b.box({0.32f, y, 0.330f}, {0.022f, 0.06f, 0.012f}, b.c.gold, kStd);
        rod(b, {0.32f, y, 0.345f}, {0.24f, y - 0.02f, 0.355f}, 0.011f, 0.014f, b.c.gold);
    }
    disc(b, {0, 1.17f, 0.329f}, {0, 0, 1}, 0.0f, 0.055f, b.c.gold, kStd, 16);
    lathe(b, {-0.18f, 1.455f, 0}, {{0.09f, 0.0f}, {0.11f, 0.08f}, {0.09f, 0.20f}, {0.05f, 0.24f}, {0.06f, 0.29f}}, b.c.white, 14); // milk jug
    lathe(b, {0.18f, 1.455f, 0.02f}, {{0.15f, 0.0f}, {0.16f, 0.012f}}, b.c.white, 18);
    ball(b, {0.18f, 1.50f, 0.02f}, {0.12f, 0.045f, 0.075f}, b.c.sun * 1.05f); // butter
}
void butcherBlock(Painter& b) {
    for (const float x : {-0.47f, 0.47f}) for (const float z : {-0.32f, 0.32f}) turnedLeg(b, {x, 0, z}, 0.72f, b.c.walnut * 1.5f, 0.045f);
    for (int i = 0; i < 8; ++i) b.box({-0.507f + 0.145f * static_cast<float>(i), 0.82f, 0}, {0.0725f, 0.10f, 0.42f}, b.c.honey * (i % 2 ? 1.15f : 1.4f), kStd);
    b.box({0, 0.24f, 0}, {0.50f, 0.018f, 0.34f}, b.c.honey, kStd);
    for (const float x : {-0.28f, 0.10f}) { lathe(b, {x, 0.26f, 0}, {{0.15f, 0.0f}, {0.17f, 0.10f}, {0.165f, 0.20f}}, b.c.cream * 0.62f, 14); for (int i = 0; i < 6; ++i) ball(b, vec3(x, 0.46f, 0) + aroundY(1.05f * static_cast<float>(i), 0.085f), vec3(0.055f), x < 0 ? vec3(0.50f, 0.36f, 0.18f) : i % 2 ? vec3(0.62f, 0.22f, 0.03f) : kLeaf * 1.6f, 1); }
    b.box({0.12f, 0.932f, 0.06f}, {0.24f, 0.012f, 0.15f}, b.c.walnut * 1.8f, kStd);
    ball(b, {0.06f, 0.99f, 0.05f}, {0.13f, 0.055f, 0.05f}, vec3(0.22f, 0.28f, 0.31f)); // a fish
    b.flatTri({-0.05f, 0.99f, 0.05f}, {-0.13f, 1.0f, 0.12f}, {-0.13f, 1.0f, -0.02f}, vec3(0.20f, 0.26f, 0.29f), kStd);
    b.box({0.33f, 0.955f, 0.02f}, {0.012f, 0.012f, 0.10f}, b.c.walnut, kStd); b.box({0.33f, 0.953f, -0.16f}, {0.026f, 0.003f, 0.09f}, b.c.steel * 2.4f, kStd);
    for (int i = 0; i < 3; ++i) ball(b, {-0.32f + 0.09f * static_cast<float>(i), 0.955f, -0.18f + 0.06f * static_cast<float>(i % 2)}, vec3(0.042f), i == 1 ? b.c.white : kCoral, 1);
}
void anvil(Painter& b) { // on its block, with a horseshoe on the go
    lathe(b, {0, 0, 0}, {{0.27f, 0.0f}, {0.25f, 0.06f}, {0.24f, 0.495f}, {0.01f, 0.50f}}, b.c.honey * 0.85f, 12);
    for (const float y : {0.08f, 0.40f}) lathe(b, {0, y, 0}, {{0.255f, 0.0f}, {0.262f, 0.01f}, {0.262f, 0.045f}, {0.25f, 0.055f}}, b.c.steel, 14);
    const vec3 iron = b.c.steel * 0.85f;
    b.box({0, 0.535f, 0}, {0.17f, 0.035f, 0.13f}, iron, kStd);
    b.box({0, 0.62f, 0}, {0.09f, 0.06f, 0.075f}, iron, kStd);
    b.box({0.02f, 0.73f, 0}, {0.22f, 0.06f, 0.10f}, iron * 1.15f, kStd);
    b.cone({-0.19f, 0.74f, 0}, {-0.44f, 0.775f, 0}, 0.085f, 9, iron * 1.15f, kStd);
    for (int i = 0; i < 9; ++i) { const float a = kPi * (0.15f + 0.2125f * static_cast<float>(i)); ball(b, {0.06f + 0.055f * std::sin(a), 0.80f, 0.06f * std::cos(a)}, {0.018f, 0.012f, 0.018f}, vec3(0.75f, 0.20f, 0.05f), 0); }
    rod(b, {0.02f, 0.81f, 0.08f}, {0.26f, 0.83f, 0.20f}, 0.013f, 0.013f, b.c.walnut * 1.8f, 6); // hammer
    b.box({0.02f, 0.825f, 0.08f}, {0.028f, 0.03f, 0.055f}, b.c.steel * 1.5f, kStd);
}
void barberChair(Painter& b) { // a heavy iron foot, a deep seat, a rest for the neck
    const vec3 cloth = b.c.leather, iron = b.c.steel;
    lathe(b, {0, 0, 0}, {{0.27f, 0.0f}, {0.27f, 0.025f}, {0.20f, 0.05f}, {0.07f, 0.09f}, {0.055f, 0.33f}, {0.12f, 0.36f}}, iron, 20);
    ring(b, {0, 0.055f, 0}, {0, 1, 0}, 0.235f, 0.012f, b.c.gold, 28);
    b.box({0, 0.375f, 0.02f}, {0.26f, 0.022f, 0.26f}, b.c.walnut * 1.4f, kStd);
    cushion(b, {0, 0.46f, 0.04f}, {0.27f, 0.075f, 0.28f}, cloth, 4.0f, 3);
    cushion(b, {0, 0.83f, -0.27f}, {0.255f, 0.34f, 0.075f}, cloth * 1.05f, 4.0f, 3);
    for (const float up : {0.68f, 0.83f, 0.98f}) for (const float x : {-0.11f, 0.0f, 0.11f}) ball(b, {x, up, -0.195f}, vec3(0.011f), b.c.gold, 1);
    rod(b, {0, 1.14f, -0.29f}, {0, 1.27f, -0.31f}, 0.016f, 0.016f, iron * 1.4f, 8);
    cushion(b, {0, 1.31f, -0.29f}, {0.135f, 0.060f, 0.055f}, cloth, 3.0f, 2);
    for (const float x : {-0.31f, 0.31f}) {
        rod(b, {x, 0.40f, 0.20f}, {x, 0.67f, 0.22f}, 0.016f, 0.016f, iron * 1.4f, 8);
        rod(b, {x, 0.40f, -0.20f}, {x, 0.67f, -0.24f}, 0.016f, 0.016f, iron * 1.4f, 8);
        b.box({x, 0.68f, 0.0f}, {0.045f, 0.020f, 0.27f}, b.c.walnut * 1.6f, kStd);
        rod(b, {0.65f * x, 0.37f, 0.24f}, {0.60f * x, 0.14f, 0.42f}, 0.014f, 0.014f, iron * 1.4f, 8);
    }
    b.box({0, 0.135f, 0.44f}, {0.20f, 0.014f, 0.085f}, iron, kStd, {1, 0, 0}, {0, 1, -0.25f});
    b.box({0.30f, 0.735f, -0.10f}, {0.075f, 0.040f, 0.12f}, b.c.white, kStd); // a towel
}
void barberMirror(Painter& b) { // a cabinet with everything to hand, and a mirror over it
    const vec3 wood = b.c.honey;
    b.box({0, 0.41f, 0}, {0.65f, 0.38f, 0.20f}, wood, kStd);
    b.box({0, 0.03f, -0.01f}, {0.62f, 0.03f, 0.18f}, b.c.walnut, kStd);
    b.box({0, 0.82f, 0.01f}, {0.68f, 0.025f, 0.22f}, b.c.white, kStd);
    for (const float x : {-0.42f, 0.0f, 0.42f}) {
        b.box({x, 0.66f, 0.203f}, {0.185f, 0.085f, 0.008f}, wood * 1.25f, kStd);
        b.box({x, 0.31f, 0.203f}, {0.185f, 0.225f, 0.008f}, wood * 1.18f, kStd);
        ball(b, {x, 0.66f, 0.222f}, vec3(0.016f), b.c.gold, 1);
        ball(b, {x + 0.13f, 0.36f, 0.222f}, vec3(0.014f), b.c.gold, 1);
    }
    // The mirror: a plain frame with a carved top
    b.box({0, 1.44f, -0.19f}, {0.50f, 0.52f, 0.022f}, b.c.walnut * 1.7f, kStd);
    b.box({0, 1.44f, -0.166f}, {0.435f, 0.455f, 0.004f}, b.c.sky * 1.35f, kStd);
    for (const auto& [k, wide] : {std::pair(-0.16f, 0.045f), std::pair(-0.03f, 0.016f)}) b.box({k, 1.50f, -0.1615f}, {wide, 0.27f, 0.0025f}, b.c.white * 1.1f, kStd, {1, 0, 0}, {0.45f, 1, 0}); // light on the glass
    lathe(b, {0, 1.96f, -0.19f}, {{0.16f, 0.0f}, {0.13f, 0.05f}, {0.05f, 0.09f}, {0.02f, 0.12f}}, b.c.walnut * 1.7f, 12);
    ball(b, {0, 2.09f, -0.19f}, vec3(0.03f), b.c.gold, 1);
    // Bottles, a bowl with its brush, scissors and a comb
    for (int i = 0; i < 4; ++i) bottle(b, {-0.58f + 0.115f * static_cast<float>(i), 0.845f, -0.08f + 0.05f * static_cast<float>(i % 2)}, kGlass[static_cast<size_t>(i) % 5], 0.80f + 0.12f * static_cast<float>(i % 3));
    lathe(b, {0.42f, 0.845f, -0.02f}, {{0.040f, 0.0f}, {0.070f, 0.03f}, {0.082f, 0.075f}, {0.074f, 0.076f}, {0.055f, 0.03f}}, b.c.sea, 16);
    ball(b, {0.42f, 0.905f, -0.02f}, {0.060f, 0.022f, 0.060f}, b.c.white * 1.1f, 2);
    rod(b, {0.44f, 0.90f, -0.01f}, {0.52f, 1.01f, 0.02f}, 0.013f, 0.017f, b.c.walnut * 1.8f, 8);
    for (const float s : {-1.0f, 1.0f}) {
        rod(b, {0.10f - 0.045f * s, 0.852f, 0.05f}, {0.10f + 0.050f * s, 0.852f, 0.17f}, 0.006f, 0.003f, b.c.steel * 2.0f, 5);
        ring(b, {0.10f - 0.060f * s, 0.852f, 0.035f}, {0, 1, 0}, 0.020f, 0.005f, b.c.steel * 1.6f, 10);
    }
    b.box({0.25f, 0.852f, 0.10f}, {0.075f, 0.005f, 0.018f}, b.c.walnut * 1.5f, kStd, {1, 0, 0.3f});
}
void loom(Painter& b) { // the front beam towards +Z, where the weaver stands
    const vec3 wood = b.c.honey * 1.1f, dark = b.c.walnut * 1.6f;
    for (const float x : {-0.74f, 0.74f}) {
        b.box({x, 0.78f, -0.18f}, {0.045f, 0.78f, 0.05f}, wood, kStd);
        b.box({x, 0.42f, 0.40f}, {0.045f, 0.42f, 0.05f}, wood, kStd);
        b.box({x, 0.12f, 0.08f}, {0.035f, 0.05f, 0.42f}, dark, kStd), b.box({x, 0.76f, 0.10f}, {0.035f, 0.045f, 0.32f}, dark, kStd);
        b.box({x, 0.60f, -0.46f}, {0.035f, 0.05f, 0.28f}, dark, kStd);
    }
    b.box({0, 1.53f, -0.18f}, {0.80f, 0.05f, 0.06f}, wood, kStd);
    for (const vec3 p : {vec3(0, 0.80f, 0.42f), vec3(0, 0.72f, -0.46f)}) rod(b, p - vec3(0.72f, 0, 0), p + vec3(0.72f, 0, 0), 0.055f, 0.055f, dark, 10);
    const std::array<vec3, 5> yarn{b.c.coral * 1.4f, b.c.cream * 0.75f, b.c.teal * 1.5f, b.c.cream * 0.75f, b.c.sun * 0.8f};
    for (int i = 0; i < 40; ++i) b.box({-0.585f + 0.03f * static_cast<float>(i), 0.815f, -0.20f}, {0.0035f, 0.0035f, 0.26f}, b.c.cream * 0.9f, kStd, {1, 0, 0}, {0, 1, 0.12f});
    for (int i = 0; i < 9; ++i) b.box({0, 0.852f, 0.40f - 0.04f * static_cast<float>(i)}, {0.60f, 0.006f, 0.0195f}, yarn[static_cast<size_t>(i) % 5], kStd); // the cloth so far
    for (int i = 0; i < 5; ++i) b.box({0, 0.62f - 0.085f * static_cast<float>(i), 0.478f}, {0.60f, 0.042f, 0.006f}, yarn[static_cast<size_t>(i + 2) % 5], kStd);
    for (const float z : {-0.10f, -0.24f}) { // heddles
        for (const float y : {1.10f, 0.62f}) b.box({0, y, z}, {0.66f, 0.022f, 0.012f}, wood, kStd);
        for (int i = 0; i < 20; ++i) b.box({-0.57f + 0.06f * static_cast<float>(i), 0.86f, z}, {0.003f, 0.23f, 0.003f}, b.c.white * 0.8f, kStd);
        for (const float x : {-0.4f, 0.4f}) rod(b, {x, 1.12f, z}, {x, 1.50f, -0.18f}, 0.006f, 0.006f, b.c.cream * 0.6f, 4);
    }
    ball(b, {0.30f, 0.885f, 0.12f}, {0.13f, 0.022f, 0.032f}, dark, 1); // shuttle
    for (int i = 0; i < 4; ++i) ball(b, {-0.45f + 0.27f * static_cast<float>(i), 0.10f, 0.12f}, vec3(0.10f), yarn[static_cast<size_t>(i) % 5], 1);
}
void millstone(Painter& b) {
    const vec3 stone = vec3(0.34f, 0.32f, 0.28f);
    lathe(b, {0, 0, 0}, {{0.60f, 0.0f}, {0.60f, 0.36f}, {0.57f, 0.375f}, {0.01f, 0.38f}}, b.c.honey, 16); // the vat
    for (const float y : {0.05f, 0.28f}) lathe(b, {0, y, 0}, {{0.59f, 0.0f}, {0.612f, 0.01f}, {0.612f, 0.05f}, {0.59f, 0.06f}}, b.c.steel, 18);
    lathe(b, {0, 0.38f, 0}, {{0.50f, 0.0f}, {0.52f, 0.02f}, {0.52f, 0.15f}, {0.49f, 0.165f}, {0.01f, 0.17f}}, stone, 20);
    for (int i = 0; i < 8; ++i) { const vec3 p = aroundY(0.785f * static_cast<float>(i), 0.30f, 0.548f); b.box(p, {0.18f, 0.005f, 0.010f}, stone * 0.6f, kStd, glm::normalize(vec3(p.x, 0, p.z))); }
    for (const float s : {-1.0f, 1.0f}) b.box({s * 0.42f, 0.66f, 0}, {0.03f, 0.28f, 0.03f}, b.c.walnut * 1.7f, kStd);
    for (int i = 0; i < 4; ++i) { // hopper
        const float a = 0.5f * kPi * static_cast<float>(i);
        const vec3 u{std::cos(a), 0, std::sin(a)}, v{-u.z, 0, u.x}, lo{0, 0.62f, 0}, hi{0, 0.90f, 0};
        for (const float side : {1.0f, -1.0f}) { const vec3 p = lo + (u - v) * 0.07f, q = lo + (u + v) * 0.07f, r = hi + (u + v) * 0.27f, t = hi + (u - v) * 0.27f; side > 0 ? b.flatQuad(p, t, r, q, b.c.honey * 1.2f, kStd) : b.flatQuad(p, q, r, t, b.c.honey * 0.8f, kStd); }
    }
    b.box({0, 0.84f, 0}, {0.20f, 0.012f, 0.20f}, vec3(0.62f, 0.47f, 0.22f), kStd); // grain
    ball(b, {0.0f, 0.37f, 0.52f}, {0.22f, 0.05f, 0.08f}, b.c.white * 0.95f, 2);
}
void spiceRack(Painter& b) {
    const std::array<vec3, 6> spice{vec3(0.45f, 0.10f, 0.03f), vec3(0.46f, 0.30f, 0.06f), kLeaf * 0.7f, vec3(0.20f, 0.10f, 0.05f), vec3(0.60f, 0.52f, 0.36f), vec3(0.30f, 0.05f, 0.04f)};
    b.box({0, 1.55f, 0.012f}, {0.42f, 0.23f, 0.012f}, b.c.honey * 0.9f, kStd);
    for (const float x : {-0.41f, 0.41f}) b.box({x, 1.55f, 0.06f}, {0.014f, 0.23f, 0.06f}, b.c.honey * 1.2f, kStd);
    for (const float y : {1.35f, 1.56f}) {
        b.box({0, y, 0.06f}, {0.41f, 0.012f, 0.06f}, b.c.honey * 1.2f, kStd);
        rod(b, {-0.41f, y + 0.07f, 0.115f}, {0.41f, y + 0.07f, 0.115f}, 0.007f, 0.007f, b.c.gold);
        for (int i = 0; i < 7; ++i) {
            const vec3 p{-0.33f + 0.11f * static_cast<float>(i), y + 0.012f, 0.062f};
            lathe(b, p, {{0.034f, 0.0f}, {0.038f, 0.01f}, {0.038f, 0.085f}, {0.026f, 0.10f}}, spice[static_cast<size_t>(i + (y > 1.5f ? 3 : 0)) % 6], 10);
            lathe(b, p + vec3(0, 0.10f, 0), {{0.032f, 0.0f}, {0.030f, 0.025f}}, b.c.walnut * 1.6f, 9);
        }
    }
}
void coffeePot(Painter& b) {
    b.box({0, 0.010f, 0}, {0.17f, 0.010f, 0.12f}, b.c.walnut * 1.6f, kStd);
    lathe(b, {-0.03f, 0.02f, -0.02f}, {{0.062f, 0.0f}, {0.075f, 0.04f}, {0.050f, 0.17f}, {0.055f, 0.20f}, {0.03f, 0.235f}, {0.010f, 0.24f}, {0.016f, 0.27f}}, kCopper * 1.1f, 16);
    b.tube({{-0.09f, 0.09f, -0.02f}, {-0.14f, 0.14f, -0.02f}, {-0.155f, 0.21f, -0.02f}}, {0.020f, 0.014f, 0.010f}, 8, [](int, int) { return kCopper * 1.1f; }, kStd);
    b.tube({{0.02f, 0.20f, -0.02f}, {0.09f, 0.20f, -0.02f}, {0.09f, 0.09f, -0.02f}, {0.04f, 0.07f, -0.02f}}, {0.009f, 0.010f, 0.010f, 0.009f}, 7, [&](int, int) { return b.c.walnut; }, kStd);
    mug(b, {0.11f, 0.02f, 0.06f}, b.c.sea);
    mug(b, {-0.09f, 0.02f, 0.075f}, b.c.coral);
}
void copperTub(Painter& b) { // high at both ends, on an oak cradle
    constexpr int kSteps = 32;
    const std::array<glm::vec2, 7> profile{{{0.74f, 0.09f}, {0.78f, 0.14f}, {0.84f, 0.34f}, {0.95f, 0.60f}, {1.0f, 0.63f}, {0.95f, 0.64f}, {0.86f, 0.48f}}};
    for (size_t r = 0; r + 1 < profile.size(); ++r)
        for (int i = 0; i < kSteps; ++i) {
            auto at = [&](size_t k, int s) {
                const float a = 2.0f * kPi * static_cast<float>(s) / kSteps, end = std::pow(std::abs(std::sin(a)), 3.0f);
                return vec3(0.48f * std::cos(a) * profile[k].x, profile[k].y * (1.0f + 0.17f * end * (profile[k].y > 0.3f ? 1.0f : 0.0f)), 0.93f * std::sin(a) * profile[k].x);
            };
            b.flatQuad(at(r, i), at(r + 1, i), at(r + 1, i + 1), at(r, i + 1), r >= 5 ? b.c.steel * 1.8f : kCopper * (i % 2 ? 1.0f : 1.1f), kStd);
        }
    for (const float z : {-0.48f, 0.48f}) b.box({0, 0.06f, z}, {0.42f, 0.06f, 0.055f}, b.c.walnut * 1.6f, kStd);
    ball(b, {0, 0.52f, 0}, {0.405f, 0.012f, 0.79f}, b.c.sky, 3);
    for (int i = 0; i < 30; ++i) {
        const vec3 p = aroundY(2.4f * static_cast<float>(i), 0.060f * std::sqrt(static_cast<float>(i)));
        ball(b, {p.x, 0.54f + b.rng().range(0.0f, 0.06f), 1.6f * p.z + 0.20f}, vec3(b.rng().range(0.04f, 0.09f)), b.c.white * 1.05f, 1);
    }
    // A tray across it with a book and a cup, taps at the side
    b.box({0, 0.665f, -0.28f}, {0.52f, 0.013f, 0.09f}, b.c.honey * 1.3f, kStd);
    book(b, {-0.12f, 0.692f, -0.28f}, {0.09f, 0.014f, 0.065f}, b.c.teal * 1.4f);
    mug(b, {0.20f, 0.678f, -0.28f}, b.c.cream);
    for (const float z : {-0.07f, 0.07f}) rod(b, {-0.49f, 0.0f, 0.35f + z}, {-0.49f, 0.78f, 0.35f + z}, 0.014f, 0.014f, b.c.gold), ring(b, {-0.49f, 0.80f, 0.35f + z}, {0, 1, 0}, 0.028f, 0.009f, b.c.gold, 10);
    b.tube({{-0.49f, 0.72f, 0.35f}, {-0.42f, 0.78f, 0.35f}, {-0.34f, 0.74f, 0.35f}}, {0.018f, 0.018f, 0.016f}, 8, [&](int, int) { return b.c.gold; }, kStd);
}
void highTankToilet(Painter& b) {
    lathe(b, {0, 0, 0.05f}, {{0.15f, 0.0f}, {0.16f, 0.03f}, {0.10f, 0.12f}, {0.12f, 0.22f}, {0.21f, 0.38f}, {0.215f, 0.40f}, {0.16f, 0.40f}, {0.10f, 0.30f}}, b.c.white * 1.05f, 22);
    disc(b, {0, 0.33f, 0.05f}, {0, 1, 0}, 0.0f, 0.13f, b.c.sky);
    ring(b, {0, 0.42f, 0.05f}, {0, 1, 0}, 0.175f, 0.032f, b.c.walnut * 1.9f, 26);
    b.sphere({0, 0.64f, -0.15f}, {0.20f, 0.21f, 0.022f}, 3, [&](vec3) { return b.c.walnut * 1.9f; }, kStd);
    rod(b, {0, 0.34f, -0.30f}, {0, 1.58f, -0.30f}, 0.026f, 0.026f, b.c.gold, 10);
    for (const float y : {0.75f, 1.25f}) lathe(b, {0, y, -0.30f}, {{0.026f, 0.0f}, {0.038f, 0.01f}, {0.038f, 0.03f}, {0.026f, 0.04f}}, b.c.gold * 1.2f, 10);
    b.box({0, 1.76f, -0.25f}, {0.27f, 0.17f, 0.12f}, b.c.honey * 0.95f, kStd);
    b.box({0, 1.945f, -0.25f}, {0.30f, 0.022f, 0.14f}, b.c.honey * 1.3f, kStd);
    b.box({0, 1.76f, -0.126f}, {0.19f, 0.10f, 0.006f}, b.c.honey * 1.15f, kStd);
    for (const float s : {-1.0f, 1.0f}) b.tube({{s * 0.22f, 1.58f, -0.18f}, {s * 0.22f, 1.50f, -0.30f}, {s * 0.22f, 1.40f, -0.36f}}, {0.014f, 0.014f, 0.010f}, 7, [](int, int) { return kIron * 2.0f; }, kStd);
    rod(b, {0.24f, 1.70f, -0.10f}, {0.24f, 1.12f, -0.10f}, 0.005f, 0.005f, b.c.gold, 4); // the chain
    lathe(b, {0.24f, 1.03f, -0.10f}, {{0.012f, 0.0f}, {0.024f, 0.03f}, {0.012f, 0.09f}}, b.c.white * 1.1f, 9);
    rod(b, {-0.29f, 0.62f, -0.06f}, {-0.29f, 0.62f, 0.10f}, 0.055f, 0.055f, b.c.white * 1.05f, 12);
    rod(b, {-0.29f, 0.0f, 0.02f}, {-0.29f, 0.62f, 0.02f}, 0.012f, 0.012f, b.c.gold);
}
void marbleBasin(Painter& b) {
    for (const float x : {-0.56f, 0.56f}) for (const float z : {-0.18f, 0.20f}) turnedLeg(b, {x, 0, z}, 0.74f, b.c.gold, 0.028f);
    b.box({0, 0.15f, 0}, {0.56f, 0.012f, 0.20f}, b.c.walnut * 1.7f, kStd);
    for (int i = 0; i < 4; ++i) rod(b, {-0.40f + 0.12f * static_cast<float>(i), 0.215f, -0.14f}, {-0.40f + 0.12f * static_cast<float>(i), 0.215f, 0.14f}, 0.052f, 0.052f, i % 2 ? b.c.white : b.c.sea, 12); // rolled towels
    b.box({0, 0.80f, 0}, {0.66f, 0.06f, 0.28f}, kMarble * 1.08f, kStd);
    for (int i = 0; i < 6; ++i) b.box({-0.5f + 0.2f * static_cast<float>(i), 0.8605f, 0.03f * static_cast<float>(i % 3 - 1)}, {0.10f, 0.0008f, 0.004f}, kMarble * 0.6f, kStd, {1, 0, 0.6f - 0.25f * static_cast<float>(i % 4)}); // veins
    lathe(b, {0, 0.85f, 0.03f}, {{0.22f, 0.012f}, {0.235f, 0.030f}, {0.20f, 0.030f}, {0.18f, 0.014f}}, b.c.white * 1.05f, 24);
    disc(b, {0, 0.866f, 0.03f}, {0, 1, 0}, 0.0f, 0.19f, b.c.sky, kStd, 22);
    b.tube({{0, 0.86f, -0.22f}, {0, 1.02f, -0.22f}, {0, 1.05f, -0.14f}, {0, 0.99f, -0.08f}}, {0.018f, 0.018f, 0.018f, 0.016f}, 8, [&](int, int) { return b.c.gold; }, kStd);
    for (const float x : {-0.12f, 0.12f}) lathe(b, {x, 0.86f, -0.20f}, {{0.022f, 0.0f}, {0.012f, 0.04f}, {0.030f, 0.06f}, {0.030f, 0.075f}}, b.c.gold, 8);
    // An arched mirror in a gold frame
    b.sphere({0, 1.48f, -0.255f}, {0.36f, 0.44f, 0.018f}, 4, [&](vec3) { return b.c.gold; }, kStd);
    b.sphere({0, 1.48f, -0.248f}, {0.32f, 0.40f, 0.020f}, 4, [&](vec3 d) { return b.c.sky * (d.x + d.y > 0.2f && d.x + d.y < 0.45f ? 1.55f : 1.2f); }, kStd);
    ball(b, {0, 1.94f, -0.25f}, vec3(0.045f), b.c.gold * 1.2f, 1);
    lathe(b, {0.48f, 0.86f, -0.05f}, {{0.03f, 0.0f}, {0.045f, 0.05f}, {0.018f, 0.12f}, {0.024f, 0.14f}}, b.c.lilac, 10);
    lathe(b, {0.38f, 0.86f, -0.10f}, {{0.028f, 0.0f}, {0.034f, 0.06f}, {0.014f, 0.10f}, {0.02f, 0.12f}}, b.c.sea, 10);
    ball(b, {-0.46f, 0.88f, 0.04f}, {0.045f, 0.022f, 0.03f}, b.c.pink, 1);
}
void linenShelf(Painter& b) {
    for (const float x : {-0.40f, 0.40f}) for (const float z : {-0.17f, 0.17f}) rod(b, {x, 0, z}, {x, 1.40f, z}, 0.020f, 0.018f, b.c.honey * 1.1f, 7);
    const std::array<vec3, 4> towel{b.c.white, b.c.sea, b.c.cream, b.c.coral};
    for (int s = 0; s < 4; ++s) {
        const float y = 0.16f + 0.38f * static_cast<float>(s);
        b.box({0, y, 0}, {0.40f, 0.014f, 0.18f}, b.c.honey * 1.25f, kStd);
        if (s == 3) break;
        if (s == 1) { lathe(b, {-0.18f, y + 0.014f, 0}, {{0.14f, 0.0f}, {0.16f, 0.09f}, {0.155f, 0.18f}}, b.c.cream * 0.62f, 14); for (int i = 0; i < 5; ++i) ball(b, vec3(-0.18f, y + 0.19f, 0) + aroundY(1.25f * static_cast<float>(i), 0.075f), vec3(0.05f), towel[static_cast<size_t>(i) % 3], 1); }
        for (int i = 0; i < 4; ++i) for (const float x : {-0.20f, 0.20f}) if (s != 1 || x > 0) cushion(b, {x, y + 0.045f + 0.058f * static_cast<float>(i), 0}, {0.17f, 0.029f, 0.15f}, towel[static_cast<size_t>(i + s + (x > 0)) % 4], 6.0f, 1);
    }
    planter(b, {0.22f, 1.314f, 0}, 0.07f, b.c.sun);
    for (int i = 0; i < 9; ++i) ball(b, vec3(0.22f, 1.43f, 0) + aroundY(2.4f * static_cast<float>(i), 0.022f * std::sqrt(static_cast<float>(i)), 0.02f * static_cast<float>(i % 3)), vec3(0.03f), kLeaf * (i % 2 ? 1.6f : 1.2f), 1);
    lathe(b, {-0.20f, 1.314f, 0}, {{0.05f, 0.0f}, {0.055f, 0.10f}, {0.03f, 0.13f}}, b.c.sky, 10);
}
void foldingScreen(Painter& b) {
    for (int i = 0; i < 3; ++i) {
        const float s = i % 2 ? 1.0f : -1.0f, x = 0.505f * static_cast<float>(i - 1);
        const vec3 along = glm::normalize(vec3(1, 0, -s * 0.38f)), n = glm::cross(along, vec3(0, 1, 0));
        const vec3 c{x, 0.84f, 0};
        b.box(c, {0.265f, 0.76f, 0.012f}, b.c.cream, kStd, along);
        for (const float e : {-1.0f, 1.0f}) b.box(c + along * (e * 0.255f), {0.020f, 0.81f, 0.020f}, b.c.walnut * 1.6f, kStd, along);
        for (const float y : {0.12f, 0.58f, 1.60f}) b.box({c.x, y, c.z}, {0.265f, 0.022f, 0.018f}, b.c.walnut * 1.6f, kStd, along);
        for (const float f : {-1.0f, 1.0f}) { // reeds and a sun, painted on
            const vec3 out = n * (f * 0.0135f);
            disc(b, c + vec3(0, 0.45f, 0) + along * (0.08f * s) + out, n * f, 0.0f, 0.085f, b.c.coral, kStd, 18);
            for (int k = 0; k < 5; ++k) { const float u = -0.17f + 0.085f * static_cast<float>(k); b.box(c + vec3(0, -0.02f + 0.05f * static_cast<float>(k % 3), 0) + along * u + out, {0.005f, 0.20f + 0.05f * static_cast<float>(k % 3), 0.0015f}, b.c.teal * 1.5f, kStd, along, {0.12f * (static_cast<float>(k) - 2.0f), 1, 0}); }
        }
    }
}
void sofa(Painter& b) {
    b.box({0, 0.19f, -0.02f}, {1.00f, 0.09f, 0.36f}, b.c.walnut * 1.5f, kStd);
    for (const float x : {-0.93f, 0.93f}) for (const float z : {-0.32f, 0.30f}) lathe(b, {x, 0, z}, {{0.022f, 0.0f}, {0.04f, 0.11f}}, b.c.walnut, 8);
    const vec3 cloth = b.c.leather;
    cushion(b, {0, 0.63f, -0.30f}, {0.98f, 0.36f, 0.13f}, cloth, 5.0f, 3);
    for (const float x : {-0.94f, 0.94f}) cushion(b, {x, 0.47f, 0.0f}, {0.12f, 0.21f, 0.40f}, cloth * 1.05f, 4.0f, 3);
    for (const float x : {-0.55f, 0.0f, 0.55f}) cushion(b, {x, 0.37f, 0.07f}, {0.275f, 0.10f, 0.32f}, cloth * 1.15f, 5.0f, 3);
    for (int i = 0; i < 7; ++i) for (const float y : {0.60f, 0.78f}) ball(b, {-0.75f + 0.25f * static_cast<float>(i), y, -0.168f}, vec3(0.014f), b.c.gold, 0);
    cushion(b, {-0.70f, 0.58f, -0.06f}, {0.17f, 0.16f, 0.07f}, b.c.sun, 3.0f);
    cushion(b, {0.72f, 0.58f, -0.06f}, {0.17f, 0.16f, 0.07f}, b.c.sea, 3.0f);
    // A knitted throw over the back
    for (int i = 0; i < 6; ++i) {
        const vec3 c = i % 2 ? b.c.cream : b.c.coral;
        const float x = 0.18f + 0.07f * static_cast<float>(i);
        b.box({x, 0.78f, -0.155f}, {0.034f, 0.20f, 0.008f}, c, kStd);
        b.box({x, 0.993f, -0.30f}, {0.034f, 0.010f, 0.14f}, c, kStd);
    }
}
void potBellyStove(Painter& b) {
    lathe(b, {0, 0, 0}, {{0.31f, 0.0f}, {0.32f, 0.03f}, {0.30f, 0.035f}}, b.c.coral * 0.55f, 18); // hearth plate
    for (int i = 0; i < 4; ++i) rod(b, aroundY(0.785f + 1.571f * static_cast<float>(i), 0.20f, 0.03f), aroundY(0.785f + 1.571f * static_cast<float>(i), 0.13f, 0.18f), 0.018f, 0.026f, kIron * 1.6f);
    lathe(b, {0, 0.16f, 0}, {{0.14f, 0.0f}, {0.17f, 0.03f}, {0.17f, 0.08f}, {0.25f, 0.20f}, {0.26f, 0.32f}, {0.19f, 0.46f}, {0.17f, 0.50f}, {0.22f, 0.51f}, {0.22f, 0.54f}, {0.10f, 0.56f}}, kIron * 1.7f, 20);
    for (const float y : {0.27f, 0.62f}) ring(b, {0, y, 0}, {0, 1, 0}, y < 0.4f ? 0.185f : 0.20f, 0.012f, b.c.gold, 24);
    b.box({0, 0.43f, 0.245f}, {0.105f, 0.085f, 0.022f}, kIron * 2.2f, kStd);
    b.box({0, 0.43f, 0.268f}, {0.080f, 0.060f, 0.003f}, {0.22f, 0.065f, 0.010f}, MeshMaterial::Flame);
    for (const float x : {-0.04f, 0.0f, 0.04f}) b.box({x, 0.43f, 0.273f}, {0.006f, 0.062f, 0.004f}, kIron * 1.5f, kStd);
    lathe(b, {0, 0.70f, -0.09f}, {{0.055f, 0.0f}, {0.055f, 0.34f}, {0.075f, 0.35f}, {0.02f, 0.40f}}, kIron * 1.9f, 12);
    ball(b, {0.06f, 0.775f, 0.07f}, {0.085f, 0.065f, 0.085f}, b.c.sea); // kettle
    rod(b, {0.13f, 0.77f, 0.07f}, {0.20f, 0.82f, 0.07f}, 0.016f, 0.009f, b.c.sea);
    ring(b, {0.06f, 0.84f, 0.07f}, {0, 0, 1}, 0.055f, 0.008f, b.c.walnut, 12);
}
void gramophone(Painter& b) {
    for (const float x : {-0.20f, 0.20f}) for (const float z : {-0.20f, 0.20f}) turnedLeg(b, {x, 0, z}, 0.60f, b.c.walnut * 1.5f, 0.022f);
    b.box({0, 0.62f, 0}, {0.27f, 0.025f, 0.27f}, b.c.walnut * 1.8f, kStd);
    b.box({0, 0.73f, 0}, {0.21f, 0.085f, 0.21f}, b.c.honey * 1.05f, kStd);
    b.box({0, 0.82f, 0}, {0.225f, 0.012f, 0.225f}, b.c.honey * 1.3f, kStd);
    lathe(b, {0, 0.832f, 0.02f}, {{0.165f, 0.0f}, {0.165f, 0.012f}}, kDark * 0.35f, 26);
    disc(b, {0, 0.8445f, 0.02f}, {0, 1, 0}, 0.0f, 0.055f, b.c.coral, kStd, 16);
    for (const float r : {0.08f, 0.11f, 0.14f}) disc(b, {0, 0.8447f, 0.02f}, {0, 1, 0}, r, r + 0.004f, kDark * 1.2f, kStd, 26);
    b.tube({{0.02f, 0.86f, -0.17f}, {0.02f, 1.02f, -0.20f}, {0.0f, 1.08f, -0.10f}}, {0.018f, 0.020f, 0.030f}, 9, [&](int, int) { return b.c.gold; }, kStd);
    rod(b, {0.02f, 0.90f, -0.17f}, {0.07f, 0.855f, 0.05f}, 0.010f, 0.008f, b.c.gold);
    // The horn opens like a flower
    const vec3 axis = glm::normalize(vec3(0, 0.45f, 1)), from{0.0f, 1.07f, -0.11f}, u{1, 0, 0}, v = glm::cross(axis, u);
    constexpr int kPetals = 9, kSeg = kPetals * 2;
    const std::array<glm::vec2, 5> horn{{{0.030f, 0.0f}, {0.055f, 0.14f}, {0.11f, 0.25f}, {0.20f, 0.32f}, {0.27f, 0.33f}}};
    for (size_t r = 0; r + 1 < horn.size(); ++r)
        for (int i = 0; i < kSeg; ++i) {
            auto at = [&](size_t k, int s) { const float a = 2.0f * kPi * static_cast<float>(s) / kSeg, w = horn[k].x * (s % 2 ? 1.0f : 1.0f - 0.10f * static_cast<float>(k) / 4.0f); return from + axis * horn[k].y + (u * std::cos(a) + v * std::sin(a)) * w; };
            const vec3 c = b.c.gold * (i / 2 % 2 ? 1.0f : 1.2f);
            b.flatQuad(at(r, i), at(r + 1, i), at(r + 1, i + 1), at(r, i + 1), c, kStd);
            b.flatQuad(at(r, i), at(r, i + 1), at(r + 1, i + 1), at(r + 1, i), c * 0.75f, kStd);
        }
    b.tube({{0.21f, 0.74f, 0.0f}, {0.26f, 0.74f, 0.0f}, {0.26f, 0.68f, 0.0f}}, {0.008f, 0.008f, 0.008f}, 6, [&](int, int) { return b.c.gold; }, kStd);
}
void chessTable(Painter& b) {
    lathe(b, {0, 0, 0}, {{0.22f, 0.0f}, {0.20f, 0.04f}, {0.05f, 0.09f}, {0.075f, 0.34f}, {0.045f, 0.58f}, {0.16f, 0.66f}}, b.c.walnut * 1.7f);
    b.box({0, 0.69f, 0}, {0.37f, 0.03f, 0.37f}, b.c.honey * 1.1f, kStd);
    const float q = 0.074f;
    for (int i = 0; i < 8; ++i) for (int j = 0; j < 8; ++j) b.box({(static_cast<float>(i) - 3.5f) * q, 0.7215f, (static_cast<float>(j) - 3.5f) * q}, {q * 0.5f, 0.002f, q * 0.5f}, (i + j) % 2 ? b.c.cream * 1.05f : b.c.walnut * 1.1f, kStd);
    const std::array<std::array<int, 3>, 18> men{{{0, 0, 3}, {3, 0, 4}, {4, 0, 5}, {7, 0, 3}, {0, 1, 1}, {1, 1, 1}, {2, 2, 2}, {4, 3, 1}, {6, 1, 1}, {0, 7, 3}, {3, 7, 4}, {4, 7, 5}, {7, 7, 3}, {1, 6, 1}, {3, 4, 1}, {5, 5, 2}, {6, 6, 1}, {7, 6, 1}}};
    for (const auto& [x, z, rank] : men) {
        const vec3 p{(static_cast<float>(x) - 3.5f) * q, 0.7235f, (static_cast<float>(z) - 3.5f) * q}, c = z < 4 && !(x == 3 && z == 4) ? b.c.white : b.c.walnut * 0.55f;
        const float h = 0.045f + 0.016f * static_cast<float>(rank);
        lathe(b, p, {{0.022f, 0.0f}, {0.018f, 0.012f}, {0.009f, 0.02f}, {0.011f, h}}, c, 8);
        ball(b, p + vec3(0, h + 0.008f, 0), vec3(rank == 3 ? 0.017f : 0.013f), c, 1);
        if (rank == 5) b.box(p + vec3(0, h + 0.028f, 0), {0.009f, 0.003f, 0.003f}, c, kStd), b.box(p + vec3(0, h + 0.028f, 0), {0.003f, 0.010f, 0.003f}, c, kStd);
    }
}
void tallClock(Painter& b) {
    b.box({0, 0.20f, 0}, {0.26f, 0.20f, 0.165f}, b.c.walnut * 1.6f, kStd);
    b.box({0, 0.86f, 0}, {0.18f, 0.48f, 0.125f}, b.c.walnut * 1.8f, kStd);
    b.box({0, 0.86f, 0.128f}, {0.115f, 0.40f, 0.004f}, kDark * 0.7f, kStd);
    b.box({0, 1.57f, 0}, {0.25f, 0.25f, 0.155f}, b.c.walnut * 1.6f, kStd);
    for (const float y : {0.41f, 1.33f, 1.83f}) b.box({0, y, 0}, {0.27f, 0.022f, 0.175f}, b.c.honey, kStd);
    rod(b, {0, 1.24f, 0.137f}, {0, 0.66f, 0.137f}, 0.006f, 0.006f, b.c.gold, 5); // pendulum and weights
    b.sphere({0, 0.62f, 0.137f}, {0.062f, 0.062f, 0.010f}, 2, [&](vec3) { return b.c.gold * 1.2f; }, kStd);
    for (const float x : {-0.065f, 0.065f}) rod(b, {x, 0.92f, 0.137f}, {x, 0.78f, 0.137f}, 0.018f, 0.018f, b.c.gold, 9);
    disc(b, {0, 1.57f, 0.158f}, {0, 0, 1}, 0.0f, 0.19f, b.c.white * 1.05f);
    ring(b, {0, 1.57f, 0.160f}, {0, 0, 1}, 0.195f, 0.014f, b.c.gold, 28);
    for (int i = 0; i < 12; ++i) { const float a = kPi / 6.0f * static_cast<float>(i); b.box({0.155f * std::sin(a), 1.57f + 0.155f * std::cos(a), 0.161f}, {i % 3 ? 0.005f : 0.009f, 0.016f, 0.002f}, kDark * 0.5f, kStd, {std::cos(a), -std::sin(a), 0}); }
    b.box({0.035f, 1.60f, 0.163f}, {0.006f, 0.055f, 0.002f}, kDark * 0.4f, kStd, {0.75f, -0.66f, 0});
    b.box({-0.045f, 1.615f, 0.164f}, {0.005f, 0.075f, 0.002f}, kDark * 0.4f, kStd, {0.7f, 0.71f, 0});
    for (const float s : {-1.0f, 1.0f}) b.tube({{s * 0.25f, 1.85f, 0.10f}, {s * 0.16f, 1.93f, 0.10f}, {s * 0.05f, 1.90f, 0.10f}}, {0.026f, 0.026f, 0.02f}, 8, [&](int, int) { return b.c.honey; }, kStd);
    ball(b, {0, 1.95f, 0.10f}, vec3(0.045f), b.c.gold, 1);
}
void aquarium(Painter& b) { // looked into from the front: the back is painted
    b.box({0, 0.32f, 0}, {0.55f, 0.32f, 0.22f}, b.c.walnut * 1.6f, kStd);
    for (const float x : {-0.27f, 0.27f}) { b.box({x, 0.32f, 0.222f}, {0.24f, 0.25f, 0.010f}, b.c.honey, kStd); ball(b, {x * 0.2f, 0.36f, 0.24f}, vec3(0.014f), b.c.gold, 1); }
    b.box({0, 0.66f, 0}, {0.58f, 0.022f, 0.24f}, b.c.honey * 1.2f, kStd);
    b.box({0, 0.95f, -0.20f}, {0.52f, 0.27f, 0.008f}, {0.03f, 0.20f, 0.26f}, MeshMaterial::Flame);
    b.box({0, 0.715f, 0}, {0.52f, 0.035f, 0.19f}, b.c.sun * vec3(0.95f, 1.1f, 2.0f), kStd); // sand
    for (const float x : {-0.54f, 0.54f}) for (const float z : {-0.20f, 0.20f}) b.box({x, 0.97f, z}, {0.016f, 0.30f, 0.016f}, b.c.gold, kStd);
    for (const float z : {-0.20f, 0.20f}) b.box({0, 1.265f, z}, {0.56f, 0.018f, 0.018f}, b.c.gold, kStd);
    for (const float x : {-0.54f, 0.54f}) b.box({x, 1.265f, 0}, {0.018f, 0.018f, 0.20f}, b.c.gold, kStd);
    b.box({0, 1.215f, 0}, {0.525f, 0.004f, 0.19f}, b.c.sky * 1.4f, kStd);
    for (int i = 0; i < 9; ++i) { // weed
        const float x = -0.44f + 0.105f * static_cast<float>(i) + 0.03f * std::sin(static_cast<float>(i) * 5.0f), h = 0.14f + 0.05f * static_cast<float>(i * 7 % 5);
        if (i == 4 || i == 5) continue;
        b.tube({{x, 0.74f, -0.11f}, {x + 0.02f, 0.74f + 0.5f * h, -0.10f}, {x - 0.01f, 0.74f + h, -0.10f}}, {0.012f, 0.014f, 0.003f}, 5, [&](int, int) { return kLeaf * (i % 2 ? 1.8f : 1.3f); }, kStd);
    }
    ball(b, {0.03f, 0.775f, -0.05f}, {0.10f, 0.06f, 0.07f}, vec3(0.24f, 0.23f, 0.22f), 1);
    b.box({0.36f, 0.79f, 0.02f}, {0.055f, 0.035f, 0.04f}, kWalnut * 1.8f, kStd); b.box({0.36f, 0.828f, 0.02f}, {0.058f, 0.008f, 0.043f}, kGold, kStd); // a very small treasure chest
    star(b, {-0.30f, 0.755f, 0.10f}, 0.055f, b.c.coral, {1, 0, 0}, {0, 0.1f, -1});
    const std::array<std::pair<vec3, vec3>, 6> fish{{{{-0.30f, 1.02f, 0.02f}, {0.85f, 0.30f, 0.04f}}, {{-0.10f, 1.10f, -0.06f}, {0.85f, 0.60f, 0.06f}}, {{0.14f, 0.95f, 0.05f}, {0.80f, 0.12f, 0.10f}}, {{0.34f, 1.08f, -0.02f}, {0.25f, 0.35f, 0.75f}}, {{0.02f, 0.88f, 0.09f}, {0.85f, 0.30f, 0.04f}}, {{-0.38f, 0.90f, 0.08f}, {0.25f, 0.35f, 0.75f}}}};
    for (size_t i = 0; i < fish.size(); ++i) {
        const auto& [p, c] = fish[i];
        const float s = i % 2 ? -1.0f : 1.0f;
        ball(b, p, {0.048f, 0.028f, 0.012f}, c, 1);
        for (const float f : {-1.0f, 1.0f}) b.flatTri(p - vec3(s * 0.04f, 0, 0), p + vec3(-s * 0.085f, f * s * 0.032f, 0), p + vec3(-s * 0.085f, -f * s * 0.032f, 0), c * 0.85f, kStd);
        ball(b, p + vec3(s * 0.030f, 0.007f, 0.010f), vec3(0.005f), kDark * 0.2f, 0);
    }
}
void lampShade(Painter& b, vec3 at, float r, float h, vec3 color) {
    lathe(b, at, {{r, 0.0f}, {r * 0.62f, h}}, color, 20, MeshMaterial::Lamp);
    for (const float y : {0.0f, h}) ring(b, at + vec3(0, y, 0), {0, 1, 0}, y > 0 ? r * 0.62f : r, 0.007f, b.c.gold, 22);
}
void floorLamp(Painter& b) {
    lathe(b, {0, 0, 0}, {{0.16f, 0.0f}, {0.165f, 0.02f}, {0.05f, 0.05f}, {0.018f, 0.10f}, {0.016f, 0.7f}, {0.030f, 0.73f}, {0.016f, 0.76f}, {0.016f, 1.32f}}, b.c.gold, 14);
    lampShade(b, {0, 1.28f, 0}, 0.21f, 0.30f, vec3(0.95f, 0.62f, 0.30f));
    ball(b, {0, 1.60f, 0}, vec3(0.018f), b.c.gold, 1);
    for (int i = 0; i < 20; ++i) { const vec3 p = aroundY(2.0f * kPi * static_cast<float>(i) / 20.0f, 0.21f, 1.275f); rod(b, p, p - vec3(0, 0.045f, 0), 0.005f, 0.003f, b.c.coral, 3); }
}
void piano(Painter& b) {
    const vec3 wood = b.c.walnut * 1.7f;
    b.box({0, 0.62f, -0.16f}, {0.75f, 0.60f, 0.15f}, wood, kStd);
    b.box({0, 1.235f, -0.15f}, {0.78f, 0.020f, 0.18f}, wood * 1.25f, kStd);
    b.box({0, 0.66f, 0.12f}, {0.75f, 0.055f, 0.19f}, wood * 1.1f, kStd);
    for (const float x : {-0.70f, 0.70f}) { turnedLeg(b, {x, 0, 0.24f}, 0.61f, wood * 1.1f, 0.036f); b.box({x, 0.735f, 0.13f}, {0.05f, 0.045f, 0.18f}, wood * 1.25f, kStd); }
    b.box({0, 0.722f, 0.20f}, {0.645f, 0.012f, 0.095f}, b.c.white * 1.05f, kStd);
    for (int i = 1; i < 28; ++i) b.box({-0.645f + 0.0461f * static_cast<float>(i), 0.7345f, 0.20f}, {0.0012f, 0.0008f, 0.095f}, kDark, kStd);
    for (int i = 0; i < 27; ++i) if (const int k = i % 7; k != 2 && k != 6) b.box({-0.622f + 0.0461f * (static_cast<float>(i) + 0.5f), 0.744f, 0.168f}, {0.013f, 0.010f, 0.060f}, kDark * 0.25f, kStd);
    for (const float x : {-0.42f, 0.0f, 0.42f}) b.box({x, 1.02f, -0.006f}, {0.18f, 0.14f, 0.006f}, wood * 1.3f, kStd);
    b.box({0, 0.93f, 0.045f}, {0.24f, 0.010f, 0.035f}, wood * 1.3f, kStd);
    for (const float x : {-0.095f, 0.095f}) { b.box({x, 1.04f, 0.030f}, {0.092f, 0.115f, 0.002f}, b.c.white * 1.05f, kStd, {1, 0, 0}, {0, 1, -0.2f}); for (int i = 0; i < 5; ++i) b.box({x, 1.11f - 0.035f * static_cast<float>(i), 0.0185f + 0.007f * static_cast<float>(i)}, {0.075f, 0.003f, 0.0015f}, kDark, kStd); }
    for (const float x : {-0.60f, 0.60f}) { rod(b, {x, 0.99f, 0.0f}, {x, 0.99f, 0.07f}, 0.009f, 0.009f, b.c.gold); candle(b, {x, 0.99f, 0.08f}); }
    for (const float x : {-0.06f, 0.06f}) b.box({x, 0.06f, 0.03f}, {0.022f, 0.010f, 0.05f}, b.c.gold, kStd);
    lathe(b, {0.48f, 1.255f, -0.14f}, {{0.05f, 0.0f}, {0.07f, 0.06f}, {0.03f, 0.13f}, {0.04f, 0.16f}}, b.c.sea, 12);
    blossoms(b, {0.48f, 1.44f, -0.14f}, 0.07f, 7, 0.028f);
}
void fourPoster(Painter& b) {
    const vec3 wood = b.c.walnut * 1.75f, cloth = b.c.toys ? b.c.lilac : b.c.coral * 0.8f;
    for (const float x : {-0.84f, 0.84f})
        for (const float z : {-1.06f, 1.06f}) {
            lathe(b, {x, 0, z}, {{0.05f, 0.0f}, {0.062f, 0.5f}, {0.035f, 0.62f}, {0.055f, 0.85f}, {0.03f, 1.1f}, {0.032f, 2.0f}}, wood, 10);
            ball(b, {x, 2.06f, z}, vec3(0.045f), b.c.gold, 1);
        }
    b.box({0, 0.27f, 0}, {0.83f, 0.09f, 1.05f}, wood, kStd);
    b.box({0, 0.80f, -1.06f}, {0.80f, 0.42f, 0.03f}, wood * 1.15f, kStd);
    for (const float x : {-0.40f, 0.40f}) b.box({x, 0.86f, -1.026f}, {0.32f, 0.26f, 0.008f}, cloth * 1.15f, kStd);
    b.box({0, 0.46f, 1.07f}, {0.80f, 0.17f, 0.025f}, wood * 1.15f, kStd);
    cushion(b, {0, 0.44f, 0}, {0.80f, 0.13f, 1.02f}, b.c.white, 7.0f, 3);
    quilt(b, {0, 0.51f, 0.26f}, {0.85f, 0.14f, 0.78f}, cloth, b.c.cream);
    for (const float x : {-0.38f, 0.38f}) { cushion(b, {x, 0.64f, -0.80f}, {0.33f, 0.12f, 0.19f}, b.c.white * 1.05f, 3.0f, 3); cushion(b, {x, 0.70f, -0.62f}, {0.24f, 0.11f, 0.12f}, cloth * 1.4f, 3.0f, 3); }
    // Canopy with a scalloped edge, and curtains tied back
    b.box({0, 2.03f, 0}, {0.88f, 0.018f, 1.10f}, cloth * 1.1f, kStd);
    auto scallops = [&](vec3 from, vec3 to, int n) {
        const vec3 step = (to - from) / static_cast<float>(n);
        for (int i = 0; i < n; ++i) b.sphere(from + step * (static_cast<float>(i) + 0.5f), glm::max(glm::abs(step) * 0.55f, vec3(0.012f, 0.0f, 0.012f)) + vec3(0, 0.10f, 0), 2, [&](vec3 d) { return d.y < -0.72f ? b.c.gold : cloth * (i % 2 ? 1.0f : 1.25f); }, kStd);
    };
    for (const float s : {-1.0f, 1.0f}) scallops({s * 0.88f, 2.01f, -1.08f}, {s * 0.88f, 2.01f, 1.08f}, 10), scallops({-0.86f, 2.01f, s * 1.10f}, {0.86f, 2.01f, s * 1.10f}, 8);
    for (const float x : {-0.86f, 0.86f})
        for (const float z : {-0.98f, 0.98f}) {
            b.tube({{x, 1.98f, z * 0.88f}, {x, 1.55f, z * 0.93f}, {x, 1.08f, z}, {x, 0.62f, z * 0.96f}, {x, 0.20f, z * 0.95f}}, {0.13f, 0.095f, 0.045f, 0.085f, 0.10f}, 11, [&](int, int k) { return cloth * (k % 2 ? 1.2f : 0.95f); }, kStd);
            ring(b, {x, 1.08f, z}, {0, 1, 0}, 0.05f, 0.014f, b.c.gold, 12);
        }
}
// The islands on these are laid on by ItemView::chart; the paper is where chartSheet() says.
void chartTable(Painter& b) {
    const uint32_t wood = b.indexCount();
    const vec3 frame = b.c.walnut * 1.7f;
    for (const float x : {-0.74f, 0.74f}) for (const float z : {-0.46f, 0.46f}) turnedLeg(b, {x, 0, z}, 0.74f, frame, 0.050f);
    b.box({0, 0.765f, 0}, {0.79f, 0.045f, 0.51f}, frame, kStd);
    b.box({0, 0.20f, 0}, {0.72f, 0.016f, 0.44f}, b.c.honey, kStd);
    for (int i = 0; i < 5; ++i) b.box({0, 0.826f, -0.464f + 0.232f * static_cast<float>(i)}, {0.84f, 0.018f, 0.115f}, b.c.honey * (i % 2 ? 1.18f : 1.30f), kStd);
    for (const float z : {-0.57f, 0.57f}) b.box({0, 0.840f, z}, {0.86f, 0.034f, 0.012f}, frame * 1.15f, kStd); // so that nothing slides off
    for (const float x : {-0.85f, 0.85f}) b.box({x, 0.840f, 0}, {0.012f, 0.034f, 0.58f}, frame * 1.15f, kStd);
    b.grainWood(wood);
    for (const float x : {-0.852f, 0.852f}) for (const float z : {-0.572f, 0.572f}) b.box({x, 0.842f, z}, {0.022f, 0.036f, 0.022f}, b.c.gold, kStd);
    b.box({0, 0.853f, 0}, {0.75f, 0.0095f, 0.48f}, kChartEdge, kStd); // the sheet, on its underlay
    b.box({0, 0.8545f, 0}, {0.74f, 0.0090f, 0.47f}, kChart, kStd);
    for (int i = 0; i < 6; ++i) { // rolled up below
        const float z = -0.30f + 0.115f * static_cast<float>(i);
        rod(b, {-0.46f + 0.05f * static_cast<float>(i % 3), 0.262f, z}, {0.40f + 0.06f * static_cast<float>(i % 2), 0.262f, z}, 0.046f, 0.046f, i % 3 == 1 ? kChart * 0.8f : kChart, 10);
        b.box({-0.02f, 0.262f, z}, {0.015f, 0.048f, 0.048f}, b.c.coral, kStd);
    }
    // Dividers, a rule, and the lamp to see it by
    const vec3 hinge{-0.62f, 0.94f, 0.545f};
    for (const float dx : {-0.045f, 0.055f}) rod(b, hinge, hinge + vec3(dx, -0.078f, 0.004f), 0.006f, 0.0025f, b.c.gold, 7);
    ball(b, hinge, vec3(0.012f), b.c.gold, 1);
    b.box({0.10f, 0.848f, 0.525f}, {0.20f, 0.005f, 0.016f}, b.c.gold * 1.2f, kStd, {1, 0, 0.04f});
    lathe(b, {0.76f, 0.845f, -0.48f}, {{0.060f, 0.0f}, {0.064f, 0.02f}, {0.030f, 0.05f}, {0.048f, 0.09f}, {0.040f, 0.13f}, {0.024f, 0.15f}}, b.c.gold, 12);
    lathe(b, {0.76f, 0.995f, -0.48f}, {{0.028f, 0.0f}, {0.042f, 0.05f}, {0.034f, 0.12f}, {0.020f, 0.19f}}, vec3(1.0f, 0.62f, 0.26f), 12, MeshMaterial::Lamp);
}
void littleFish(Painter& b, vec3 at, float size, vec3 color) { // on a board that faces +Z
    b.sphere(at, {size, 0.45f * size, 0.10f * size}, 2, [&](vec3) { return color; }, kStd);
    b.flatTri(at - vec3(0.8f * size, 0, -0.02f * size), at + vec3(-1.45f * size, 0.45f * size, 0.02f * size), at + vec3(-1.45f * size, -0.45f * size, 0.02f * size), color, kStd);
    ball(b, at + vec3(0.62f * size, 0.10f * size, 0.10f * size), vec3(0.09f * size), b.c.walnut * 0.3f, 1);
}
void rodRack(Painter& b) { // the rods in it are drawn by ItemView, at rackSlot()
    for (const float x : {-0.58f, 0.58f}) {
        b.box({x, 0.50f, 0}, {0.030f, 0.50f, 0.035f}, b.c.honey, kStd);
        b.box({x, 0.035f, 0.02f}, {0.035f, 0.035f, 0.15f}, b.c.honey * 0.85f, kStd);
        ball(b, {x, 1.015f, 0}, vec3(0.040f), b.c.gold);
    }
    b.box({0, 0.13f, 0.02f}, {0.56f, 0.030f, 0.10f}, b.c.honey * 0.9f, kStd); // the butts stand on this
    b.box({0, 0.175f, 0.115f}, {0.56f, 0.030f, 0.012f}, b.c.teal * 1.2f, kStd);
    b.box({0, 0.86f, -0.035f}, {0.56f, 0.055f, 0.016f}, b.c.teal * 1.2f, kStd);
    for (int i = 0; i <= kRackSlots; ++i) b.box({rackSlot(0).x + 0.115f * (static_cast<float>(i) - 0.5f), 0.86f, 0.012f}, {0.012f, 0.020f, 0.040f}, b.c.honey * 1.15f, kStd); // and lean between these
    b.box({0, 0.50f, -0.035f}, {0.56f, 0.085f, 0.012f}, b.c.cream, kStd);
    for (const auto& [x, c] : {std::pair(-0.36f, b.c.coral), std::pair(0.0f, b.c.sea), std::pair(0.36f, b.c.sun)}) littleFish(b, {x, 0.50f, -0.020f}, 0.085f, c);
}
void fishChest(Painter& b) {
    const vec3 paint = b.c.sea;
    b.box({0, 0.30f, 0}, {0.42f, 0.24f, 0.25f}, paint, kStd);
    for (const float y : {0.13f, 0.30f, 0.47f}) b.box({0, y, 0}, {0.424f, 0.006f, 0.254f}, paint * 0.55f, kStd);
    for (const float x : {-0.41f, 0.41f})
        for (const float z : {-0.24f, 0.24f}) b.box({x, 0.29f, z}, {0.032f, 0.29f, 0.032f}, b.c.honey, kStd);
    b.box({0, 0.572f, 0}, {0.455f, 0.030f, 0.285f}, b.c.white, kStd);
    b.box({0, 0.606f, 0}, {0.40f, 0.012f, 0.23f}, b.c.white * 0.92f, kStd);
    b.box({0, 0.535f, 0.268f}, {0.035f, 0.045f, 0.012f}, b.c.gold, kStd);
    littleFish(b, {0.02f, 0.29f, 0.262f}, 0.17f, b.c.coral);
    for (const float x : {-0.44f, 0.44f}) ring(b, {x, 0.36f, 0}, {1, 0, 0}, 0.055f, 0.012f, b.c.cream * 0.8f, 10);
}
void foodShelf(Painter& b) { // what stands on it is drawn by ItemView, at shelved()
    for (const float x : {-0.60f, 0.60f})
        for (const float z : {-0.23f, 0.23f}) b.box({x, 0.76f, z}, {0.024f, 0.76f, 0.024f}, b.c.walnut * 1.5f, kStd);
    for (const float y : {0.08f, 0.56f, 1.04f}) {
        b.box({0, y, 0}, {0.60f, 0.022f, 0.235f}, b.c.honey * 1.15f, kStd);
        b.box({0, y + 0.065f, 0.235f}, {0.58f, 0.018f, 0.010f}, b.c.honey * 0.85f, kStd); // so that nothing slides off
        for (const float x : {-0.60f, 0.60f}) b.box({x, y + 0.12f, 0}, {0.010f, 0.022f, 0.23f}, b.c.honey * 0.9f, kStd);
    }
    for (const float s : {-1.0f, 1.0f}) b.box({0, 0.80f, -0.225f}, {0.018f, 0.86f, 0.008f}, b.c.walnut * 1.3f, kStd, {0, 0, 1}, glm::normalize(vec3(0.75f * s, 1.0f, 0.0f)));
    b.box({0, 1.49f, 0.20f}, {0.62f, 0.040f, 0.020f}, b.c.teal * 1.2f, kStd);
    for (const auto& [x, c] : {std::pair(-0.22f, b.c.coral), std::pair(0.0f, b.c.sun), std::pair(0.22f, b.c.coral)}) ball(b, {x, 1.49f, 0.224f}, vec3(0.028f, 0.028f, 0.010f), c);
}
void woodRack(Painter& b) {
    for (const float x : {-0.70f, 0.70f}) {
        for (const float z : {-0.255f, 0.255f}) b.box({x, 0.71f, z}, {0.030f, 0.71f, 0.022f}, b.c.walnut * 1.5f, kStd);
        for (const float y : {0.065f, 0.395f, 0.725f, 1.055f}) b.box({x, y, 0}, {0.026f, 0.022f, 0.25f}, b.c.honey * 0.9f, kStd);
    }
    for (const float x : {-0.25f, 0.25f}) // for the middle of the planks
        for (const float y : {0.065f, 0.395f, 0.725f, 1.055f}) b.box({x, y, 0}, {0.022f, 0.020f, 0.25f}, b.c.honey * 0.9f, kStd);
    for (const float y : {0.065f, 0.395f, 0.725f, 1.055f}) b.box({0, y - 0.005f, -0.262f}, {0.70f, 0.022f, 0.012f}, b.c.honey, kStd);
    b.box({0, 1.395f, 0}, {0.74f, 0.022f, 0.27f}, b.c.honey * 1.1f, kStd);
    rod(b, {0.73f, 1.02f, 0.10f}, {0.77f, 1.02f, 0.10f}, 0.010f, 0.010f, b.c.steel); // a saw on its nail
    b.box({0.755f, 0.84f, 0.10f}, {0.004f, 0.16f, 0.055f}, b.c.steel, kStd);
    b.box({0.755f, 1.03f, 0.10f}, {0.014f, 0.045f, 0.050f}, b.c.coral, kStd);
}
void storeLocker(Painter& b) { // low and open, for a small deck: food on the left, planks on the right
    b.box({0, 0.10f, 0}, {0.68f, 0.025f, 0.29f}, b.c.honey * 0.8f, kStd);
    for (const float z : {-0.305f, 0.305f})
        for (int i = 0; i < 3; ++i) b.box({0, 0.10f + 0.135f * static_cast<float>(i), z}, {0.70f, 0.060f, 0.016f}, b.c.honey * (i % 2 ? 1.18f : 1.05f), kStd);
    for (const float x : {-0.70f, 0.70f})
        for (int i = 0; i < 3; ++i) b.box({x, 0.10f + 0.135f * static_cast<float>(i), 0}, {0.016f, 0.060f, 0.30f}, b.c.honey * (i % 2 ? 1.05f : 1.18f), kStd);
    b.box({-0.03f, 0.25f, 0}, {0.014f, 0.17f, 0.29f}, b.c.walnut * 1.5f, kStd);
    for (const float x : {-0.70f, 0.70f})
        for (const float z : {-0.31f, 0.31f}) b.box({x, 0.25f, z}, {0.030f, 0.25f, 0.030f}, b.c.walnut * 1.6f, kStd);
    for (const float z : {-0.325f, 0.325f}) b.box({0, 0.235f, z}, {0.20f, 0.045f, 0.006f}, b.c.teal * 1.2f, kStd);
}
void fishingStep(Painter& b) { // for whoever can't see over the taffrail
    const uint32_t wood = b.indexCount();
    for (int i = 0; i < 4; ++i) b.box({0, 0.318f, -0.315f + 0.21f * static_cast<float>(i)}, {0.75f, 0.022f, 0.097f}, b.c.honey * (i % 2 ? 1.25f : 1.15f), kStd);
    for (const float x : {-0.66f, 0.66f}) b.box({x, 0.148f, 0}, {0.035f, 0.148f, 0.38f}, b.c.walnut * 1.7f, kStd);
    b.grainWood(wood);
    for (const float z : {-0.37f, 0.37f}) b.box({0, 0.20f, z}, {0.70f, 0.075f, 0.018f}, b.c.sea, kStd);
    littleFish(b, {-0.05f, 0.20f, 0.390f}, 0.11f, b.c.sun);
}
void chartStand(Painter& b) { // for a small deck: a sloping top on a chest, with a hood over the lamp
    const uint32_t wood = b.indexCount();
    b.box({0, 0.45f, 0}, {0.36f, 0.42f, 0.23f}, b.c.honey * 1.05f, kStd);
    b.box({0, 0.03f, 0}, {0.39f, 0.03f, 0.26f}, b.c.walnut * 1.7f, kStd);
    for (const float x : {-0.17f, 0.17f}) b.box({x, 0.45f, 0.234f}, {0.155f, 0.36f, 0.008f}, b.c.honey * 1.3f, kStd);
    const float t = 0.30f;
    const vec3 up{0, std::cos(t), std::sin(t)}, middle{0, 0.985f, 0};
    b.box(middle - up * 0.075f, {0.40f, 0.055f, 0.29f}, b.c.walnut * 1.7f, kStd, {1, 0, 0}, up);
    const vec3 near{0, -std::sin(t), std::cos(t)};
    b.box(middle + near * 0.285f - up * 0.005f, {0.40f, 0.022f, 0.010f}, b.c.walnut * 2.0f, kStd, {1, 0, 0}, up);
    b.grainWood(wood);
    for (const float x : {-0.03f, 0.03f}) ball(b, {x, 0.50f, 0.25f}, vec3(0.014f), b.c.gold, 1);
    b.box(middle - up * 0.012f, {0.37f, 0.0095f, 0.26f}, kChartEdge, kStd, {1, 0, 0}, up);
    b.box(middle - up * 0.0095f, {0.36f, 0.0090f, 0.25f}, kChart, kStd, {1, 0, 0}, up);
    for (const float x : {-0.36f, 0.36f}) for (const float z : {-0.25f, 0.25f}) ball(b, middle + near * z + vec3(x, 0, 0), {0.012f, 0.008f, 0.012f}, b.c.gold, 1);
    rod(b, {0, 0.95f, -0.27f}, {0, 1.30f, -0.27f}, 0.012f, 0.010f, b.c.gold, 8);
    lathe(b, {0, 1.27f, -0.26f}, {{0.018f, 0.0f}, {0.032f, 0.03f}, {0.026f, 0.08f}, {0.012f, 0.10f}}, vec3(1.0f, 0.62f, 0.26f), 10, MeshMaterial::Lamp);
    lathe(b, {0, 1.365f, -0.26f}, {{0.042f, 0.0f}, {0.026f, 0.025f}, {0.008f, 0.04f}}, b.c.gold * 0.9f, 12);
}
void nightStand(Painter& b) {
    for (const float x : {-0.20f, 0.20f}) for (const float z : {-0.16f, 0.16f}) turnedLeg(b, {x, 0, z}, 0.30f, b.c.honey, 0.022f);
    b.box({0, 0.43f, 0}, {0.23f, 0.14f, 0.19f}, b.c.honey * 1.05f, kStd);
    b.box({0, 0.585f, 0}, {0.25f, 0.015f, 0.21f}, b.c.honey * 1.35f, kStd);
    for (const float y : {0.365f, 0.49f}) { b.box({0, y, 0.192f}, {0.195f, 0.052f, 0.008f}, b.c.honey * 1.25f, kStd); ball(b, {0, y, 0.208f}, vec3(0.014f), b.c.gold, 1); }
    lathe(b, {-0.06f, 0.60f, -0.02f}, {{0.06f, 0.0f}, {0.07f, 0.05f}, {0.025f, 0.14f}, {0.014f, 0.17f}, {0.014f, 0.24f}}, b.c.teal * 1.6f, 14);
    lampShade(b, {-0.06f, 0.81f, -0.02f}, 0.125f, 0.15f, vec3(0.95f, 0.66f, 0.34f));
    book(b, {0.13f, 0.614f, 0.06f}, {0.065f, 0.013f, 0.09f}, b.c.coral);
    ring(b, {0.11f, 0.632f, 0.08f}, {0, 1, 0}, 0.022f, 0.003f, b.c.gold, 12); ring(b, {0.158f, 0.632f, 0.08f}, {0, 1, 0}, 0.022f, 0.003f, b.c.gold, 12);
}
void dressingTable(Painter& b) {
    for (const float x : {-0.50f, 0.50f}) for (const float z : {-0.19f, 0.19f}) turnedLeg(b, {x, 0, z}, 0.60f, b.c.honey, 0.026f);
    b.box({0, 0.67f, 0}, {0.53f, 0.075f, 0.22f}, b.c.honey, kStd);
    b.box({0, 0.76f, 0}, {0.56f, 0.018f, 0.25f}, b.c.honey * 1.35f, kStd);
    for (const float x : {-0.35f, 0.0f, 0.35f}) { b.box({x, 0.67f, 0.222f}, {0.155f, 0.055f, 0.008f}, b.c.honey * 1.2f, kStd); ball(b, {x, 0.67f, 0.238f}, vec3(0.014f), b.c.gold, 1); }
    for (const auto& [x, r, t] : {std::tuple(0.0f, 0.24f, 0.0f), std::tuple(-0.37f, 0.15f, 0.5f), std::tuple(0.37f, 0.15f, -0.5f)}) { // three mirrors
        const vec3 n = glm::normalize(vec3(t, 0, 1)), c{x, 0.80f + r * 1.15f, -0.17f + (x == 0.0f ? 0.0f : 0.04f)};
        disc(b, c, n, 0.0f, r, b.c.sky * 1.3f);
        ring(b, c, n, r, 0.018f, b.c.gold, 24);
        b.box(c + n * 0.003f + vec3(-0.1f * r, 0.15f * r, 0), {r * 0.5f, 0.008f, 0.001f}, b.c.white * 1.1f, kStd, {1, 0.8f, -t});
    }
    lathe(b, {-0.22f, 0.778f, 0.10f}, {{0.028f, 0.0f}, {0.036f, 0.05f}, {0.012f, 0.08f}, {0.020f, 0.11f}}, b.c.pink, 10);
    lathe(b, {0.20f, 0.778f, 0.08f}, {{0.055f, 0.0f}, {0.058f, 0.04f}, {0.05f, 0.05f}, {0.012f, 0.06f}, {0.016f, 0.08f}}, b.c.white, 14);
    b.box({0.02f, 0.785f, 0.13f}, {0.07f, 0.007f, 0.022f}, b.c.walnut * 1.8f, kStd); // hairbrush
    ball(b, {-0.40f, 0.80f, 0.12f}, {0.05f, 0.022f, 0.05f}, b.c.white, 1);
}
void tableLantern(Painter& b) {
    for (const float y : {0.0f, 0.20f}) lathe(b, {0, y, 0}, {{0.085f, 0.0f}, {0.088f, 0.018f}, {0.055f, 0.035f}}, b.c.gold, 14);
    lathe(b, {0, 0.035f, 0}, {{0.050f, 0.0f}, {0.068f, 0.06f}, {0.066f, 0.11f}, {0.045f, 0.165f}}, vec3(1.0f, 0.66f, 0.30f), 14, MeshMaterial::Lamp);
    for (int i = 0; i < 4; ++i) { const float a = kPi * (0.25f + 0.5f * static_cast<float>(i)); rod(b, aroundY(a, 0.078f, 0.018f), aroundY(a, 0.078f, 0.205f), 0.005f, 0.005f, b.c.gold, 5); }
    ring(b, {0, 0.285f, 0}, {0, 0, 1}, 0.050f, 0.006f, b.c.gold, 16);
}
void flowerVase(Painter& b) {
    lathe(b, {0, 0, 0}, {{0.045f, 0.0f}, {0.075f, 0.06f}, {0.065f, 0.13f}, {0.034f, 0.17f}, {0.045f, 0.20f}}, b.c.sea, 16);
    ring(b, {0, 0.075f, 0}, {0, 1, 0}, 0.075f, 0.005f, b.c.white, 20);
    const std::array<vec3, 4> bloom{b.c.coral, b.c.sun, b.c.white, b.c.pink};
    for (int i = 0; i < 8; ++i) {
        const vec3 top = aroundY(2.4f * static_cast<float>(i), 0.028f * std::sqrt(static_cast<float>(i) + 0.5f), 0.36f - 0.012f * static_cast<float>(i));
        rod(b, {0, 0.18f, 0}, top, 0.004f, 0.003f, kLeaf, 4);
        for (int k = 0; k < 5; ++k) ball(b, top + aroundY(1.257f * static_cast<float>(k), 0.018f), {0.015f, 0.009f, 0.015f}, bloom[static_cast<size_t>(i) % 4], 0);
        ball(b, top + vec3(0, 0.006f, 0), vec3(0.010f), b.c.sun, 0);
    }
    for (int i = 0; i < 5; ++i) { const vec3 d = aroundY(1.3f + 1.257f * static_cast<float>(i)); b.flatQuad(vec3(0, 0.20f, 0), d * 0.05f + vec3(d.z, 0, -d.x) * 0.018f + vec3(0, 0.25f, 0), d * 0.10f + vec3(0, 0.25f, 0), d * 0.05f - vec3(d.z, 0, -d.x) * 0.018f + vec3(0, 0.25f, 0), kLeaf * 1.4f, kStd); }
}
void shipModel(Painter& b) {
    b.box({0, 0.015f, 0}, {0.24f, 0.015f, 0.08f}, b.c.walnut * 1.7f, kStd);
    for (const float x : {-0.13f, 0.13f}) b.box({x, 0.05f, 0}, {0.012f, 0.03f, 0.04f}, b.c.gold, kStd);
    b.sphere({0, 0.125f, 0}, {0.25f, 0.065f, 0.060f}, 3, [&](vec3 d) { return d.y < -0.15f ? b.c.bottom * 1.4f : std::abs(d.y - 0.25f) < 0.1f ? b.c.cream : b.c.honey; }, kStd, [](vec3 d) { return d.y > 0.45f ? 0.45f / d.y : 1.0f; });
    b.box({-0.17f, 0.165f, 0}, {0.06f, 0.022f, 0.042f}, b.c.honey * 1.2f, kStd);
    rod(b, {0.20f, 0.16f, 0}, {0.30f, 0.21f, 0}, 0.006f, 0.004f, b.c.walnut * 1.6f, 5);
    for (const auto& [x, h] : {std::pair(-0.13f, 0.36f), std::pair(0.0f, 0.44f), std::pair(0.12f, 0.39f)}) {
        rod(b, {x, 0.14f, 0}, {x, h, 0}, 0.006f, 0.004f, b.c.walnut * 1.6f, 6);
        for (int k = 0; k < 2; ++k) {
            const float y0 = 0.19f + 0.10f * static_cast<float>(k), y1 = y0 + 0.085f, w = 0.075f - 0.018f * static_cast<float>(k);
            if (y1 > h) break;
            for (int j = 0; j < 4; ++j) { // the sails belly out
                auto at = [&](int s) { const float t = static_cast<float>(s) / 4.0f; return vec3(x + 0.008f + 0.026f * std::sin(t * kPi), glm::mix(y0, y1, t), 0); };
                const vec3 p = at(j), q = at(j + 1), z{0, 0, w};
                b.flatQuad(p - z, q - z, q + z, p + z, b.c.white * 1.05f, kStd);
                b.flatQuad(p - z, p + z, q + z, q - z, b.c.white * 0.95f, kStd);
            }
        }
        b.flatTri({x, h, 0}, {x - 0.05f, h - 0.012f, 0}, {x, h - 0.024f, 0}, b.c.coral, kStd);
        b.flatTri({x, h, 0}, {x, h - 0.024f, 0}, {x - 0.05f, h - 0.012f, 0}, b.c.coral, kStd);
    }
}
void wallChart(Painter& b) {
    b.box({0, 1.55f, 0.010f}, {0.58f, 0.38f, 0.006f}, b.c.cream * vec3(0.95f, 0.88f, 0.72f), kStd);
    for (const float y : {1.16f, 1.94f}) { rod(b, {-0.61f, y, 0.020f}, {0.61f, y, 0.020f}, 0.018f, 0.018f, b.c.walnut * 1.7f, 9); for (const float x : {-0.62f, 0.62f}) ball(b, {x, y, 0.020f}, vec3(0.026f), b.c.gold, 1); }
    for (const auto& [x, y, r] : {std::tuple(-0.30f, 1.68f, 0.11f), std::tuple(0.10f, 1.45f, 0.14f), std::tuple(0.38f, 1.74f, 0.08f), std::tuple(-0.38f, 1.34f, 0.07f)}) {
        b.sphere({x, y, 0.015f}, {r * 1.25f, r, 0.004f}, 3, [&](vec3) { return b.c.sea * 0.75f; }, kStd, [&](vec3 d) { return 1.0f + 0.16f * std::sin(5.0f * std::atan2(d.y, d.x) + x * 9.0f); });
        b.sphere({x, y, 0.017f}, {r * 1.02f, r * 0.80f, 0.005f}, 3, [&](vec3) { return b.c.sun * vec3(0.75f, 0.72f, 0.7f); }, kStd, [&](vec3 d) { return 1.0f + 0.16f * std::sin(5.0f * std::atan2(d.y, d.x) + x * 9.0f); });
    }
    for (int i = 0; i < 9; ++i) { const float t = static_cast<float>(i) / 8.0f; ball(b, {glm::mix(-0.22f, 0.08f, t), glm::mix(1.60f, 1.47f, t) - 0.05f * std::sin(t * kPi), 0.024f}, {0.010f, 0.010f, 0.003f}, b.c.coral, 0); }
    for (const float s : {-1.0f, 1.0f}) b.box({0.10f, 1.46f, 0.025f}, {0.045f, 0.009f, 0.002f}, b.c.coral, kStd, {1, s, 0});
    star(b, {-0.10f, 1.80f, 0.018f}, 0.07f, b.c.walnut * 1.5f);
}

} // namespace

void furnish(Painter& b, const Furnishing& f) {
    using F = Furniture;
    const uint32_t first = b.vertexCount();
    switch (f.kind) {
    case F::CaptainBed: captainBed(b); break;
    case F::Bunk: bunk(b, f.variant); break;
    case F::Hammock: hammock(b, f.variant); break;
    case F::SeaChest: seaChest(b, f.variant); break;
    case F::Desk: desk(b); break;
    case F::Chair: chair(b); break;
    case F::Stool: stool(b, f.variant); break;
    case F::ArmChair: armChair(b); break;
    case F::TeaTable: teaTable(b, f.variant); break;
    case F::Bookshelf: bookshelf(b); break;
    case F::Globe: globe(b); break;
    case F::Rug: rug(b, f.variant); break;
    case F::Plant: plant(b, f.variant); break;
    case F::Cat: cat(b, f.variant); break;
    case F::Stove: stove(b); break;
    case F::Counter: counter(b, f.variant); break;
    case F::Dresser: dresser(b); break;
    case F::MessTable: messTable(b); break;
    case F::Bench: bench(b); break;
    case F::Barrel: barrel(b, 0); break;
    case F::Apples: barrel(b, 1 + f.variant); break;
    case F::Crate: crate(b, f.variant); break;
    case F::Sacks: sacks(b); break;
    case F::Toilet: toilet(b); break;
    case F::WashStand: washStand(b, f.variant); break;
    case F::Bathtub: bathtub(b); break;
    case F::TowelRack: towelRack(b); break;
    case F::Treasure: treasure(b); break;
    case F::Bed: bed(b, f.variant); break;
    case F::Hearth: hearth(b); break;
    case F::BarCounter: barCounter(b, f.variant); break;
    case F::WallShelf: wallShelf(b, f.variant); break;
    case F::HangingLamp: hangingLamp(b, f.variant); break;
    case F::Futon: futon(b, f.variant); break;
    case F::Irori: irori(b); break;
    case F::Tansu: tansu(b); break;
    case F::HangingScroll: hangingScroll(b, f.variant); break;
    case F::Andon: andon(b); break;
    case F::Bonsai: bonsai(b); break;
    case F::Painting: painting(b, {0, 1.55f, 0}, 0.36f, 0.28f, 0.0f, f.variant); break;
    case F::Wardrobe: wardrobe(b); break;
    case F::WoodBasket: woodBasket(b); break;
    case F::Herbs: herbs(b); break;
    case F::KegRack: kegRack(b); break;
    case F::WallNet: wallNet(b); break;
    case F::Range: range(b); break;
    case F::FarmSink: farmSink(b); break;
    case F::IceBox: iceBox(b); break;
    case F::ButcherBlock: butcherBlock(b); break;
    case F::SpiceRack: spiceRack(b); break;
    case F::CoffeePot: coffeePot(b); break;
    case F::CopperTub: copperTub(b); break;
    case F::HighTankToilet: highTankToilet(b); break;
    case F::MarbleBasin: marbleBasin(b); break;
    case F::LinenShelf: linenShelf(b); break;
    case F::FoldingScreen: foldingScreen(b); break;
    case F::Sofa: sofa(b); break;
    case F::PotBellyStove: potBellyStove(b); break;
    case F::Gramophone: gramophone(b); break;
    case F::ChessTable: chessTable(b); break;
    case F::TallClock: tallClock(b); break;
    case F::Aquarium: aquarium(b); break;
    case F::FloorLamp: floorLamp(b); break;
    case F::Piano: piano(b); break;
    case F::FourPoster: fourPoster(b); break;
    case F::NightStand: nightStand(b); break;
    case F::DressingTable: dressingTable(b); break;
    case F::TableLantern: tableLantern(b); break;
    case F::FlowerVase: flowerVase(b); break;
    case F::ShipModel: shipModel(b); break;
    case F::WallChart: wallChart(b); break;
    case F::Anvil: anvil(b); break;
    case F::BarberChair: barberChair(b); break;
    case F::BarberMirror: barberMirror(b); break;
    case F::Loom: loom(b); break;
    case F::Millstone: millstone(b); break;
    case F::ChartTable: chartTable(b); break;
    case F::ChartStand: chartStand(b); break;
    case F::RodRack: rodRack(b); break;
    case F::FishChest: fishChest(b); break;
    case F::FishingStep: fishingStep(b); break;
    case F::FoodShelf: foodShelf(b); break;
    case F::WoodRack: woodRack(b); break;
    case F::StoreLocker: storeLocker(b); break;
    }
    b.place(first, f.at, f.yaw);
}

} // namespace ocean::decor

namespace ocean {

void meshPiece(MeshBuilder& builder, size_t piece, ShipStyle style) {
    decor::Painter b(builder, style);
    const FurniturePiece& p = kPieces[piece];
    const uint32_t first = b.indexCount();
    decor::furnish(b, {p.kind, {0.0f, -furnitureLift(p.kind), 0.0f}, 0.0f, p.variant});
    if (!b.c.tiles) b.grainWood(first);
}

} // namespace ocean
