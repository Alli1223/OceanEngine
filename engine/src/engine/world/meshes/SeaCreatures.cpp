#include "engine/world/meshes/MeshBuilder.hpp"
#include "engine/world/meshes/Meshes.hpp"

// Whales, dolphins, turtles and rays. They look along +Z; y = 0 is the middle of the body.
namespace ocean {

namespace {
constexpr MeshMaterial kStd = MeshMaterial::Standard, kSwims = MeshMaterial::Fluke, kWing = MeshMaterial::Wing;

struct Ring {
    float z, wide, up, down, y = 0.0f; // half width, height above and below the line at y
};
// A smooth body through these rings, from the tail to the nose or the other way. color(p, around): around.y = 1 on top.
void body(MeshBuilder& b, const std::vector<Ring>& rings, int along, int segments, const std::function<vec3(vec3 p, vec3 around)>& color, MeshMaterial mat) {
    auto at = [&](float t) {
        const float x = std::clamp(t, 0.0f, 1.0f) * static_cast<float>(rings.size() - 1);
        const auto i = std::min(static_cast<size_t>(x), rings.size() - 2);
        const float u = x - static_cast<float>(i);
        const Ring &p0 = rings[i ? i - 1 : 0], &p1 = rings[i], &p2 = rings[i + 1], &p3 = rings[std::min(i + 2, rings.size() - 1)];
        auto curve = [&](float a, float c, float d, float e) { return 0.5f * (2.0f * c + (d - a) * u + (2.0f * a - 5.0f * c + 4.0f * d - e) * u * u + (3.0f * c - a - 3.0f * d + e) * u * u * u); };
        return Ring{curve(p0.z, p1.z, p2.z, p3.z), std::max(curve(p0.wide, p1.wide, p2.wide, p3.wide), 0.0f), std::max(curve(p0.up, p1.up, p2.up, p3.up), 0.0f), std::max(curve(p0.down, p1.down, p2.down, p3.down), 0.0f), curve(p0.y, p1.y, p2.y, p3.y)};
    };
    auto point = [&](const Ring& r, float a) { return vec3(r.wide * std::cos(a), r.y + (std::sin(a) > 0.0f ? r.up : r.down) * std::sin(a), r.z); };
    const uint32_t base = b.vertexCount();
    for (int i = 0; i <= along; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(along);
        const Ring r = at(t), before = at(t - 0.01f), after = at(t + 0.01f);
        for (int s = 0; s <= segments; ++s) {
            const float a = 2.0f * kPi * static_cast<float>(s) / static_cast<float>(segments);
            const vec3 p = point(r, a), around{std::cos(a), std::sin(a), 0.0f};
            vec3 n = glm::cross(point(r, a + 0.02f) - point(r, a - 0.02f), point(after, a) - point(before, a));
            if (glm::dot(n, n) < 1e-14f) n = vec3(0, 0, i ? r.z - rings.front().z : r.z - rings.back().z);
            if (glm::dot(n, around) < 0.0f && glm::dot(n, n) > 0.0f && std::abs(glm::dot(glm::normalize(n), around)) > 0.02f) n = -n;
            b.vertex(p, n, color(p, around), mat);
        }
    }
    const auto ring = static_cast<uint32_t>(segments + 1);
    const bool forwards = rings.back().z > rings.front().z;
    for (uint32_t i = 0; i < static_cast<uint32_t>(along); ++i)
        for (uint32_t s = 0; s < static_cast<uint32_t>(segments); ++s) {
            const uint32_t a = base + i * ring + s, c = a + ring;
            if (forwards) b.quad(a, a + 1, c + 1, c);
            else b.quad(a, c, c + 1, a + 1);
        }
}

struct Fin {
    vec3 root, tip;
    float chord, end;        // how long it is from front to back, there and here
    float sweep = 0.0f;      // curves back by this much at the tip
    float thick = 0.08f;     // of its chord
    vec3 back{0, 0, -1};     // from its front edge to the rear one
};
// A blade: rounded in front, sharp behind. over: the side its normal cross(tip - root, back) points to.
void fin(MeshBuilder& b, const Fin& f, vec3 over, vec3 under, MeshMaterial mat, int spans = 8) {
    constexpr int kAcross = 5;
    const vec3 out = f.tip - f.root, face = glm::normalize(glm::cross(out, f.back));
    for (const float side : {1.0f, -1.0f}) {
        const uint32_t base = b.vertexCount();
        for (int i = 0; i <= spans; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(spans), narrow = std::sqrt(std::max(1.0f - std::pow(t, 5.0f), 0.0f)); // round at the tip
            const float chord = glm::mix(f.chord, f.end, t) * std::max(narrow, 0.06f);
            const vec3 front = f.root + out * t + f.back * (f.sweep * t * t + 0.5f * (glm::mix(f.chord, f.end, t) - chord));
            for (int k = 0; k <= kAcross; ++k) {
                const float u = static_cast<float>(k) / kAcross, bulge = 1.6f * std::sqrt(u) * (1.0f - u);
                b.vertex(front + f.back * (chord * u) + face * (side * f.thick * chord * bulge), side * face + f.back * (0.5f * (u - 0.35f)), side > 0.0f ? over : under, mat);
            }
        }
        for (uint32_t i = 0; i < static_cast<uint32_t>(spans); ++i)
            for (uint32_t k = 0; k < kAcross; ++k) {
                const uint32_t a = base + i * (kAcross + 1) + k, c = a + kAcross + 1;
                if (side > 0.0f) b.quad(a, c, c + 1, a + 1);
                else b.quad(a, a + 1, c + 1, c);
            }
    }
}
void eye(MeshBuilder& b, vec3 at, float r, MeshMaterial mat) {
    b.sphere(at, vec3(r), 2, [](vec3) { return vec3(0.010f, 0.010f, 0.013f); }, mat);
    b.sphere(at + r * vec3(at.x > 0 ? 0.62f : -0.62f, 0.45f, 0.45f), vec3(0.34f * r), 1, [](vec3) { return vec3(0.85f); }, mat);
}
// The tail beats, and more so the further back
void tail(MeshBuilder& b, float from, float end) {
    b.setSway(0, [=](vec3 p) { return std::clamp((from - p.z) / (from - end), 0.0f, 1.0f); });
}
} // namespace

void meshHumpback(MeshBuilder& b) { // 13 m
    const vec3 slate{0.036f, 0.052f, 0.072f}, dark{0.022f, 0.032f, 0.046f}, pale{0.56f, 0.58f, 0.58f}, white{0.70f, 0.71f, 0.70f};
    body(b, {{-6.0f, 0.10f, 0.12f, 0.12f, 0.06f}, {-5.2f, 0.20f, 0.36f, 0.32f, 0.05f}, {-3.9f, 0.50f, 0.58f, 0.56f}, {-2.2f, 0.98f, 0.92f, 0.98f}, {0.0f, 1.42f, 1.16f, 1.46f}, {2.0f, 1.55f, 1.12f, 1.66f}, {3.8f, 1.38f, 0.86f, 1.52f}, {5.2f, 0.98f, 0.56f, 1.06f}, {6.1f, 0.52f, 0.30f, 0.56f}, {6.5f, 0.05f, 0.04f, 0.06f, -0.08f}},
         44, 90,
         [&](vec3 p, vec3 around) {
             const float throat = glm::smoothstep(-0.9f, 0.8f, p.z) * glm::smoothstep(-0.12f, -0.42f, around.y);
             const float groove = 0.68f + 0.32f * glm::smoothstep(-0.75f, 0.1f, std::cos(18.0f * std::atan2(around.x, -around.y)));
             return glm::mix(glm::mix(slate, dark, glm::smoothstep(0.2f, 0.9f, around.y)), pale * groove, throat);
         }, kSwims);
    for (const float s : {-1.0f, 1.0f}) {
        fin(b, {.root = {s * 1.18f, -0.55f, 3.5f}, .tip = {s * 4.35f, -1.65f, 1.5f}, .chord = 1.05f, .end = 0.50f, .sweep = 0.35f, .thick = 0.13f}, s > 0 ? slate : white, s > 0 ? white : slate, kSwims, 10);
        for (int i = 0; i < 6; ++i) { // knobs along the front edge of the flippers
            const float t = 0.15f + 0.15f * static_cast<float>(i);
            b.sphere(glm::mix(vec3(s * 1.18f, -0.55f, 3.5f), vec3(s * 4.35f, -1.65f, 1.5f), t) - vec3(0, 0, 0.35f * t * t + 0.09f), vec3(0.13f, 0.055f, 0.12f), 2, [&](vec3 d) { return d.y > 0.0f ? slate : white; }, kSwims);
        }
        fin(b, {.root = {s * 0.02f, 0.06f, -5.25f}, .tip = {s * 2.35f, 0.10f, -6.15f}, .chord = 1.15f, .end = 0.22f, .sweep = 0.55f, .thick = 0.10f}, s > 0 ? dark : white, s > 0 ? white : dark, kSwims, 10);
        eye(b, {s * 1.13f, -0.22f, 4.35f}, 0.10f, kSwims);
        for (int i = 0; i < 9; ++i) { // and on its head
            const float z = 4.3f + 0.24f * static_cast<float>(i);
            b.sphere({s * (0.62f - 0.055f * static_cast<float>(i)), glm::mix(0.68f, 0.24f, glm::smoothstep(4.1f, 6.3f, z)), z}, vec3(0.075f), 1, [&](vec3) { return slate * 1.7f; }, kSwims);
        }
    }
    fin(b, {.root = {0, 0.72f, -1.55f}, .tip = {0, 1.34f, -2.35f}, .chord = 1.25f, .end = 0.28f, .sweep = 0.12f, .thick = 0.16f}, dark, dark, kSwims);
    b.sphere({0, 0.88f, 3.5f}, {0.30f, 0.16f, 0.34f}, 2, [&](vec3) { return dark; }, kSwims); // where it breathes
    tail(b, 0.5f, -6.4f);
}

void meshOrca(MeshBuilder& b) { // 7 m
    const vec3 black{0.012f, 0.014f, 0.019f}, white{0.74f, 0.75f, 0.74f}, grey{0.15f, 0.16f, 0.18f};
    body(b, {{-3.2f, 0.06f, 0.08f, 0.08f}, {-2.7f, 0.13f, 0.25f, 0.23f}, {-1.8f, 0.38f, 0.44f, 0.42f}, {-0.6f, 0.72f, 0.68f, 0.70f}, {0.7f, 0.86f, 0.78f, 0.84f}, {1.9f, 0.76f, 0.62f, 0.74f}, {2.8f, 0.50f, 0.38f, 0.46f}, {3.35f, 0.24f, 0.18f, 0.22f, -0.06f}, {3.5f, 0.02f, 0.02f, 0.02f, -0.08f}},
         52, 44,
         [&](vec3 p, vec3 around) {
             const float up = around.y;
             if (p.z > 1.95f && p.z < 2.85f) { // the white patch behind each eye
                 const float dz = (p.z - 2.40f) / 0.42f, da = (up - 0.42f - 0.12f * dz) / 0.17f;
                 if (dz * dz + da * da < 1.0f) return white;
             }
             const float flank = p.z < 0.1f && p.z > -1.9f ? 0.44f * std::sin(kPi * (p.z + 1.9f) / 2.0f) : 0.0f; // the white of the belly runs up its sides
             if (up < -0.62f + flank * 1.35f && p.z > -2.2f) return p.z > 0.1f && p.z < 1.1f && up > -0.86f ? black : white;
             if (p.z < 0.0f && p.z > -1.0f && up > 0.55f) return grey; // the saddle
             return black;
         }, kSwims);
    fin(b, {.root = {0, 0.66f, 0.62f}, .tip = {0, 2.02f, -0.22f}, .chord = 1.05f, .end = 0.24f, .sweep = 0.18f, .thick = 0.12f}, black, black, kSwims);
    for (const float s : {-1.0f, 1.0f}) {
        fin(b, {.root = {s * 0.66f, -0.38f, 1.75f}, .tip = {s * 1.70f, -0.82f, 1.15f}, .chord = 0.80f, .end = 0.62f, .sweep = 0.12f, .thick = 0.11f}, black, black, kSwims);
        fin(b, {.root = {s * 0.01f, 0.01f, -2.72f}, .tip = {s * 1.08f, 0.02f, -3.15f}, .chord = 0.58f, .end = 0.12f, .sweep = 0.25f, .thick = 0.10f}, s > 0 ? black : white, s > 0 ? white : black, kSwims);
        eye(b, {s * 0.475f, 0.05f, 2.72f}, 0.045f, kSwims);
    }
    tail(b, 0.3f, -3.4f);
}

void meshDolphin(MeshBuilder& b) { // 2.8 m
    const vec3 back{0.085f, 0.125f, 0.185f}, side{0.23f, 0.29f, 0.36f}, belly{0.70f, 0.71f, 0.72f};
    const auto coat = [&](vec3 p, vec3 around) {
        const float up = around.y + 0.12f * std::sin(2.4f * p.z);
        return up > 0.38f ? back : up > -0.34f ? side : belly;
    };
    body(b, {{-1.22f, 0.025f, 0.035f, 0.035f}, {-1.00f, 0.050f, 0.095f, 0.090f}, {-0.62f, 0.135f, 0.165f, 0.155f}, {-0.10f, 0.245f, 0.245f, 0.245f}, {0.35f, 0.270f, 0.245f, 0.270f}, {0.75f, 0.215f, 0.195f, 0.210f}, {1.00f, 0.145f, 0.140f, 0.135f}, {1.13f, 0.075f, 0.060f, 0.070f, -0.035f}, {1.36f, 0.048f, 0.032f, 0.036f, -0.055f}, {1.44f, 0.004f, 0.004f, 0.004f, -0.055f}},
         36, 26, coat, kSwims);
    fin(b, {.root = {0, 0.215f, 0.18f}, .tip = {0, 0.53f, -0.10f}, .chord = 0.40f, .end = 0.08f, .sweep = 0.12f, .thick = 0.12f}, back, back, kSwims);
    for (const float s : {-1.0f, 1.0f}) {
        fin(b, {.root = {s * 0.21f, -0.12f, 0.62f}, .tip = {s * 0.56f, -0.30f, 0.32f}, .chord = 0.24f, .end = 0.08f, .sweep = 0.08f, .thick = 0.12f}, back, back, kSwims);
        fin(b, {.root = {s * 0.005f, 0.0f, -1.06f}, .tip = {s * 0.40f, 0.0f, -1.22f}, .chord = 0.22f, .end = 0.05f, .sweep = 0.10f, .thick = 0.12f}, back, back, kSwims);
        eye(b, {s * 0.150f, 0.010f, 0.975f}, 0.021f, kSwims);
    }
    tail(b, 0.3f, -1.35f);
}

void meshTurtle(MeshBuilder& b) { // its shell is about a metre long
    const vec3 shell{0.115f, 0.085f, 0.030f}, scute{0.26f, 0.175f, 0.055f}, seam{0.050f, 0.036f, 0.016f}, plate{0.62f, 0.53f, 0.31f}, skin{0.16f, 0.23f, 0.115f}, light{0.52f, 0.56f, 0.34f};
    const auto patches = [&](vec3 p) { // scales with pale seams
        const float a = std::sin(31.0f * p.x + 3.0f * std::sin(17.0f * p.z)) * std::sin(29.0f * p.z + 2.0f);
        return glm::mix(light, skin, glm::smoothstep(0.02f, 0.22f, std::abs(a)));
    };
    b.sphere({0, 0.0f, 0}, {0.385f, 0.185f, 0.50f}, 5,
             [&](vec3 d) {
                 if (d.y < -0.10f) return plate * (0.86f + 0.14f * std::cos(9.0f * d.z));
                 if (d.y < 0.06f) return std::sin(26.0f * std::atan2(d.x, d.z)) > -0.75f ? scute * 1.15f : seam; // the rim
                 const float side = std::abs(d.x), row = side < 0.34f ? d.z * 2.7f + 0.5f : d.z * 2.2f; // five down the middle, four on either side
                 const float line = std::min(std::abs(row - std::round(row)) / 2.5f, std::abs(side - 0.34f));
                 const float centre = std::hypot((row - std::floor(row) - 0.5f) * 0.9f, side < 0.34f ? d.x * 1.6f : (side - 0.62f) * 1.7f);
                 return line < 0.030f ? seam : glm::mix(scute, shell, glm::smoothstep(0.10f, 0.52f, centre));
             },
             kStd, [](vec3 d) { return d.y < 0.0f ? 1.0f - 0.30f * std::min(-d.y * 1.6f, 1.0f) * std::abs(d.y) : 1.0f - 0.07f * std::max(-d.z, 0.0f) * std::abs(d.x); });
    b.sphere({0, 0.035f, 0.50f}, {0.095f, 0.080f, 0.13f}, 3, [&](vec3 d) { return patches(0.3f * d); }, kStd);
    b.sphere({0, 0.055f, 0.645f}, {0.090f, 0.080f, 0.115f}, 4, [&](vec3 d) { return d.y < -0.35f || (d.z > 0.80f && d.y < 0.1f) ? light : patches(0.33f * d); }, kStd);
    for (const float s : {-1.0f, 1.0f}) {
        eye(b, {s * 0.074f, 0.080f, 0.695f}, 0.022f, kStd);
        const uint32_t first = b.vertexCount();
        fin(b, {.root = {s * 0.27f, 0.0f, 0.42f}, .tip = {s * 0.92f, -0.04f, 0.16f}, .chord = 0.24f, .end = 0.11f, .sweep = 0.26f, .thick = 0.13f}, skin, s > 0 ? light : skin, kWing, 9);
        fin(b, {.root = {s * 0.20f, -0.02f, -0.32f}, .tip = {s * 0.40f, -0.03f, -0.58f}, .chord = 0.19f, .end = 0.12f, .sweep = 0.06f, .thick = 0.12f}, skin, skin, kWing, 5);
        b.setSway(first, [](vec3 p) { return p.x * (p.z < -0.2f ? 0.45f : 0.85f); });
    }
}

void meshManta(MeshBuilder& b) { // 4 m from tip to tip
    const vec3 top{0.026f, 0.036f, 0.054f}, patch{0.33f, 0.37f, 0.41f}, white{0.72f, 0.73f, 0.73f};
    body(b, {{-1.05f, 0.03f, 0.03f, 0.03f}, {-0.70f, 0.26f, 0.10f, 0.08f}, {-0.10f, 0.50f, 0.19f, 0.15f}, {0.50f, 0.52f, 0.18f, 0.14f}, {0.85f, 0.42f, 0.11f, 0.09f}, {0.95f, 0.30f, 0.04f, 0.04f}}, 22, 26,
         [&](vec3 p, vec3 around) { return around.y < -0.05f ? white : p.z > 0.30f && p.z < 0.62f && std::abs(p.x) > 0.16f ? patch : top; }, kWing);
    for (const float s : {-1.0f, 1.0f}) {
        fin(b, {.root = {s * 0.30f, 0.0f, 0.74f}, .tip = {s * 2.05f, 0.0f, 0.02f}, .chord = 1.45f, .end = 0.10f, .sweep = 0.12f, .thick = 0.055f}, s > 0 ? top : white, s > 0 ? white : top, kWing, 14);
        fin(b, {.root = {s * 0.32f, -0.01f, 0.86f}, .tip = {s * 0.25f, -0.10f, 1.30f}, .chord = 0.17f, .end = 0.10f, .thick = 0.14f, .back = {0, -1, 0}}, top, top, kWing, 5); // the horns
        eye(b, {s * 0.43f, 0.03f, 0.80f}, 0.035f, kWing);
    }
    b.tube({{0, 0.02f, -0.95f}, {0, 0.02f, -1.7f}, {0, 0.0f, -2.5f}}, {0.030f, 0.016f, 0.005f}, 7, [&](int, int) { return top; }, kWing, true, true);
    b.setSway(0, [](vec3 p) { return 0.40f * p.x * std::abs(p.x); });
}

} // namespace ocean
