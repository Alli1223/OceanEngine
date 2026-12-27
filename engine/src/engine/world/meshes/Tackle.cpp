#include "engine/fishing/Tackle.hpp"
#include "engine/world/meshes/MeshBuilder.hpp"
#include "engine/world/meshes/Meshes.hpp"

// Rods, bobbers and the line. A rod lies along +Z: the hand holds it at the origin, the butt is behind,
// the tip at z = RodType::length; the reel hangs below. A bobber floats with its origin at the waterline.
namespace ocean {

namespace {
constexpr MeshMaterial kRod = MeshMaterial::Bending, kStd = MeshMaterial::Standard;
constexpr float kButt = -0.30f;
const vec3 kBrass{0.60f, 0.36f, 0.09f}, kIron{0.16f, 0.17f, 0.19f}, kGold{0.86f, 0.54f, 0.10f}, kIvory{0.78f, 0.72f, 0.58f}, kTwine{0.50f, 0.38f, 0.20f};

struct RodSmith {
    MeshBuilder& b;
    float length;

    vec3 on(float t) const { return {0.0f, 0.0f, glm::mix(kButt, length, t)}; } // t: butt to tip
    static float thick(float r, float tip, float t) { return glm::mix(r, tip, std::pow(t, 0.75f)); }
    void blank(float r, float tip, const std::function<vec3(float)>& color, const std::function<vec3(float)>& crook = nullptr, const std::function<float(float)>& swell = nullptr) {
        constexpr int kRings = 40;
        std::vector<vec3> line;
        std::vector<float> radius;
        for (int i = 0; i <= kRings; ++i) {
            const float t = static_cast<float>(i) / kRings;
            line.push_back(on(t) + (crook ? crook(t) : vec3(0.0f)));
            radius.push_back(thick(r, tip, t) * (swell ? swell(t) : 1.0f));
        }
        b.tube(line, radius, 8, [&](int i, int) { return color(static_cast<float>(i) / kRings); }, kRod);
        b.sphere(line.front(), vec3(1.05f * radius.front()), 1, [&](vec3) { return color(0.0f); }, kRod);
    }
    void sleeve(float z0, float z1, float r, vec3 color) { b.tube({{0, 0, z0}, {0, 0, z0 + 0.001f}, {0, 0, z1 - 0.001f}, {0, 0, z1}}, {0.6f * r, r, r, 0.6f * r}, 10, [&](int, int) { return color; }, kRod); }
    void winding(float z0, float z1, float r, vec3 one, vec3 two, int turns) {
        for (int i = 0; i < turns; ++i) sleeve(glm::mix(z0, z1, static_cast<float>(i) / static_cast<float>(turns)), glm::mix(z0, z1, static_cast<float>(i + 1) / static_cast<float>(turns)), r * (i % 2 ? 1.0f : 0.94f), i % 2 ? one : two);
    }
    void hoop(vec3 c, float r, float wire, vec3 color, bool across = false) {
        std::vector<vec3> line;
        for (int i = 0; i <= 10; ++i) {
            const float a = 0.2f * kPi * static_cast<float>(i);
            line.push_back(c + (across ? vec3(0.0f, r * std::cos(a), r * std::sin(a)) : vec3(r * std::cos(a), r * std::sin(a), 0.0f)));
        }
        b.tube(line, std::vector<float>(line.size(), wire), 5, [&](int, int) { return color; }, kRod);
    }
    void reel(float r, float half, vec3 frame, vec3 thread, vec3 knob, float z = 0.13f) {
        const vec3 c{0.0f, -0.028f - r, z};
        b.box({0, -0.020f, z}, {0.008f, 0.018f, 0.030f}, frame * 0.8f, kRod);
        b.tube({c - vec3(half, 0, 0), c + vec3(half, 0, 0)}, {0.72f * r, 0.72f * r}, 14, [&](int, int k) { return thread * (k % 2 ? 1.0f : 0.85f); }, kRod);
        for (const float x : {-1.0f, 1.0f}) b.tube({c + vec3(x * half - 0.004f, 0, 0), c + vec3(x * half - 0.003f, 0, 0), c + vec3(x * half + 0.004f, 0, 0), c + vec3(x * half + 0.005f, 0, 0)}, {0.0f, r, r, 0.0f}, 16, [&](int, int) { return frame; }, kRod);
        const vec3 crank = c + vec3(half + 0.012f, 0, 0);
        b.box(crank + vec3(0, 0.35f * r, 0.35f * r), {0.004f, 0.006f, 0.55f * r}, frame * 0.7f, kRod, {1, 0, 0}, {0, 0.707f, -0.707f});
        b.sphere(crank + vec3(0.014f, 0.72f * r, 0.72f * r), {0.016f, 0.010f, 0.010f}, 1, [&](vec3) { return knob; }, kRod);
    }
    void guides(int count, float r, vec3 color, float from = 0.42f) { // and the line through them, from the reel to the tip
        std::vector<vec3> line{{0, -0.045f, 0.15f}};
        for (int i = 0; i < count; ++i) {
            const float t = glm::mix(from, 1.0f, static_cast<float>(i) / static_cast<float>(std::max(count - 1, 1))), ring = r * (1.0f - 0.5f * t);
            const vec3 p = on(t) - vec3(0.0f, ring + 0.004f, i + 1 == count ? 0.006f : 0.0f);
            hoop(p, ring, 0.0018f, color);
            line.push_back(p);
        }
        b.tube(line, std::vector<float>(line.size(), 0.0012f), 4, [](int, int) { return vec3(0.7f, 0.68f, 0.6f); }, kRod);
    }
    void gem(vec3 c, float r, vec3 color) { b.sphere(c, vec3(r), 0, [&](vec3 d) { return color * (0.75f + 0.5f * std::abs(d.y)); }, kRod, nullptr, true); }
};
} // namespace

void meshRod(MeshBuilder& b, RodKind kind) {
    const uint32_t first = b.vertexCount();
    const float length = rodType(kind).length;
    RodSmith s{b, length};
    switch (kind) {
    case RodKind::Stick: {
        const auto crook = [](float t) { return 0.045f * vec3(std::sin(9.0f * t) * t * (1.0f - t) * 2.0f, std::sin(6.0f * t + 1.0f) * t * (1.0f - t) * 3.0f, 0.0f); };
        s.blank(0.017f, 0.005f, [](float t) { return vec3(0.20f, 0.12f, 0.06f) * (std::fmod(t * 23.0f, 1.0f) < 0.3f ? 0.75f : 1.05f); }, crook, [](float t) { return 1.0f + 0.13f * std::sin(41.0f * t); });
        for (const auto& [t, x, y] : {std::tuple(0.45f, 0.06f, 0.05f), std::tuple(0.68f, -0.05f, 0.05f)}) {
            const vec3 at = s.on(t) + crook(t), end = at + vec3(x, y, 0.09f);
            b.tube({at, end}, {0.006f, 0.003f}, 5, [](int, int) { return vec3(0.20f, 0.12f, 0.06f); }, kRod);
            if (t < 0.5f) b.sphere(end + vec3(0.012f, 0.008f, 0.02f), {0.022f, 0.003f, 0.032f}, 1, [](vec3) { return vec3(0.16f, 0.36f, 0.08f); }, kRod); // one leaf is still on
        }
        s.winding(0.10f, 0.20f, 0.021f, kTwine, kTwine * 0.8f, 7);
        b.tube({{0, -0.018f, 0.2f}, s.on(1.0f)}, {0.0014f, 0.0014f}, 4, [](int, int) { return kTwine; }, kRod);
        s.winding(length - 0.03f, length, 0.007f, kTwine, kTwine * 0.8f, 4);
        break;
    }
    case RodKind::Bamboo: {
        const vec3 cane{0.60f, 0.47f, 0.16f};
        const auto node = [](float t) { return std::abs(glm::fract(t * 9.0f) - 0.5f) > 0.44f; };
        s.blank(0.016f, 0.004f, [&](float t) { return node(t) ? cane * 0.55f : glm::mix(cane, vec3(0.42f, 0.47f, 0.14f), 0.5f * t); }, [](float t) { return vec3(0.0f, 0.05f * t * t, 0.0f); }, [&](float t) { return node(t) ? 1.28f : 1.0f; });
        s.winding(-0.12f, 0.06f, 0.021f, vec3(0.35f, 0.08f, 0.06f), vec3(0.28f, 0.06f, 0.05f), 10);
        s.winding(0.62f, 0.66f, 0.016f, kTwine, kTwine * 0.8f, 4), s.winding(1.30f, 1.34f, 0.013f, kTwine, kTwine * 0.8f, 4);
        b.tube({{0, -0.02f, 0.10f}, s.on(1.0f) + vec3(0, 0.045f, 0)}, {0.0014f, 0.0014f}, 4, [](int, int) { return kTwine; }, kRod);
        break;
    }
    case RodKind::Ash: {
        const vec3 ash{0.50f, 0.29f, 0.12f};
        s.blank(0.015f, 0.004f, [&](float t) { return ash * (0.92f + 0.16f * std::sin(37.0f * t)); });
        s.winding(-0.16f, 0.07f, 0.021f, vec3(0.62f, 0.44f, 0.24f), vec3(0.55f, 0.38f, 0.20f), 12); // cork
        s.sleeve(0.07f, 0.09f, 0.020f, kBrass), s.sleeve(0.80f, 0.86f, 0.012f, kBrass);
        s.reel(0.040f, 0.022f, vec3(0.28f, 0.14f, 0.06f), kTwine, kBrass);
        s.guides(5, 0.013f, kBrass);
        break;
    }
    case RodKind::Mop: {
        s.blank(0.014f, 0.007f, [](float) { return vec3(0.34f, 0.40f, 0.42f); });
        s.sleeve(-0.33f, -0.24f, 0.030f, vec3(0.55f, 0.10f, 0.08f));
        for (int i = 0; i < 26; ++i) { // nobody has taken the mop off
            const float a = 2.4f * static_cast<float>(i), r = 0.012f + 0.016f * std::sqrt(static_cast<float>(i) / 26.0f), out = 0.045f + 1.9f * r;
            b.tube({{r * std::cos(a), r * std::sin(a), -0.30f}, {out * std::cos(a), out * std::sin(a) - 0.01f, -0.38f}, {1.25f * out * std::cos(a), 1.25f * out * std::sin(a) - 0.05f, -0.50f - 0.02f * static_cast<float>(i % 3)}}, {0.010f, 0.012f, 0.008f}, 5, [&](int, int) { return vec3(0.74f, 0.70f, 0.60f) * (i % 2 ? 0.85f : 1.0f); }, kRod);
        }
        s.reel(0.034f, 0.018f, vec3(0.50f, 0.42f, 0.32f), vec3(0.70f, 0.20f, 0.25f), vec3(0.2f)); // a cotton reel
        s.guides(4, 0.014f, kIron);
        break;
    }
    case RodKind::Sea: {
        const vec3 dark{0.10f, 0.055f, 0.03f}, teal{0.05f, 0.26f, 0.28f};
        s.blank(0.019f, 0.005f, [&](float) { return dark; });
        s.winding(-0.20f, 0.08f, 0.024f, vec3(0.06f, 0.05f, 0.045f), vec3(0.13f, 0.10f, 0.07f), 18);
        for (const float z : {0.36f, 0.72f, 1.08f, 1.42f, 1.72f}) s.winding(z, z + 0.05f, 0.020f - 0.007f * z, teal, vec3(0.75f, 0.68f, 0.5f), 5);
        b.sphere({0, 0, kButt}, vec3(0.030f), 2, [](vec3) { return kBrass; }, kRod);
        s.reel(0.055f, 0.030f, kBrass, vec3(0.62f, 0.58f, 0.46f), dark);
        s.guides(6, 0.017f, kBrass);
        break;
    }
    case RodKind::Coral: {
        const vec3 coral{0.80f, 0.17f, 0.17f}, pale{0.88f, 0.52f, 0.44f};
        const auto crook = [](float t) { return vec3(0.018f * std::sin(11.0f * t) * (1.0f - t), 0.014f * std::sin(17.0f * t + 1.0f) * (1.0f - t), 0.0f); };
        s.blank(0.018f, 0.005f, [&](float t) { return glm::mix(coral, pale, 0.5f + 0.5f * std::sin(29.0f * t)); }, crook, [](float t) { return 1.0f + 0.16f * std::sin(67.0f * t); });
        for (int i = 0; i < 9; ++i) {
            const float t = 0.34f + 0.062f * static_cast<float>(i), a = 2.4f * static_cast<float>(i), reach = 0.10f * (1.15f - t);
            const vec3 at = s.on(t) + crook(t), way{std::cos(a), std::sin(a), 0.55f}, fork = at + way * reach;
            b.tube({at, fork}, {0.009f, 0.007f}, 5, [&](int, int) { return coral; }, kRod);
            for (const float k : {-1.0f, 1.0f}) {
                const vec3 end = fork + reach * 0.55f * (way + 0.7f * k * vec3(-std::sin(a), std::cos(a), 0.2f));
                b.tube({fork, end}, {0.006f, 0.005f}, 5, [&](int, int) { return pale; }, kRod);
                b.sphere(end, vec3(0.008f), 1, [](vec3) { return vec3(0.9f, 0.75f, 0.68f); }, kRod);
            }
        }
        s.winding(-0.14f, 0.07f, 0.023f, vec3(0.10f, 0.42f, 0.42f), vec3(0.08f, 0.34f, 0.36f), 12);
        b.sphere({0, 0, kButt - 0.01f}, vec3(0.028f), 2, [](vec3) { return vec3(0.88f, 0.86f, 0.84f); }, kRod); // a pearl
        s.reel(0.046f, 0.022f, vec3(0.86f, 0.70f, 0.62f), vec3(0.20f, 0.62f, 0.62f), vec3(0.88f, 0.86f, 0.84f));
        s.guides(5, 0.015f, vec3(0.88f, 0.80f, 0.72f), 0.5f);
        break;
    }
    case RodKind::Clockwork: {
        s.blank(0.016f, 0.004f, [](float t) { return glm::fract(t * 6.0f) < 0.16f ? kBrass : vec3(0.22f, 0.24f, 0.27f); }, nullptr, [](float t) { return glm::fract(t * 6.0f) < 0.16f ? 1.35f : 1.0f; });
        s.winding(-0.18f, 0.06f, 0.023f, vec3(0.22f, 0.10f, 0.05f), vec3(0.18f, 0.08f, 0.04f), 9);
        const auto gear = [&](vec3 c, float r, int teeth, vec3 color) {
            b.tube({c - vec3(0.006f, 0, 0), c - vec3(0.005f, 0, 0), c + vec3(0.005f, 0, 0), c + vec3(0.006f, 0, 0)}, {0.0f, r, r, 0.0f}, 16, [&](int, int) { return color; }, kRod);
            for (int i = 0; i < teeth; ++i) {
                const float a = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(teeth);
                const vec3 out{0.0f, std::cos(a), std::sin(a)};
                b.box(c + out * (r + 0.004f), {0.005f, 0.006f, 0.0055f}, color, kRod, {1, 0, 0}, out);
            }
        };
        gear({0.030f, -0.075f, 0.13f}, 0.050f, 14, kBrass), gear({0.032f, -0.030f, 0.205f}, 0.030f, 9, vec3(0.55f, 0.25f, 0.12f)), gear({0.036f, -0.020f, 0.145f}, 0.018f, 8, kIron * 1.8f);
        b.box({0, -0.055f, 0.15f}, {0.024f, 0.045f, 0.075f}, vec3(0.30f, 0.14f, 0.06f), kRod);
        b.tube({{-0.024f, -0.06f, 0.15f}, {-0.060f, -0.06f, 0.15f}}, {0.005f, 0.005f}, 6, [](int, int) { return kBrass; }, kRod); // the key
        for (const float y : {-1.0f, 1.0f}) s.hoop({-0.066f, -0.06f + y * 0.020f, 0.15f}, 0.018f, 0.005f, kBrass, true);
        s.guides(6, 0.015f, kBrass);
        break;
    }
    case RodKind::Whalebone: {
        s.blank(0.026f, 0.007f, [](float t) { return glm::fract(t * 13.0f) < 0.12f ? vec3(0.14f, 0.10f, 0.08f) : kIvory * (0.95f + 0.05f * std::sin(51.0f * t)); }, [](float t) { return vec3(0.0f, 0.06f * std::sin(kPi * t) * t, 0.0f); });
        s.winding(-0.20f, 0.08f, 0.032f, vec3(0.20f, 0.07f, 0.04f), vec3(0.16f, 0.055f, 0.03f), 11);
        for (const float y : {-1.0f, 1.0f}) b.tube({{0, 0, kButt}, {0, y * 0.045f, kButt - 0.03f}, {0, y * 0.085f, kButt - 0.09f}}, {0.022f, 0.022f, 0.006f}, 7, [](int, int) { return kIvory; }, kRod); // ends in a fluke
        s.reel(0.070f, 0.036f, kIron, vec3(0.55f, 0.50f, 0.38f), kIvory);
        s.guides(5, 0.021f, kIron);
        break;
    }
    case RodKind::Admiral: {
        const vec3 red{0.42f, 0.025f, 0.045f}, navy{0.03f, 0.06f, 0.20f};
        s.blank(0.018f, 0.005f, [&](float t) { return glm::fract(t * 14.0f) < 0.45f ? navy : kGold; });
        s.winding(-0.18f, 0.07f, 0.025f, red, red * 0.8f, 10);
        for (const float z : {-0.20f, 0.08f, 0.24f, 0.62f, 1.05f, 1.50f}) s.sleeve(z, z + 0.030f, 0.027f - 0.009f * std::max(z, 0.0f), kGold);
        b.sphere({0, 0, kButt - 0.005f}, vec3(0.034f), 2, [](vec3) { return kGold; }, kRod);
        for (int i = 0; i < 6; ++i) { // a crown
            const float a = kPi / 3.0f * static_cast<float>(i);
            b.cone({0.024f * std::cos(a), 0.024f * std::sin(a), kButt - 0.018f}, {0.044f * std::cos(a), 0.044f * std::sin(a), kButt - 0.070f}, 0.011f, 5, kGold, kRod);
        }
        s.gem({0, 0, kButt - 0.045f}, 0.018f, vec3(0.75f, 0.03f, 0.08f));
        for (int i = 0; i < 4; ++i) s.gem({0, 0.024f - 0.006f * static_cast<float>(i) * 0.5f, 0.255f + 0.40f * static_cast<float>(i)}, 0.012f, i % 2 ? vec3(0.05f, 0.35f, 0.75f) : vec3(0.05f, 0.60f, 0.25f));
        s.reel(0.058f, 0.028f, kGold, vec3(0.80f, 0.76f, 0.66f), red);
        s.guides(7, 0.017f, kGold);
        b.tube({{0, -0.02f, -0.19f}, {0.01f, -0.11f, -0.20f}, {0.0f, -0.15f, -0.20f}}, {0.004f, 0.004f, 0.014f}, 6, [&](int, int) { return kGold; }, kRod); // a tassel
        break;
    }
    case RodKind::Count: break;
    }
    b.setSway(first, [&](vec3 p) { return std::clamp(p.z / length, 0.0f, 1.0f); });
}

void meshFishingLine(MeshBuilder& b) {
    b.tube({{0, 0, 0}, {0, 0, 1}}, {1.0f, 1.0f}, 5, [](int, int) { return vec3(0.74f, 0.72f, 0.64f); }, MeshMaterial::Strand, false);
}

void meshBobber(MeshBuilder& b, BobberKind kind) {
    const uint32_t first = b.vertexCount();
    const auto turned = [&](const std::vector<std::pair<float, float>>& profile, const std::function<vec3(int, int)>& color, int around = 14) { // radius, height
        std::vector<vec3> spine;
        std::vector<float> radius;
        for (const auto& [r, y] : profile) spine.emplace_back(0.0f, y, 0.0f), radius.push_back(r);
        b.tube(spine, radius, around, color, kStd);
    };
    const auto ball = [&](vec3 c, vec3 r, vec3 color, int detail = 2) { b.sphere(c, r, detail, [&](vec3) { return color; }, kStd); };
    const auto stem = [&](float from, float to, float r, vec3 color) { turned({{0.0f, from}, {r, from + 0.001f}, {r, to}}, [&](int, int) { return color; }, 6); };
    switch (kind) {
    case BobberKind::Cork:
        turned({{0.0f, -0.045f}, {0.026f, -0.044f}, {0.034f, 0.045f}, {0.0f, 0.046f}}, [](int, int k) { return vec3(0.48f, 0.30f, 0.14f) * (k % 3 ? 1.0f : 0.8f); });
        stem(-0.07f, 0.075f, 0.004f, vec3(0.25f, 0.13f, 0.06f));
        break;
    case BobberKind::Red:
        b.sphere({0, 0.005f, 0}, vec3(0.045f), 3, [](vec3 d) { return std::abs(d.y) < 0.10f ? vec3(0.04f) : d.y > 0.0f ? vec3(0.66f, 0.04f, 0.03f) : vec3(0.86f); }, kStd);
        stem(-0.09f, 0.095f, 0.005f, vec3(0.8f)), ball({0, 0.098f, 0}, vec3(0.010f), {0.66f, 0.04f, 0.03f}, 1);
        break;
    case BobberKind::Quill:
        turned({{0.002f, -0.10f}, {0.010f, -0.05f}, {0.011f, 0.03f}, {0.007f, 0.11f}, {0.002f, 0.17f}}, [](int i, int) { return i < 2 ? vec3(0.75f, 0.68f, 0.50f) : i == 2 ? vec3(0.82f) : i == 3 ? vec3(0.80f, 0.20f, 0.05f) : vec3(0.05f); }, 8);
        for (int i = 0; i < 6; ++i)
            for (const float x : {-1.0f, 1.0f}) { const float y = 0.045f + 0.017f * static_cast<float>(i); b.flatTri({0, y, 0}, {0, y + 0.018f, 0}, {x * (0.030f - 0.003f * static_cast<float>(i)), y + 0.034f, 0}, vec3(i % 2 ? 0.80f : 0.68f), kStd); }
        break;
    case BobberKind::Glass:
        b.sphere({0, 0.012f, 0}, vec3(0.052f), 3, [](vec3 d) { return glm::mix(vec3(0.05f, 0.30f, 0.24f), vec3(0.45f, 0.78f, 0.66f), glm::smoothstep(0.2f, 0.95f, glm::dot(d, glm::normalize(vec3(0.4f, 0.8f, 0.4f))))); }, kStd);
        for (int k = 0; k < 3; ++k) { // in a net of string
            std::vector<vec3> line;
            for (int i = 0; i <= 14; ++i) { const float a = 0.4488f * static_cast<float>(i), h = kPi / 3.0f * static_cast<float>(k); line.push_back({0.054f * std::cos(a) * std::cos(h), 0.012f + 0.054f * std::sin(a), 0.054f * std::cos(a) * std::sin(h)}); }
            b.tube(line, std::vector<float>(line.size(), 0.0035f), 4, [](int, int) { return kTwine; }, kStd);
        }
        ball({0, 0.072f, 0}, vec3(0.010f), kTwine, 1);
        break;
    case BobberKind::Lantern:
        ball({0, -0.020f, 0}, {0.048f, 0.024f, 0.048f}, {0.30f, 0.15f, 0.06f});
        b.sphere({0, 0.035f, 0}, {0.028f, 0.034f, 0.028f}, 2, [](vec3) { return vec3(1.0f, 0.72f, 0.30f); }, MeshMaterial::Lamp);
        for (int i = 0; i < 4; ++i) { const float a = 0.5f * kPi * static_cast<float>(i); b.tube({aroundY(a, 0.034f, 0.0f), aroundY(a, 0.034f, 0.070f)}, {0.0035f, 0.0035f}, 4, [](int, int) { return kIron; }, kStd); }
        b.cone({0, 0.068f, 0}, {0, 0.105f, 0}, 0.043f, 8, kIron, kStd, true);
        break;
    case BobberKind::Duck: {
        const vec3 yellow{0.90f, 0.60f, 0.03f};
        ball({0, 0.012f, -0.006f}, {0.044f, 0.034f, 0.058f}, yellow), ball({0, 0.070f, 0.030f}, vec3(0.031f), yellow), ball({0, 0.062f, 0.062f}, {0.017f, 0.006f, 0.016f}, {0.85f, 0.24f, 0.03f});
        b.cone({0, 0.026f, -0.050f}, {0, 0.058f, -0.082f}, 0.020f, 7, yellow, kStd);
        for (const float x : {-1.0f, 1.0f}) ball({x * 0.019f, 0.078f, 0.053f}, vec3(0.0055f), vec3(0.01f), 1), ball({x * 0.043f, 0.022f, -0.012f}, {0.010f, 0.020f, 0.032f}, yellow * 0.88f);
        break;
    }
    case BobberKind::Boat: {
        b.sphere({0, 0.012f, 0}, {0.034f, 0.040f, 0.075f}, 3, [](vec3 d) { return d.y > -0.35f ? vec3(0.55f, 0.07f, 0.05f) : vec3(0.75f); }, kStd, [](vec3 d) { return d.y > 0.0f ? 1.0f / (1.0f + 2.6f * d.y) : 1.0f; });
        b.tube({{0, 0.02f, 0.008f}, {0, 0.135f, 0.008f}}, {0.004f, 0.003f}, 5, [](int, int) { return vec3(0.3f, 0.16f, 0.07f); }, kStd);
        for (int i = 0; i < 4; ++i) { // a sail full of wind
            const auto at = [](int k, float x) { const float t = static_cast<float>(k) / 4.0f; return vec3(x * (0.046f - 0.010f * t), 0.048f + 0.075f * t, 0.012f + 0.022f * std::sin(kPi * t)); };
            b.flatQuad(at(i, -1), at(i, 1), at(i + 1, 1), at(i + 1, -1), vec3(0.84f, 0.80f, 0.70f) * (i % 2 ? 0.92f : 1.0f), kStd);
        }
        b.flatTri({0, 0.135f, 0.008f}, {0, 0.155f, 0.008f}, {0, 0.145f, 0.045f}, {0.05f, 0.26f, 0.28f}, kStd);
        break;
    }
    case BobberKind::Skull: {
        const vec3 bone{0.78f, 0.74f, 0.62f};
        ball({0, 0.026f, 0}, {0.044f, 0.043f, 0.049f}, bone), b.box({0, -0.010f, 0.020f}, {0.025f, 0.018f, 0.022f}, bone * 0.95f, kStd);
        for (const float x : {-1.0f, 1.0f}) ball({x * 0.017f, 0.024f, 0.041f}, {0.012f, 0.014f, 0.010f}, vec3(0.02f));
        b.flatTri({0, 0.012f, 0.052f}, {-0.006f, 0.000f, 0.050f}, {0.006f, 0.000f, 0.050f}, vec3(0.02f), kStd);
        for (int i = -2; i <= 2; ++i) b.box({0.009f * static_cast<float>(i), -0.014f, 0.0425f}, {0.0012f, 0.010f, 0.001f}, vec3(0.05f), kStd);
        b.tube({{0, 0.066f, 0}, {0, 0.090f, 0}}, {0.005f, 0.005f}, 5, [](int, int) { return kIron; }, kStd);
        break;
    }
    case BobberKind::Count: break;
    }
    b.setSway(first, 0.0f);
}

} // namespace ocean
