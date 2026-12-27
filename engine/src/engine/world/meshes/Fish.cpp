#include "engine/world/meshes/MeshBuilder.hpp"
#include "engine/world/meshes/Meshes.hpp"

// The fish of fishing/FishType.hpp. All are one metre long, from the nose at +Z 0.5 to the end of the tail
// at -0.5: the instance's scale makes them their size. A new one needs a case in draw(): usually a Body
// with its own proportions and colours, fins, eyes, and whatever makes it special.
namespace ocean {

namespace {

constexpr MeshMaterial kSkin = MeshMaterial::Creature;
constexpr float kRoot = -0.30f; // where the tail fin begins

vec3 rgb(uint32_t hex) { // sRGB
    const auto part = [&](int shift) { return std::pow(static_cast<float>(hex >> shift & 255u) / 255.0f, 2.2f); };
    return {part(16), part(8), part(0)};
}

struct Body {
    float height = 0.15f, width = 0.075f; // half, at the deepest place
    float peak = 0.36f;                   // where that is: 0 = nose, 1 = root of the tail
    float blunt = 0.8f;                   // low = square ends
    float root = 0.022f;                  // half height in front of the tail
    float bend = 0.0f;                    // of the back, upwards
};

class Fish {
public:
    Fish(MeshBuilder& b, Doneness done) : m_b(b), m_done(done) {}

    // On the fire everything turns golden, then black
    vec3 tone(vec3 c, vec3 p) const {
        if (m_done == Doneness::Raw) return c;
        const float light = glm::dot(c, vec3(0.3f, 0.5f, 0.2f));
        if (m_done == Doneness::Burnt) return vec3(0.018f, 0.015f, 0.013f) + 0.03f * light * vec3(1.0f, 0.8f, 0.7f);
        const vec3 golden = vec3(0.50f, 0.235f, 0.065f) * (0.55f + 0.9f * std::sqrt(light));
        const bool grill = glm::fract((p.z + 0.5f * p.y) * 8.0f + 0.2f) < 0.24f;
        return grill ? vec3(0.085f, 0.035f, 0.014f) : glm::mix(golden, c, 0.12f);
    }
    using Paint = std::function<vec3(float s, float up, float side)>; // s: nose to tail, up: 1 = back .. -1 = belly

    static float profile(const Body& d, float s) {
        const float p = std::log(0.5f) / std::log(d.peak), k = std::pow(std::max(std::sin(kPi * std::pow(s, p)), 0.0f), d.blunt);
        return std::max(k, d.root / d.height * glm::smoothstep(0.3f, 1.0f, s));
    }
    void body(const Body& d, const Paint& paint, int rings = 24, int around = 14, bool facets = false) {
        m_body = d;
        const uint32_t base = m_b.vertexCount();
        const auto at = [&](int i, int k) {
            const float s = static_cast<float>(i) / static_cast<float>(rings), a = 2.0f * kPi * static_cast<float>(k) / static_cast<float>(around), r = profile(d, s);
            return vec3(d.width * r * std::sin(a), d.height * r * std::cos(a) + arch(s), 0.5f - 0.8f * s);
        };
        const auto shade = [&](int i, int k) {
            const float a = 2.0f * kPi * static_cast<float>(k) / static_cast<float>(around);
            return tone(paint(static_cast<float>(i) / static_cast<float>(rings), std::cos(a), std::sin(a)), at(i, k));
        };
        if (facets) {
            for (int i = 0; i < rings; ++i)
                for (int k = 0; k < around; ++k) m_b.flatQuad(at(i, k), at(i + 1, k), at(i + 1, k + 1), at(i, k + 1), shade(i, k), kSkin);
        } else {
            for (int i = 0; i <= rings; ++i)
                for (int k = 0; k <= around; ++k) {
                    const vec3 along = at(std::min(i + 1, rings), k) - at(std::max(i - 1, 0), k), round = at(i, k + 1) - at(i, k - 1);
                    vec3 n = glm::cross(along, round);
                    const vec3 out = at(i, k) - vec3(0.0f, arch(static_cast<float>(i) / static_cast<float>(rings)), at(i, k).z);
                    if (glm::dot(n, n) < 1e-12f) n = vec3(0.0f, 0.0f, i == 0 ? 1.0f : -1.0f);
                    else if (glm::dot(n, out) < 0.0f) n = -n;
                    m_b.vertex(at(i, k), n, shade(i, k), kSkin);
                }
            const auto ring = static_cast<uint32_t>(around + 1);
            for (uint32_t i = 0; i < static_cast<uint32_t>(rings); ++i)
                for (uint32_t k = 0; k < static_cast<uint32_t>(around); ++k) m_b.quad(base + i * ring + k, base + (i + 1) * ring + k, base + (i + 1) * ring + k + 1, base + i * ring + k + 1);
        }
    }
    float arch(float s) const { return m_body.bend * std::sin(kPi * s); }
    // A point on the skin
    vec3 skin(float s, float up, float side) const {
        const float r = profile(m_body, s);
        return {m_body.width * r * side, m_body.height * r * up + arch(s), 0.5f - 0.8f * s};
    }

    void sheet(std::initializer_list<vec3> points, vec3 color) { // a fin: a fan from the first point
        const std::vector<vec3> p(points);
        for (size_t i = 1; i + 1 < p.size(); ++i) m_b.flatTri(p[0], p[i], p[i + 1], tone(color * (i % 2 ? 1.0f : 0.86f), p[i]), kSkin);
    }
    void tail(float half, float fork, vec3 color) { // fork: 0 = a paddle .. 1 = a sickle
        const float y = arch(1.0f), r = std::max(m_body.root, 0.012f), notch = glm::mix(-0.50f, -0.36f, fork);
        sheet({{0, y, kRoot + 0.05f}, {0, y + r, kRoot}, {0, y + half, -0.5f}, {0, y + 0.45f * half, glm::mix(-0.5f, -0.44f, fork)}, {0, y, notch}}, color);
        sheet({{0, y, kRoot + 0.05f}, {0, y, notch}, {0, y - 0.45f * half, glm::mix(-0.5f, -0.44f, fork)}, {0, y - half, -0.5f}, {0, y - r, kRoot}}, color * 0.92f);
    }
    // Along the back from s0 to s1, highest at `peak` of the way; below = under the belly
    void crest(float s0, float s1, float high, float peak, vec3 color, bool below = false, int spikes = 0) {
        constexpr int kSteps = 9;
        const float up = below ? -1.0f : 1.0f;
        const auto at = [&](int i, bool top) {
            const float t = static_cast<float>(i) / kSteps, s = glm::mix(s0, s1, t);
            const float h = high * std::pow(t < peak ? t / peak : (1.0f - t) / (1.0f - peak), 0.6f) * (spikes && i % 2 ? 0.72f : 1.0f);
            return skin(s, 0.93f * up, 0.0f) + (top ? vec3(0.0f, up * h, -0.35f * h) : vec3(0.0f));
        };
        for (int i = 0; i < kSteps; ++i) {
            const vec3 c = tone(color * (i % 2 ? 1.0f : 0.85f), at(i, true));
            m_b.flatTri(at(i, false), at(i, true), at(i + 1, true), c, kSkin);
            m_b.flatTri(at(i, false), at(i + 1, true), at(i + 1, false), c, kSkin);
        }
    }
    void sideFins(float s, float up, float length, vec3 color, float droop = 0.35f) {
        for (const float x : {-1.0f, 1.0f}) {
            const vec3 p = skin(s, up, 0.92f * x);
            sheet({p, p + vec3(x * 0.55f, -droop, -0.55f) * length, p + vec3(x * 0.42f, -droop - 0.32f, -0.95f) * length, p + vec3(x * 0.10f, -0.32f, -0.52f) * length}, color);
        }
    }
    void eyes(float s, float up, float size, vec3 iris = {0.02f, 0.02f, 0.025f}) {
        for (const float x : {-1.0f, 1.0f}) {
            const float out = std::sqrt(std::max(1.0f - up * up, 0.0f));
            eye(skin(s, up, 0.94f * out * x), glm::normalize(vec3(x, 0.10f, 0.32f)), size, iris);
        }
    }
    void eye(vec3 p, vec3 way, float size, vec3 iris = {0.02f, 0.02f, 0.025f}) {
        ball(p, vec3(size), vec3(0.88f, 0.87f, 0.82f));
        if (m_done != Doneness::Raw) return; // gone white
        ball(p + way * 0.52f * size, vec3(0.62f * size), iris);
        ball(p + way * 0.98f * size + vec3(0.0f, 0.30f * size, 0.12f * size), vec3(0.20f * size), vec3(0.95f));
    }
    void ball(vec3 p, vec3 radii, vec3 color, int fine = 1) {
        m_b.sphere(p, radii, fine, [&](vec3 d) { return tone(color, p + d * radii); }, kSkin);
    }
    void smile(float s, float wide, float droop, vec3 color = {0.05f, 0.025f, 0.03f}) { // droop < 0: a grin
        std::vector<vec3> line;
        for (int i = 0; i <= 8; ++i) {
            const float a = (static_cast<float>(i) / 4.0f - 1.0f), out = std::sqrt(std::max(1.0f - 0.10f, 0.0f));
            line.push_back(skin(s + 0.10f * std::abs(a) * wide, -0.28f - droop * a * a, out * std::clamp(a * 1.15f, -1.0f, 1.0f)) + vec3(0.0f, 0.0f, 0.004f));
        }
        tube(line, 0.006f, color, 5);
    }
    void tube(const std::vector<vec3>& line, float r, vec3 color, int around = 6, float end = -1.0f) {
        std::vector<float> radius(line.size());
        for (size_t i = 0; i < line.size(); ++i) radius[i] = end < 0.0f ? r : glm::mix(r, end, static_cast<float>(i) / static_cast<float>(line.size() - 1));
        m_b.tube(line, radius, around, [&](int i, int) { return tone(color, line[static_cast<size_t>(i)]); }, kSkin);
    }
    void cone(vec3 base, vec3 tip, float r, vec3 color, int around = 5) { m_b.cone(base, tip, r, around, tone(color, base), kSkin); }
    void lamp(vec3 p, float r, vec3 color) { m_b.sphere(p, vec3(r), 1, [&](vec3) { return tone(color, p); }, m_done == Doneness::Raw ? MeshMaterial::Lamp : kSkin); }
    MeshBuilder& raw() { return m_b; }
    Doneness done() const { return m_done; }

private:
    MeshBuilder& m_b;
    Doneness m_done;
    Body m_body;
};

float band(float x, float at, float half) { return 1.0f - glm::smoothstep(half * 0.75f, half * 1.25f, std::abs(x - at)); }
Fish::Paint shaded(vec3 back, vec3 side, vec3 belly) {
    return [=](float, float up, float) { return up > 0.1f ? glm::mix(side, back, glm::smoothstep(0.1f, 0.65f, up)) : glm::mix(side, belly, glm::smoothstep(-0.05f, -0.6f, up)); };
}

void draw(Fish& f, FishKind kind) {
    const vec3 white(0.82f, 0.83f, 0.80f), dark(0.03f, 0.03f, 0.04f);
    switch (kind) {
    case FishKind::Sardine: {
        const auto skin = shaded(rgb(0x2f5a78), rgb(0x9fb8c4), white);
        f.body({.height = 0.098f, .width = 0.052f, .peak = 0.40f}, [&](float s, float up, float x) { return up > 0.0f && up < 0.45f && glm::fract(s * 9.0f) < 0.4f && s > 0.25f ? rgb(0x3a5e74) : skin(s, up, x); });
        f.tail(0.105f, 0.9f, rgb(0x54788c)), f.crest(0.42f, 0.60f, 0.055f, 0.3f, rgb(0x54788c)), f.crest(0.66f, 0.85f, 0.025f, 0.3f, rgb(0x8fa8b4), true);
        f.sideFins(0.27f, -0.55f, 0.10f, rgb(0x8fa8b4)), f.eyes(0.13f, 0.22f, 0.024f), f.smile(0.045f, 0.7f, 0.0f);
        break;
    }
    case FishKind::Clownfish: {
        const vec3 orange = rgb(0xf47a12);
        f.body({.height = 0.185f, .width = 0.095f, .peak = 0.40f, .blunt = 0.7f, .root = 0.05f}, [&](float s, float up, float) {
            for (const auto& [at, half] : {std::pair(0.26f, 0.052f), std::pair(0.56f, 0.062f), std::pair(0.93f, 0.034f)}) {
                const float d = std::abs(s - at - 0.05f * (1.0f - up * up));
                if (d < half) return vec3(0.86f);
                if (d < half + 0.025f) return dark;
            }
            return orange * (up > 0.6f ? 0.85f : 1.0f);
        }, 40);
        f.tail(0.125f, 0.0f, orange), f.crest(0.30f, 0.88f, 0.085f, 0.62f, orange), f.crest(0.62f, 0.90f, 0.07f, 0.5f, orange, true);
        f.sideFins(0.36f, -0.25f, 0.18f, orange * 0.95f, 0.15f), f.eyes(0.13f, 0.30f, 0.036f), f.smile(0.05f, 1.0f, -0.3f);
        break;
    }
    case FishKind::Butterflyfish: {
        const vec3 yellow = rgb(0xf8d020);
        f.body({.height = 0.30f, .width = 0.060f, .peak = 0.50f, .blunt = 0.95f, .root = 0.05f}, [&](float s, float up, float) {
            if (band(s, 0.21f, 0.045f) > 0.5f) return dark;
            if (glm::length(glm::vec2((s - 0.78f) * 3.0f, up - 0.35f)) < 0.30f) return dark;
            return s < 0.42f ? glm::mix(vec3(0.86f), yellow, glm::smoothstep(0.24f, 0.42f, s)) : yellow;
        }, 34, 16);
        f.tail(0.10f, 0.0f, vec3(0.80f, 0.74f, 0.45f)), f.crest(0.30f, 0.97f, 0.11f, 0.7f, yellow), f.crest(0.55f, 0.97f, 0.10f, 0.6f, yellow, true);
        f.cone({0, -0.005f, 0.47f}, {0, -0.01f, 0.56f}, 0.028f, vec3(0.80f), 8);
        f.sideFins(0.40f, -0.2f, 0.13f, vec3(0.85f, 0.75f, 0.35f), 0.1f), f.eyes(0.205f, 0.36f, 0.030f);
        break;
    }
    case FishKind::Mackerel: {
        const vec3 green = rgb(0x1d7a78), belly = rgb(0xdfe9e4);
        f.body({.height = 0.095f, .width = 0.068f, .peak = 0.38f, .root = 0.014f}, [&](float s, float up, float) {
            if (up < 0.05f) return belly;
            const float wave = s * 13.0f + 0.7f * std::sin(up * 7.0f);
            return up > 0.12f && glm::fract(wave) < 0.38f && s > 0.16f ? rgb(0x0c2c34) : glm::mix(rgb(0x7fb8a8), green, glm::smoothstep(0.05f, 0.5f, up));
        }, 52);
        f.tail(0.13f, 1.0f, rgb(0x2a5c60)), f.crest(0.36f, 0.52f, 0.06f, 0.25f, rgb(0x2a5c60));
        for (int i = 0; i < 4; ++i)
            for (const bool below : {false, true}) f.crest(0.74f + 0.06f * static_cast<float>(i), 0.785f + 0.06f * static_cast<float>(i), 0.018f, 0.3f, rgb(0x2a5c60), below);
        f.sideFins(0.27f, -0.1f, 0.10f, rgb(0x6f9c98)), f.eyes(0.12f, 0.20f, 0.021f), f.smile(0.05f, 0.9f, 0.1f);
        break;
    }
    case FishKind::Parrotfish: {
        const vec3 teal = rgb(0x18a89a), pink = rgb(0xf2789c), yellow = rgb(0xf4d040);
        f.body({.height = 0.165f, .width = 0.085f, .peak = 0.34f, .blunt = 0.6f, .root = 0.055f}, [&](float s, float up, float x) {
            if (s < 0.05f) return rgb(0xe8f0d8);
            if (s < 0.24f && std::abs(up - 0.28f + 0.9f * (s - 0.13f)) < 0.10f) return pink;
            const float scale = std::sin(s * 62.0f) * std::sin((up + 0.4f * x) * 9.0f);
            return glm::mix(up < -0.45f ? yellow : teal, pink, scale > 0.55f ? 0.65f : 0.0f);
        }, 44, 18);
        f.ball({0, -0.004f, 0.492f}, {0.030f, 0.036f, 0.032f}, rgb(0xdfe8d0)); // the beak
        f.tail(0.13f, 0.35f, rgb(0x3060c0)), f.crest(0.25f, 0.92f, 0.05f, 0.5f, pink, false, 1), f.crest(0.60f, 0.92f, 0.04f, 0.5f, rgb(0x3060c0), true);
        f.sideFins(0.32f, -0.1f, 0.16f, yellow, 0.15f), f.eyes(0.14f, 0.42f, 0.026f, rgb(0x702010)), f.smile(0.045f, 0.6f, -0.4f);
        break;
    }
    case FishKind::Snapper: {
        const vec3 red = rgb(0xc4321e);
        f.body({.height = 0.175f, .width = 0.080f, .peak = 0.32f, .blunt = 0.78f, .root = 0.038f}, [&](float s, float up, float) { return glm::mix(up < -0.3f ? rgb(0xf6c4b0) : red, rgb(0xe88868), std::sin(s * 70.0f) * std::sin(up * 10.0f) > 0.35f ? 0.5f : 0.0f); }, 36, 16);
        f.tail(0.145f, 0.55f, red * 0.9f), f.crest(0.26f, 0.90f, 0.085f, 0.25f, red * 0.85f, false, 1), f.crest(0.66f, 0.86f, 0.06f, 0.3f, red * 0.9f, true);
        f.sideFins(0.30f, -0.2f, 0.17f, rgb(0xe06a50)), f.eyes(0.15f, 0.36f, 0.033f, rgb(0x601008)), f.smile(0.05f, 1.2f, 0.25f);
        break;
    }
    case FishKind::Pufferfish: {
        const vec3 yellow = rgb(0xe8b83a);
        f.body({.height = 0.245f, .width = 0.235f, .peak = 0.44f, .blunt = 0.55f, .root = 0.030f}, [&](float s, float up, float x) {
            if (up < -0.15f) return rgb(0xfaf0d2);
            return std::sin(s * 31.0f + 1.0f) * std::sin(x * 6.0f + up * 5.0f) > 0.45f ? rgb(0x6a4a1c) : yellow;
        }, 26, 20);
        for (int i = 0; i < 46; ++i) { // it has taken offence
            const float s = 0.17f + 0.56f * (static_cast<float>(i) + 0.5f) / 46.0f, a = 2.399963f * static_cast<float>(i);
            const vec3 p = f.skin(s, std::cos(a), std::sin(a)), out = glm::normalize(vec3(std::sin(a), std::cos(a), 1.2f * (0.42f - s)));
            f.cone(p - 0.01f * out, p + 0.062f * out, 0.013f, rgb(0xf0dca8), 4);
        }
        f.tail(0.085f, 0.0f, yellow * 0.9f), f.crest(0.70f, 0.88f, 0.06f, 0.4f, yellow * 0.9f), f.sideFins(0.42f, 0.0f, 0.13f, rgb(0xf0d078), 0.0f);
        f.eyes(0.15f, 0.42f, 0.050f), f.ball({0, -0.02f, 0.487f}, {0.040f, 0.026f, 0.030f}, rgb(0xd88870));
        break;
    }
    case FishKind::Flounder: { // lies on its side for good: wide, flat, both eyes on top
        const vec3 brown = rgb(0x86683c);
        f.body({.height = 0.030f, .width = 0.235f, .peak = 0.45f, .blunt = 0.85f, .root = 0.018f}, [&](float s, float up, float x) {
            if (up < -0.2f) return rgb(0xeee2c6);
            return std::sin(s * 24.0f + 2.0f * x) * std::sin(x * 9.0f) > 0.5f ? rgb(0xc88a3c) : std::sin(s * 47.0f) * std::sin(x * 17.0f + 1.0f) > 0.6f ? rgb(0x4c3820) : brown;
        }, 40, 22);
        for (const float x : {-1.0f, 1.0f})
            for (int i = 0; i < 9; ++i) { // a hem all round
                const auto rim = [&](int k, float out) { const float s = 0.16f + 0.08f * static_cast<float>(k); return f.skin(s, 0.0f, x) + vec3(x * out * std::sin(kPi * (static_cast<float>(k) + 0.6f) / 10.2f), 0.0f, -0.01f); };
                f.sheet({rim(i, 0.0f), rim(i, 0.075f), rim(i + 1, 0.075f), rim(i + 1, 0.0f)}, brown * (i % 2 ? 0.75f : 0.62f));
            }
        f.sheet({{0, 0, -0.27f}, {0.02f, 0, -0.30f}, {0.10f, 0, -0.49f}, {0, 0, -0.5f}, {-0.10f, 0, -0.49f}, {-0.02f, 0, -0.30f}}, brown * 0.7f);
        f.eye({0.035f, 0.036f, 0.385f}, glm::normalize(vec3(0.1f, 1.0f, 0.3f)), 0.026f), f.eye({-0.045f, 0.036f, 0.360f}, glm::normalize(vec3(-0.1f, 1.0f, 0.3f)), 0.026f);
        f.smile(0.05f, 0.8f, 0.2f);
        break;
    }
    case FishKind::Cod: {
        const vec3 olive = rgb(0x82844c);
        f.body({.height = 0.125f, .width = 0.088f, .peak = 0.30f, .blunt = 0.72f, .root = 0.022f}, [&](float s, float up, float x) {
            if (std::abs(up - 0.18f - 0.10f * std::sin(s * 5.0f)) < 0.05f) return rgb(0xe8e6d0);
            if (up < -0.35f) return rgb(0xecebd8);
            return std::sin(s * 39.0f + 3.0f * x) * std::sin(up * 13.0f) > 0.45f ? rgb(0x4a4824) : olive;
        }, 40, 16);
        const vec3 fin = rgb(0x6a6a3c);
        f.tail(0.105f, 0.1f, fin), f.crest(0.26f, 0.44f, 0.085f, 0.4f, fin), f.crest(0.46f, 0.68f, 0.070f, 0.35f, fin), f.crest(0.70f, 0.90f, 0.050f, 0.35f, fin);
        f.crest(0.50f, 0.68f, 0.055f, 0.35f, fin, true), f.crest(0.70f, 0.90f, 0.045f, 0.35f, fin, true);
        f.sideFins(0.29f, -0.15f, 0.14f, fin), f.eyes(0.13f, 0.40f, 0.028f), f.smile(0.05f, 1.1f, 0.35f);
        f.tube({{0, -0.075f, 0.43f}, {0, -0.115f, 0.425f}, {0, -0.135f, 0.405f}}, 0.006f, olive, 5, 0.002f); // the beard
        break;
    }
    case FishKind::Salmon: {
        const vec3 back = rgb(0x4e6a7a), blush = rgb(0xee7a68);
        f.body({.height = 0.118f, .width = 0.072f, .peak = 0.38f, .root = 0.028f}, [&](float s, float up, float x) {
            if (up > 0.25f) return std::sin(s * 55.0f + 4.0f * x) * std::sin(up * 21.0f) > 0.6f ? rgb(0x1c2a34) : back;
            return up < -0.55f ? white : glm::mix(blush, rgb(0xc8d0d0), glm::smoothstep(0.35f, 0.15f, s));
        }, 44, 16);
        f.tail(0.125f, 0.35f, rgb(0x5a6c78)), f.crest(0.42f, 0.58f, 0.065f, 0.3f, rgb(0x5a6c78)), f.crest(0.82f, 0.88f, 0.022f, 0.4f, blush), f.crest(0.70f, 0.84f, 0.05f, 0.3f, rgb(0xc89a90), true);
        f.sideFins(0.25f, -0.55f, 0.11f, rgb(0xb0a0a0)), f.eyes(0.13f, 0.25f, 0.021f, rgb(0x201808)), f.smile(0.05f, 1.5f, 0.05f);
        break;
    }
    case FishKind::Moonfish: { // a disc, pale as its namesake, seas and all
        f.body({.height = 0.33f, .width = 0.085f, .peak = 0.47f, .blunt = 0.62f, .root = 0.035f}, [&](float s, float up, float) {
            for (const glm::vec3 sea : {glm::vec3(0.55f, 0.45f, 0.16f), glm::vec3(0.40f, 0.05f, 0.10f), glm::vec3(0.68f, -0.10f, 0.13f), glm::vec3(0.52f, -0.45f, 0.09f)})
                if (glm::length(glm::vec2(1.2f * (s - sea.x), 0.5f * (up - sea.y))) < sea.z) return rgb(0x9cbcec);
            return rgb(0xdce9ff);
        }, 36, 22);
        f.tail(0.12f, 0.8f, rgb(0xb8cff8)), f.crest(0.42f, 0.95f, 0.14f, 0.15f, rgb(0xa8c4f4)), f.crest(0.48f, 0.95f, 0.13f, 0.15f, rgb(0xa8c4f4), true);
        f.sideFins(0.36f, -0.1f, 0.15f, rgb(0xc4d8fc), -0.1f), f.eyes(0.17f, 0.18f, 0.042f, rgb(0x1a2860)), f.smile(0.055f, 0.7f, -0.35f);
        break;
    }
    case FishKind::Squid: { // backwards, as they go: the point first, the arms trailing
        const vec3 pink = rgb(0xd8586e), pale = rgb(0xf4c0ba);
        f.body({.height = 0.085f, .width = 0.085f, .peak = 0.62f, .blunt = 0.6f, .root = 0.070f}, [&](float s, float up, float x) { return std::sin(s * 53.0f + 3.0f * x) * std::sin(up * 11.0f + 2.0f * x) > 0.55f ? pink * 0.55f : glm::mix(pink, pale, up < -0.4f ? 0.6f : 0.0f); }, 30, 16);
        for (const float x : {-1.0f, 1.0f}) f.sheet({{0, 0.01f, 0.48f}, {x * 0.19f, 0.01f, 0.33f}, {x * 0.15f, 0.01f, 0.24f}, {x * 0.05f, 0.01f, 0.17f}}, pink * 0.85f);
        f.ball({0, 0, -0.10f}, {0.070f, 0.066f, 0.075f}, pale, 2);
        for (const float x : {-1.0f, 1.0f}) f.eye({x * 0.066f, 0.012f, -0.10f}, glm::normalize(vec3(x, 0.15f, 0.0f)), 0.032f);
        for (int i = 0; i < 10; ++i) {
            const float a = 0.628f * static_cast<float>(i) + 0.3f, reach = i % 5 == 0 ? 0.35f : 0.24f + 0.02f * static_cast<float>(i % 3);
            std::vector<vec3> arm;
            for (int k = 0; k <= 6; ++k) {
                const float t = static_cast<float>(k) / 6.0f, r = 0.045f + 0.055f * std::sin(2.6f * t);
                arm.push_back({r * std::cos(a + 0.5f * t), r * std::sin(a + 0.5f * t), -0.14f - reach * t});
            }
            f.tube(arm, 0.017f, i % 2 ? pink : pale, 5, 0.004f);
            if (i % 5 == 0) f.ball(arm.back(), {0.016f, 0.016f, 0.026f}, pale);
        }
        break;
    }
    case FishKind::Barracuda: {
        const auto skin = shaded(rgb(0x4a5f6a), rgb(0xa8b8be), rgb(0xe8efee));
        f.body({.height = 0.062f, .width = 0.044f, .peak = 0.42f, .blunt = 0.6f, .root = 0.016f}, [&](float s, float up, float x) { return up > 0.05f && glm::fract(s * 15.0f - 0.8f * up) < 0.30f && s > 0.2f ? rgb(0x2a3a44) : skin(s, up, x); }, 56);
        f.tail(0.105f, 0.85f, rgb(0x34444c)), f.crest(0.42f, 0.52f, 0.045f, 0.3f, rgb(0x4a5a62)), f.crest(0.76f, 0.88f, 0.045f, 0.3f, rgb(0x4a5a62)), f.crest(0.76f, 0.88f, 0.045f, 0.3f, rgb(0x4a5a62), true);
        f.tube({{0, -0.022f, 0.38f}, {0, -0.026f, 0.47f}, {0, -0.010f, 0.525f}}, 0.022f, rgb(0xb4c2c6), 8, 0.008f); // it leads with its chin
        for (int i = 0; i < 7; ++i)
            for (const float x : {-1.0f, 1.0f}) f.cone({x * (0.018f - 0.0012f * static_cast<float>(i)), -0.004f, 0.40f + 0.016f * static_cast<float>(i)}, {x * 0.018f, 0.014f, 0.402f + 0.016f * static_cast<float>(i)}, 0.004f, vec3(0.9f), 4);
        f.sideFins(0.27f, -0.2f, 0.08f, rgb(0x6a7c84)), f.eyes(0.155f, 0.42f, 0.020f, rgb(0x301c04));
        break;
    }
    case FishKind::Dolphinfish: {
        const vec3 green = rgb(0x1f9c54), gold = rgb(0xf4cc2c), blue = rgb(0x1a78c8);
        f.body({.height = 0.128f, .width = 0.055f, .peak = 0.20f, .blunt = 0.55f, .root = 0.018f}, [&](float s, float up, float x) {
            if (up < 0.15f && std::sin(s * 71.0f + 5.0f * x) * std::sin(up * 19.0f) > 0.62f) return blue;
            return up > 0.15f ? glm::mix(green, blue, glm::smoothstep(0.5f, 1.0f, up)) : glm::mix(green, gold, glm::smoothstep(0.15f, -0.3f, up));
        }, 48, 16);
        f.tail(0.155f, 1.0f, gold), f.crest(0.07f, 0.93f, 0.10f, 0.22f, blue), f.crest(0.50f, 0.93f, 0.04f, 0.25f, gold, true);
        f.sideFins(0.25f, -0.3f, 0.13f, rgb(0x7cc45c)), f.eyes(0.10f, 0.10f, 0.023f), f.smile(0.055f, 1.0f, 0.1f);
        break;
    }
    case FishKind::Anglerfish: {
        const vec3 murk = rgb(0x46343e);
        f.body({.height = 0.235f, .width = 0.180f, .peak = 0.33f, .blunt = 0.5f, .root = 0.045f}, [&](float s, float up, float x) { return std::sin(s * 37.0f) * std::sin(up * 9.0f + 5.0f * x) > 0.5f ? murk * 1.8f : up < -0.5f ? murk * 1.5f : murk; }, 28, 18);
        f.ball({0, -0.070f, 0.375f}, {0.150f, 0.085f, 0.105f}, rgb(0x180810), 2); // the mouth
        for (int i = 0; i < 9; ++i) {
            const float a = -1.25f + 0.3125f * static_cast<float>(i), x = 0.148f * std::sin(a), z = 0.375f + 0.105f * std::cos(a);
            f.cone({x, -0.115f, z}, {0.92f * x, -0.030f - 0.022f * static_cast<float>(i % 2), z + 0.012f}, 0.011f, rgb(0xf0ecd0), 4);
            f.cone({x, -0.010f, z - 0.02f}, {0.95f * x, -0.082f + 0.02f * static_cast<float>(i % 2), z + 0.004f}, 0.010f, rgb(0xf0ecd0), 4);
        }
        f.tube({{0, 0.20f, 0.27f}, {0, 0.34f, 0.32f}, {0, 0.39f, 0.43f}, {0, 0.33f, 0.52f}, {0, 0.27f, 0.545f}}, 0.010f, murk * 1.6f, 6, 0.005f);
        f.lamp({0, 0.245f, 0.55f}, 0.036f, rgb(0xffe68a));
        f.tail(0.12f, 0.0f, murk * 1.5f), f.crest(0.50f, 0.90f, 0.08f, 0.4f, murk * 1.5f, false, 1), f.crest(0.66f, 0.90f, 0.06f, 0.4f, murk * 1.5f, true);
        f.sideFins(0.45f, -0.2f, 0.16f, murk * 1.7f), f.eyes(0.17f, 0.66f, 0.034f, rgb(0x103028));
        break;
    }
    case FishKind::EagleRay: { // wings to both sides, and a long thin tail
        const vec3 blue = rgb(0x24406c);
        const auto wing = [&](float x, float t) { return vec3(x * (0.05f + 0.47f * t), 0.055f * (1.0f - t) * (1.0f - 0.4f * t) + 0.035f * t * t, 0.0f); };
        constexpr int kSpan = 7;
        for (const float x : {-1.0f, 1.0f})
            for (const float up : {1.0f, -1.0f})
                for (int i = 0; i < kSpan; ++i) {
                    const auto edge = [&](int k, float back) { // front and back edge of the wing
                        const float t = static_cast<float>(k) / kSpan, front = 0.40f - 0.30f * std::pow(t, 1.4f), rear = -0.04f + 0.10f * std::pow(t, 1.1f) - 0.06f * std::sin(kPi * t);
                        vec3 p = wing(x, t);
                        p.y *= up * (back == 0.0f || back == 1.0f ? 0.1f : 1.0f);
                        p.z = glm::mix(front, rear, back);
                        return p;
                    };
                    for (int r = 0; r < 4; ++r) {
                        const float a = static_cast<float>(r) / 4.0f, b = static_cast<float>(r + 1) / 4.0f;
                        const bool spot = up > 0.0f && (i * 3 + r * 5) % 4 == 1;
                        const vec3 c = up < 0.0f ? rgb(0xf0f0ea) : spot ? rgb(0xe8eef4) : blue * (0.9f + 0.1f * static_cast<float>(r % 2));
                        f.sheet({edge(i, a), edge(i + 1, a), edge(i + 1, b), edge(i, b)}, c);
                    }
                }
        f.body({.height = 0.075f, .width = 0.088f, .peak = 0.32f, .blunt = 0.6f, .root = 0.012f}, [&](float s, float up, float x) { return up < -0.1f ? rgb(0xf0f0ea) : std::sin(s * 40.0f) * std::sin(x * 9.0f) > 0.6f ? rgb(0xe8eef4) : blue; }, 22, 14);
        f.tube({{0, 0, -0.28f}, {0.01f, 0.01f, -0.42f}, {-0.01f, 0.0f, -0.56f}, {0.015f, 0.01f, -0.74f}}, 0.013f, blue * 0.8f, 6, 0.002f);
        f.eyes(0.15f, 0.25f, 0.024f), f.smile(0.07f, 0.9f, -0.2f);
        break;
    }
    case FishKind::Grouper: {
        const vec3 brown = rgb(0x745238);
        f.body({.height = 0.195f, .width = 0.125f, .peak = 0.34f, .blunt = 0.6f, .root = 0.055f}, [&](float s, float up, float x) {
            const float blotch = std::sin(s * 13.0f + 2.0f * up) * std::sin(up * 5.0f + s * 9.0f);
            return std::sin(s * 61.0f + 5.0f * x) * std::sin(up * 23.0f) > 0.68f ? rgb(0xd8bc94) : blotch > 0.3f ? brown * 0.55f : up < -0.6f ? rgb(0xb89a78) : brown;
        }, 48, 20);
        f.tail(0.135f, 0.0f, brown * 0.75f), f.crest(0.26f, 0.88f, 0.075f, 0.6f, brown * 0.75f, false, 1), f.crest(0.66f, 0.88f, 0.06f, 0.5f, brown * 0.75f, true);
        f.sideFins(0.36f, -0.25f, 0.16f, brown * 0.9f), f.eyes(0.15f, 0.55f, 0.026f, rgb(0x402008));
        f.tube({{-0.085f, -0.070f, 0.425f}, {-0.05f, -0.045f, 0.482f}, {0, -0.038f, 0.502f}, {0.05f, -0.045f, 0.482f}, {0.085f, -0.070f, 0.425f}}, 0.019f, rgb(0x9a7052), 7); // lips
        f.tube({{-0.080f, -0.095f, 0.425f}, {-0.05f, -0.078f, 0.485f}, {0, -0.074f, 0.505f}, {0.05f, -0.078f, 0.485f}, {0.080f, -0.095f, 0.425f}}, 0.021f, rgb(0xa87c5c), 7);
        break;
    }
    case FishKind::Tuna: {
        const auto skin = shaded(rgb(0x142c58), rgb(0x7c94ac), rgb(0xe4eaf0));
        f.body({.height = 0.132f, .width = 0.100f, .peak = 0.38f, .blunt = 0.8f, .root = 0.012f}, skin, 30, 18);
        const vec3 fin = rgb(0x22344e), yellow = rgb(0xf0c420);
        f.tail(0.175f, 1.0f, fin), f.crest(0.32f, 0.50f, 0.085f, 0.2f, fin), f.crest(0.52f, 0.62f, 0.12f, 0.35f, yellow), f.crest(0.56f, 0.66f, 0.12f, 0.35f, yellow, true);
        for (int i = 0; i < 6; ++i)
            for (const bool below : {false, true}) f.crest(0.67f + 0.045f * static_cast<float>(i), 0.70f + 0.045f * static_cast<float>(i), 0.020f, 0.3f, yellow, below);
        f.sideFins(0.27f, -0.05f, 0.17f, fin, 0.10f), f.eyes(0.105f, 0.18f, 0.024f), f.smile(0.045f, 1.0f, 0.15f);
        break;
    }
    case FishKind::Swordfish:
    case FishKind::GoldenSailfish: {
        const bool gold = kind == FishKind::GoldenSailfish;
        const vec3 back = gold ? rgb(0xe8a010) : rgb(0x2a3a60), fin = gold ? rgb(0xffc83c) : rgb(0x26304e);
        const auto skin = gold ? shaded(back, rgb(0xffd24c), rgb(0xfff2c0)) : shaded(back, rgb(0x8494ac), rgb(0xdfe6ec));
        f.body({.height = gold ? 0.078f : 0.092f, .width = 0.058f, .peak = 0.42f, .blunt = 0.9f, .root = 0.011f}, [&](float s, float up, float x) { return gold && up > -0.2f && glm::fract(s * 11.0f) < 0.16f ? rgb(0xc87808) : skin(s, up, x); }, 46, 16);
        f.tube({{0, 0.004f, 0.42f}, {0, 0.004f, 0.55f}, {0, 0.006f, 0.80f}}, 0.024f, gold ? rgb(0xfff0b0) : rgb(0x4c5a78), 8, 0.002f);
        f.tail(0.170f, 1.0f, fin);
        if (gold) f.crest(0.20f, 0.86f, 0.225f, 0.42f, fin, false, 1);
        else f.crest(0.27f, 0.42f, 0.13f, 0.25f, fin);
        f.crest(0.66f, 0.76f, 0.06f, 0.3f, fin, true), f.sideFins(0.27f, -0.4f, 0.15f, fin, 0.5f), f.eyes(0.17f, 0.20f, gold ? 0.020f : 0.026f, rgb(0x0c1438));
        break;
    }
    case FishKind::LostSole: { // a shoe's
        const vec3 leather = rgb(0x76431f), welt = rgb(0xd8ae78);
        const auto outline = [](float t) { return 0.052f + 0.058f * std::sin(kPi * std::clamp(1.0f - t, 0.0f, 1.0f) * 0.95f + 0.2f) * (t > 0.60f ? 1.0f - 0.35f * std::sin(kPi * (t - 0.6f) / 0.4f) : 1.0f); };
        constexpr int kLong = 22;
        const auto rim = [&](int i, float x, float y, float grow) {
            const float t = static_cast<float>(i) / kLong, end = std::sqrt(std::max(1.0f - std::pow(std::abs(2.0f * t - 1.0f), 9.0f), 0.0f));
            return vec3(x * (outline(t) + grow) * end + 0.022f * std::sin(kPi * t), y, 0.5f - 0.9f * t);
        };
        for (int i = 0; i < kLong; ++i) {
            const bool gap = i > 13 && i < 16;
            const vec3 c = i % 2 && !gap ? leather * 0.55f : leather;
            f.sheet({rim(i, -1, 0.022f, 0), rim(i + 1, -1, 0.022f, 0), rim(i + 1, 1, 0.022f, 0), rim(i, 1, 0.022f, 0)}, c);
            f.sheet({rim(i, -1, -0.022f, 0), rim(i + 1, -1, -0.022f, 0), rim(i + 1, 1, -0.022f, 0), rim(i, 1, -0.022f, 0)}, leather * 0.8f);
            for (const float x : {-1.0f, 1.0f}) f.sheet({rim(i, x, 0.024f, 0.004f), rim(i + 1, x, 0.024f, 0.004f), rim(i + 1, x, -0.024f, 0.004f), rim(i, x, -0.024f, 0.004f)}, welt);
        }
        f.raw().box({0.0f, 0.036f, -0.30f}, {0.056f, 0.016f, 0.075f}, f.tone(leather * 0.4f, {0, 0, -0.3f}), kSkin); // the heel
        for (const float x : {-1.0f, 1.0f}) {
            f.sheet({{x * 0.09f, 0, 0.12f}, {x * 0.21f, 0.01f, 0.05f}, {x * 0.19f, 0.01f, -0.03f}, {x * 0.08f, 0, 0.02f}}, welt * 0.9f);
            f.eye({x * 0.040f + 0.01f, 0.052f, 0.36f}, glm::normalize(vec3(0.15f * x, 0.8f, 0.6f)), 0.034f);
        }
        f.sheet({{0.01f, 0, -0.38f}, {0.10f, 0, -0.52f}, {0.01f, 0, -0.46f}, {-0.08f, 0, -0.52f}}, welt * 0.9f);
        break;
    }
    case FishKind::Duckfish: {
        const vec3 yellow = rgb(0xffd020), bill = rgb(0xf0801a);
        f.body({.height = 0.175f, .width = 0.130f, .peak = 0.42f, .blunt = 0.55f, .root = 0.045f, .bend = -0.03f}, [&](float s, float up, float) { return up > 0.0f && std::sin(s * 30.0f) * std::sin(up * 12.0f) > 0.6f ? yellow * 0.8f : yellow; }, 26, 18);
        f.ball({0, 0.150f, 0.285f}, {0.112f, 0.112f, 0.112f}, yellow, 2);
        for (const float y : {0.132f, 0.104f}) f.ball({0, y, 0.405f}, {0.062f, 0.014f, 0.068f}, bill * (y > 0.12f ? 1.0f : 0.8f), 2);
        for (const float x : {-1.0f, 1.0f}) f.eye({x * 0.078f, 0.195f, 0.350f}, glm::normalize(vec3(0.75f * x, 0.2f, 0.6f)), 0.026f);
        f.tail(0.12f, 0.2f, bill), f.crest(0.45f, 0.80f, 0.06f, 0.6f, bill), f.sideFins(0.42f, -0.05f, 0.20f, yellow * 0.88f, -0.05f), f.crest(0.55f, 0.75f, 0.07f, 0.4f, bill, true);
        break;
    }
    case FishKind::Gentlefish: {
        const vec3 blue = rgb(0x50648a);
        f.body({.height = 0.185f, .width = 0.100f, .peak = 0.36f, .blunt = 0.6f, .root = 0.04f}, [&](float s, float up, float x) {
            if (std::abs(s - 0.33f) < 0.028f) return vec3(0.9f);                                          // a collar
            if (s > 0.36f && up < -0.1f) return std::abs(x) < 0.22f ? vec3(0.88f) : rgb(0x1c1c24);        // shirt front, tails
            return s > 0.36f && up < 0.35f ? rgb(0x24242e) : blue;
        }, 44, 20);
        f.raw().tube({{0, 0.165f, 0.27f}, {0, 0.176f, 0.268f}}, {0.115f, 0.115f}, 18, [&](int, int) { return f.tone(rgb(0x121218), {0, 0.17f, 0.27f}); }, kSkin); // the hat
        f.raw().tube({{0, 0.176f, 0.268f}, {0, 0.200f, 0.264f}, {0, 0.201f, 0.264f}, {0, 0.330f, 0.244f}}, {0.074f, 0.072f, 0.071f, 0.080f}, 18, [&](int i, int) { return f.tone(i < 2 ? rgb(0x9c1c28) : rgb(0x121218), {0, 0.2f, 0.27f}); }, kSkin);
        for (const float x : {-1.0f, 1.0f}) {
            f.tube({{0, -0.045f, 0.505f}, {x * 0.040f, -0.055f, 0.500f}, {x * 0.080f, -0.050f, 0.470f}, {x * 0.108f, -0.020f, 0.455f}}, 0.016f, rgb(0x2a1a10), 6, 0.003f); // a fine moustache
            f.sheet({{0, -0.150f, 0.262f}, {x * 0.060f, -0.118f, 0.266f}, {x * 0.060f, -0.184f, 0.256f}}, rgb(0xb01c28)); // bow tie
        }
        f.eyes(0.16f, 0.30f, 0.034f);
        std::vector<vec3> monocle;
        const vec3 at = f.skin(0.16f, 0.30f, 0.95f) + vec3(0.032f, 0.004f, 0.012f);
        for (int i = 0; i <= 14; ++i) monocle.push_back(at + 0.044f * (std::cos(0.4488f * static_cast<float>(i)) * vec3(0, 1, 0) + std::sin(0.4488f * static_cast<float>(i)) * vec3(-0.31f, 0, 0.95f)));
        f.tube(monocle, 0.005f, rgb(0xf0b830), 5);
        f.tube({monocle[7], at + vec3(0.0f, -0.10f, -0.03f), at + vec3(-0.02f, -0.15f, -0.10f)}, 0.003f, rgb(0xf0b830), 4);
        f.tail(0.13f, 0.3f, blue * 0.8f), f.crest(0.42f, 0.86f, 0.06f, 0.5f, blue * 0.8f), f.sideFins(0.42f, -0.15f, 0.15f, blue * 0.9f);
        break;
    }
    case FishKind::Bananafish: {
        const vec3 yellow = rgb(0xf8d430), tip = rgb(0x5c4218);
        f.body({.height = 0.092f, .width = 0.085f, .peak = 0.48f, .blunt = 0.5f, .root = 0.030f, .bend = -0.15f}, [&](float s, float up, float x) {
            if (s < 0.03f) return tip;
            const float edge = std::abs(glm::fract((std::atan2(x, up) / (2.0f * kPi) + 0.5f) * 5.0f) - 0.5f);
            return std::sin(s * 47.0f + 4.0f * x) * std::sin(up * 13.0f + x * 3.0f) > 0.83f ? tip : edge > 0.44f ? yellow * 0.75f : s > 0.93f ? rgb(0x9aa83c) : yellow;
        }, 34, 20);
        f.tail(0.10f, 0.4f, rgb(0xa8b044)), f.crest(0.40f, 0.72f, 0.05f, 0.5f, rgb(0xa8b044)), f.sideFins(0.38f, 0.0f, 0.13f, yellow * 0.85f, 0.0f);
        f.eyes(0.17f, 0.35f, 0.034f), f.smile(0.085f, 0.8f, -0.45f);
        break;
    }
    case FishKind::Discofish: { // mirrors all over
        const std::array<vec3, 6> lights{rgb(0xff50c0), rgb(0x40e0ff), rgb(0xffe040), rgb(0xb060ff), rgb(0x60ff90), rgb(0xff8040)};
        f.body({.height = 0.205f, .width = 0.150f, .peak = 0.42f, .blunt = 0.6f, .root = 0.04f}, [&](float s, float up, float x) {
            const int i = static_cast<int>(s * 14.0f), k = static_cast<int>((std::atan2(x, up) / (2.0f * kPi) + 0.5f) * 16.0f);
            const uint32_t h = hash2i(i, k, 7u);
            return h % 3 == 0 ? vec3(0.80f, 0.84f, 0.90f) : lights[h % lights.size()] * (0.5f + 0.5f * static_cast<float>(h >> 8 & 255u) / 255.0f);
        }, 14, 16, true);
        f.tail(0.16f, 0.6f, lights[0]), f.crest(0.30f, 0.88f, 0.10f, 0.4f, lights[1], false, 1), f.crest(0.55f, 0.88f, 0.08f, 0.4f, lights[2], true), f.sideFins(0.40f, -0.1f, 0.17f, lights[3], 0.0f);
        f.eyes(0.15f, 0.32f, 0.036f), f.smile(0.06f, 1.1f, -0.5f);
        for (const float x : {-1.0f, 1.0f}) f.ball(f.skin(0.115f, 0.32f, 0.95f * x) + vec3(x * 0.026f, 0.0f, 0.016f), {0.030f, 0.026f, 0.036f}, dark, 2); // shades
        f.tube({f.skin(0.09f, 0.40f, -0.9f) + vec3(-0.02f, 0, 0.02f), {0, f.skin(0.03f, 0.40f, 0).y, 0.505f}, f.skin(0.09f, 0.40f, 0.9f) + vec3(0.02f, 0, 0.02f)}, 0.006f, dark, 5);
        break;
    }
    case FishKind::Breadfish: {
        const vec3 crust = rgb(0xb8742e), crumb = rgb(0xf4deb0);
        f.body({.height = 0.150f, .width = 0.135f, .peak = 0.48f, .blunt = 0.32f, .root = 0.07f}, [&](float s, float up, float) {
            const float slash = glm::fract(s * 5.0f - 0.35f * up);
            if (up > 0.45f && slash < 0.30f && s > 0.18f && s < 0.86f) return crumb;
            return up < -0.7f ? crust * 0.6f : up > 0.3f ? crust : glm::mix(crust, rgb(0xe0a860), 0.6f);
        }, 44, 18);
        f.tail(0.13f, 0.5f, crumb * 0.8f), f.sideFins(0.42f, -0.1f, 0.17f, crumb * 0.8f, 0.05f), f.crest(0.36f, 0.62f, 0.045f, 0.5f, rgb(0x5c9a3c)); // a lettuce leaf
        f.eyes(0.10f, 0.35f, 0.036f), f.smile(0.05f, 0.8f, -0.5f);
        for (int i = 0; i < 16; ++i) { // seeds
            const float a = 1.1f * std::sin(static_cast<float>(i) * 2.4f), s = 0.20f + 0.040f * static_cast<float>(i);
            f.ball(f.skin(s, std::cos(a), std::sin(a)), {0.006f, 0.005f, 0.011f}, rgb(0xf8ecc8), 0);
        }
        break;
    }
    case FishKind::Catfish: {
        const vec3 ginger = rgb(0xdc7e2c), cream = rgb(0xfff0dc), pink = rgb(0xf08a8a);
        f.body({.height = 0.150f, .width = 0.115f, .peak = 0.27f, .blunt = 0.55f, .root = 0.030f}, [&](float s, float up, float x) {
            if (up < -0.35f || (s < 0.10f && up < 0.1f)) return cream;
            return up > 0.0f && glm::fract(s * 8.0f + 0.1f * std::abs(x)) < 0.36f && s > 0.16f ? ginger * 0.45f : ginger;
        }, 46, 20);
        for (const float x : {-1.0f, 1.0f}) {
            const vec3 ear{x * 0.066f, 0.120f, 0.315f};
            f.cone(ear, ear + vec3(x * 0.028f, 0.105f, 0.0f), 0.044f, ginger, 6);
            f.cone(ear + vec3(0, 0.004f, 0.014f), ear + vec3(x * 0.024f, 0.078f, 0.016f), 0.028f, pink, 5);
            for (int i = 0; i < 3; ++i) f.tube({{x * 0.045f, -0.020f - 0.014f * static_cast<float>(i), 0.475f}, {x * 0.13f, -0.005f - 0.030f * static_cast<float>(i), 0.470f}, {x * 0.205f, -0.020f - 0.045f * static_cast<float>(i), 0.440f}}, 0.0035f, vec3(0.9f), 4, 0.0012f);
            f.ball({x * 0.026f, -0.034f, 0.478f}, {0.034f, 0.027f, 0.026f}, cream);
        }
        f.ball({0, -0.004f, 0.499f}, {0.018f, 0.013f, 0.012f}, pink), f.eyes(0.13f, 0.36f, 0.034f, rgb(0x2c6a20));
        f.tail(0.11f, 0.25f, ginger * 0.8f), f.crest(0.36f, 0.54f, 0.08f, 0.3f, ginger * 0.8f), f.crest(0.58f, 0.92f, 0.04f, 0.5f, ginger * 0.8f, true), f.sideFins(0.36f, -0.35f, 0.14f, cream * 0.9f);
        break;
    }
    case FishKind::Count: break;
    }
}

} // namespace

void meshFishKind(MeshBuilder& b, FishKind kind, Doneness done) {
    const uint32_t first = b.vertexCount();
    Fish f(b, done);
    draw(f, kind);
    b.setSway(first, [](vec3 p) { return std::clamp((0.26f - p.z) / 0.76f, 0.0f, 1.0f); });
}

} // namespace ocean
