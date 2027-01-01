#include "engine/world/meshes/Loft.hpp"
#include "engine/world/meshes/Meshes.hpp"

// Cats and dogs, as in petTypes(): standing, sitting, lying down, and their tails, which are never still.
namespace ocean {

namespace {
constexpr MeshMaterial kStd = MeshMaterial::Standard;
const vec3 kWhite{0.78f, 0.75f, 0.69f}, kNose{0.50f, 0.20f, 0.18f}, kBlack{0.020f, 0.019f, 0.021f};

enum class Coat { Tabby, Tuxedo, Plain, Golden, Spotted, Tan };
struct Fur {
    Coat coat;
    vec3 base, dark, eye;
    bool collar = false;
    vec3 band{0.40f, 0.05f, 0.04f};
};
const std::array<Fur, 6> kFurs{{
    {Coat::Tabby, {0.66f, 0.29f, 0.075f}, {0.40f, 0.125f, 0.025f}, {0.40f, 0.52f, 0.10f}},
    {Coat::Tuxedo, {0.030f, 0.028f, 0.032f}, {0.030f, 0.028f, 0.032f}, {0.62f, 0.52f, 0.06f}},
    {Coat::Plain, {0.215f, 0.225f, 0.250f}, {0.150f, 0.158f, 0.180f}, {0.62f, 0.36f, 0.04f}},
    {Coat::Golden, {0.64f, 0.385f, 0.140f}, {0.50f, 0.265f, 0.080f}, kBlack, true, {0.06f, 0.20f, 0.34f}},
    {Coat::Spotted, {0.76f, 0.72f, 0.64f}, {0.24f, 0.115f, 0.050f}, kBlack, true},
    {Coat::Tan, {0.035f, 0.032f, 0.033f}, {0.40f, 0.175f, 0.050f}, kBlack, true, {0.60f, 0.40f, 0.08f}},
}};

enum class Part { Body, Leg, Head, Tail };
// p: in the space of the animal; low: 0 at the paws, 1 at the back
vec3 furAt(const Fur& f, Part part, vec3 p, float low) {
    switch (f.coat) {
    case Coat::Tabby: {
        if (part == Part::Leg && low < 0.22f) return kWhite;
        if (part == Part::Body && p.z > 0.09f && low < 0.62f) return kWhite;
        const float stripe = std::sin(p.z * 62.0f + 3.0f * std::sin(9.0f * p.y));
        return part == Part::Head ? (p.y > 0.0f && std::abs(std::sin(p.x * 95.0f)) > 0.80f && p.z < 0.045f ? f.dark : f.base) : glm::mix(f.base, f.dark, glm::smoothstep(0.35f, 0.65f, stripe) * glm::smoothstep(0.35f, 0.6f, low));
    }
    case Coat::Tuxedo:
        if (part == Part::Leg && low < 0.30f) return kWhite;
        return part == Part::Body && p.z > 0.06f && low < 0.70f ? kWhite : f.base;
    case Coat::Plain: return glm::mix(f.dark, f.base, glm::smoothstep(0.1f, 0.9f, low));
    case Coat::Golden: return part == Part::Leg || low < 0.4f ? f.base * 1.18f : glm::mix(f.base, f.dark, 0.5f + 0.5f * std::sin(11.0f * p.z));
    case Coat::Spotted: return part != Part::Leg && patches(p, 0.17f, 7.7f) > 0.35f ? f.dark : f.base;
    case Coat::Tan: return (part == Part::Leg && low < 0.55f) || (part == Part::Body && p.z > 0.14f && low < 0.50f) ? f.dark : f.base;
    }
    return f.base;
}

// `at`: the middle of its skull
void catHead(MeshBuilder& b, const Fur& f, vec3 at, float down) {
    const uint32_t first = b.vertexCount();
    const auto fur = [&](vec3 p, float) { return furAt(f, Part::Head, p, 0.5f); };
    const bool masked = f.coat == Coat::Tuxedo || f.coat == Coat::Tabby;
    loft(b, {{{0, 0.002f, -0.066f}, 0.012f}, {{0, 0.004f, -0.052f}, 0.052f, 0.92f}, {{0, 0.003f, -0.010f}, 0.077f, 0.88f}, {{0, 0.0f, 0.028f}, 0.069f, 0.86f}, {{0, -0.010f, 0.055f}, 0.042f, 0.80f}, {{0, -0.013f, 0.066f}, 0.012f}}, 22, 18, fur);
    for (const float s : {-1.0f, 1.0f}) {
        b.sphere({s * 0.017f, -0.023f, 0.058f}, {0.022f, 0.016f, 0.018f}, 2, [&](vec3) { return masked ? kWhite : f.base * 1.35f; }, kStd); // where the whiskers are
        const vec3 eye{s * 0.034f, 0.012f, 0.050f}; // almonds, a little aslant
        b.sphere(eye, {0.0165f, 0.0125f, 0.0090f}, 2, [&](vec3) { return f.eye; }, kStd);
        b.sphere(eye + vec3(0, 0, 0.0062f), {0.0050f, 0.0110f, 0.0050f}, 2, [](vec3) { return kBlack; }, kStd);
        b.sphere(eye + vec3(s * 0.004f, 0.0055f, 0.0090f), vec3(0.0028f), 1, [](vec3) { return vec3(0.9f); }, kStd);
        b.box(eye + vec3(0, 0.0125f, 0.002f), {0.018f, 0.0030f, 0.0085f}, f.base * 0.55f, kStd, {1.0f, s * 0.28f, 0});
        // Ears: three-sided, pink inside
        const vec3 a{s * 0.066f, 0.030f, -0.012f}, c{s * 0.018f, 0.062f, -0.006f}, back{s * 0.044f, 0.040f, -0.036f}, tip{s * 0.062f, 0.128f, -0.016f};
        const vec3 outer = f.base * 0.92f, inner = kNose * 1.1f;
        const auto both = [&](vec3 p, vec3 q, vec3 r, vec3 color) { b.flatTri(p, q, r, color, kStd), b.flatTri(p, r, q, color, kStd); };
        both(a, c, tip, outer), both(a, back, tip, outer), both(c, back, tip, outer);
        const vec3 m = (a + c + tip) / 3.0f, out{0, 0, 0.0022f};
        both(glm::mix(a, m, 0.26f) + out, glm::mix(c, m, 0.26f) + out, glm::mix(tip, m, 0.22f) + out, inner);
        for (int i = 0; i < 3; ++i) {
            const vec3 root{s * 0.030f, -0.020f - 0.005f * static_cast<float>(i), 0.066f};
            b.tube({root, root + vec3(s * 0.070f, 0.010f - 0.012f * static_cast<float>(i), 0.004f)}, {0.0010f, 0.0005f}, 3, [](int, int) { return vec3(0.75f); }, kStd, false, true);
        }
    }
    b.cone({0, -0.008f, 0.066f}, {0, -0.017f, 0.077f}, 0.0095f, 5, kNose, kStd);
    const float c = std::cos(down), s = std::sin(down);
    b.transform(first, [=](vec3 v) { return vec3(v.x, c * v.y - s * v.z, s * v.y + c * v.z); }, at);
}
void dogHead(MeshBuilder& b, const Fur& f, vec3 at, float down) {
    const uint32_t first = b.vertexCount();
    const vec3 muzzle = f.coat == Coat::Tan ? f.dark : f.coat == Coat::Golden ? f.base * 1.22f : f.base;
    loft(b, {{{0, 0.010f, -0.088f}, 0.02f}, {{0, 0.012f, -0.066f}, 0.066f, 1.0f}, {{0, 0.010f, -0.010f}, 0.084f, 0.98f}, {{0, 0.0f, 0.040f}, 0.070f, 0.95f}, {{0, -0.020f, 0.078f}, 0.045f, 0.98f}, {{0, -0.026f, 0.130f}, 0.041f, 0.88f}, {{0, -0.027f, 0.158f}, 0.034f, 0.85f}, {{0, -0.026f, 0.168f}, 0.012f}}, 28, 18,
         [&](vec3 p, float u) {
             if (u > 0.60f) return muzzle;
             if (f.coat == Coat::Spotted) return p.x > 0.012f ? f.dark : f.base;
             if (f.coat == Coat::Tan) return p.y < -0.02f ? f.dark : f.base;
             return f.base;
         });
    for (const float s : {-1.0f, 1.0f}) {
        const vec3 eye{s * 0.045f, 0.031f, 0.064f};
        b.sphere(eye, {0.0125f, 0.0140f, 0.0100f}, 2, [](vec3) { return kBlack; }, kStd);
        b.sphere(eye + vec3(s * 0.003f, 0.0055f, 0.0080f), vec3(0.0036f), 1, [](vec3) { return vec3(0.9f); }, kStd);
        const vec3 brow = f.coat == Coat::Tan ? f.dark : f.coat == Coat::Spotted && s > 0 ? f.dark * 0.7f : f.base * 0.72f;
        b.sphere(eye + vec3(-s * 0.003f, 0.0185f, -0.002f), {0.0125f, 0.0050f, 0.0090f}, 1, [=](vec3) { return brow; }, kStd);
        // Ears hang down; the spotted one can't decide
        const bool up = f.coat == Coat::Spotted && s < 0.0f;
        const vec3 color = f.coat == Coat::Spotted || f.coat == Coat::Golden ? f.dark : f.base;
        const vec3 root{s * 0.060f, 0.062f, -0.022f};
        if (up) loft(b, {{root, 0.026f, 0.45f}, {root + vec3(s * 0.020f, 0.050f, 0.004f), 0.030f, 0.35f}, {root + vec3(s * 0.034f, 0.085f, 0.020f), 0.022f, 0.35f}, {root + vec3(s * 0.040f, 0.080f, 0.046f), 0.005f, 0.4f}}, 10, 10, [=](vec3, float) { return color; });
        else loft(b, {{root - vec3(s * 0.012f, 0, 0), 0.018f, 0.5f}, {root + vec3(s * 0.022f, -0.004f, 0.006f), 0.032f, 0.30f}, {root + vec3(s * 0.036f, -0.055f, 0.014f), 0.036f, 0.26f}, {root + vec3(s * 0.034f, -0.102f, 0.020f), 0.022f, 0.28f}, {root + vec3(s * 0.032f, -0.115f, 0.022f), 0.004f, 0.4f}}, 14, 10, [=](vec3, float) { return color; });
    }
    b.sphere({0, -0.006f, 0.166f}, {0.0165f, 0.0125f, 0.0120f}, 2, [](vec3) { return kBlack; }, kStd);
    if (f.coat != Coat::Tan) // the tongue, out at the side
        loft(b, {{{0.008f, -0.050f, 0.130f}, 0.013f, 0.3f}, {{0.013f, -0.066f, 0.146f}, 0.015f, 0.25f}, {{0.015f, -0.088f, 0.146f}, 0.012f, 0.25f}, {{0.015f, -0.094f, 0.145f}, 0.003f, 0.4f}}, 8, 8, [](vec3, float) { return vec3(0.66f, 0.17f, 0.17f); });
    const float c = std::cos(down), s = std::sin(down);
    b.transform(first, [=](vec3 v) { return vec3(v.x, c * v.y - s * v.z, s * v.y + c * v.z); }, at);
}

void limb(MeshBuilder& b, const Fur& f, std::vector<Rib> ribs, float tall, bool walks, float side = 0.0f) {
    const uint32_t first = b.vertexCount();
    const float hip = ribs.front().at.y;
    loft(b, ribs, 12, 9, [&](vec3 p, float) { return furAt(f, Part::Leg, p, p.y / tall); }, walks ? MeshMaterial::Leg : kStd);
    if (walks) b.setSway(first, [=](vec3 p) { return side * std::max(hip - p.y, 0.0f); });
}
void collar(MeshBuilder& b, const Fur& f, vec3 at, vec3 along, float r) {
    if (!f.collar) return;
    const vec3 t = glm::normalize(along), side{1, 0, 0}, up = glm::cross(t, side);
    std::vector<vec3> ring;
    for (int i = 0; i <= 18; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 18.0f;
        ring.push_back(at + r * (std::cos(a) * side + std::sin(a) * up));
    }
    b.tube(ring, std::vector<float>(ring.size(), 0.011f), 6, [&](int, int) { return f.band; }, kStd, false, true);
    b.sphere(at + r * glm::normalize(vec3(0, -0.6f, 1.0f) - t * glm::dot(vec3(0, -0.6f, 1.0f), t)) + vec3(0, -0.012f, 0.012f), {0.014f, 0.016f, 0.006f}, 2, [](vec3) { return vec3(0.70f, 0.46f, 0.10f); }, MeshMaterial::Metal);
}

void cat(MeshBuilder& b, const Fur& f, int pose) {
    const auto body = [&](float bottom, float top) { return [&f, bottom, top](vec3 p, float) { return furAt(f, Part::Body, p, (p.y - bottom) / (top - bottom)); }; };
    if (pose == 0) {
        loft(b, {{{0, 0.200f, -0.180f}, 0.018f}, {{0, 0.195f, -0.155f}, 0.052f, 1.05f}, {{0, 0.182f, -0.085f}, 0.066f, 1.08f}, {{0, 0.180f, 0.0f}, 0.064f, 1.05f}, {{0, 0.190f, 0.085f}, 0.060f, 1.12f}, {{0, 0.222f, 0.140f}, 0.046f, 1.05f}, {{0, 0.258f, 0.170f}, 0.036f}}, 26, 16, body(0.11f, 0.26f));
        for (const float s : {-1.0f, 1.0f}) {
            limb(b, f, {{{s * 0.034f, 0.185f, 0.090f}, 0.030f}, {{s * 0.036f, 0.100f, 0.092f}, 0.018f}, {{s * 0.036f, 0.030f, 0.090f}, 0.015f}, {{s * 0.036f, 0.012f, 0.100f}, 0.020f, 0.62f}, {{s * 0.036f, 0.006f, 0.116f}, 0.008f, 0.6f}}, 0.18f, true, s);
            limb(b, f, {{{s * 0.040f, 0.185f, -0.120f}, 0.040f}, {{s * 0.044f, 0.110f, -0.110f}, 0.026f}, {{s * 0.042f, 0.055f, -0.150f}, 0.015f}, {{s * 0.040f, 0.012f, -0.130f}, 0.020f, 0.62f}, {{s * 0.040f, 0.006f, -0.108f}, 0.008f, 0.6f}}, 0.18f, true, -s);
        }
        catHead(b, f, {0, 0.305f, 0.200f}, 0.05f);
    } else if (pose == 1) {
        loft(b, {{{0, 0.050f, -0.150f}, 0.03f}, {{0, 0.066f, -0.115f}, 0.074f, 0.9f}, {{0, 0.095f, -0.065f}, 0.086f, 1.0f}, {{0, 0.165f, -0.010f}, 0.073f, 0.95f}, {{0, 0.235f, 0.030f}, 0.055f, 0.95f}, {{0, 0.290f, 0.048f}, 0.040f}, {{0, 0.315f, 0.054f}, 0.025f}}, 26, 16, body(0.0f, 0.40f));
        for (const float s : {-1.0f, 1.0f}) {
            limb(b, f, {{{s * 0.030f, 0.190f, 0.040f}, 0.030f}, {{s * 0.031f, 0.100f, 0.062f}, 0.019f}, {{s * 0.030f, 0.030f, 0.068f}, 0.016f}, {{s * 0.030f, 0.012f, 0.080f}, 0.021f, 0.62f}, {{s * 0.030f, 0.006f, 0.098f}, 0.008f, 0.6f}}, 0.20f, false);
            loft(b, {{{s * 0.058f, 0.072f, -0.105f}, 0.02f}, {{s * 0.066f, 0.076f, -0.070f}, 0.040f, 1.5f}, {{s * 0.068f, 0.050f, -0.010f}, 0.030f, 1.4f}, {{s * 0.062f, 0.018f, 0.028f}, 0.021f, 0.8f}, {{s * 0.060f, 0.010f, 0.052f}, 0.008f, 0.7f}}, 16, 10, [&](vec3 p, float u) { return furAt(f, Part::Leg, p, u > 0.75f ? 0.1f : 0.9f); });
        }
        catHead(b, f, {0, 0.355f, 0.075f}, 0.12f);
    } else if (pose == 2) { // curled up, the tail round its nose
        std::vector<Rib> ribs, tail;
        for (int i = 0; i <= 8; ++i) {
            const float u = static_cast<float>(i) / 8.0f, a = glm::mix(-2.3f, 1.55f, u);
            ribs.push_back({vec3(0.098f * std::sin(a), 0.060f, -0.098f * std::cos(a)), i == 0 ? 0.03f : i == 8 ? 0.035f : 0.062f + 0.014f * std::sin(kPi * u), 0.92f});
        }
        loft(b, ribs, 34, 14, [&](vec3 p, float u) { return furAt(f, Part::Body, {p.x, p.y, 0.35f * u - 0.27f}, p.y / 0.12f + 0.25f); });
        for (int i = 0; i <= 7; ++i) {
            const float u = static_cast<float>(i) / 7.0f, a = glm::mix(3.9f, 1.75f, u);
            tail.push_back({vec3(0.158f * std::sin(a), 0.026f, -0.158f * std::cos(a)), 0.024f - 0.010f * u});
        }
        loft(b, tail, 24, 9, [&](vec3 p, float u) { return f.coat == Coat::Tabby && std::sin(u * 34.0f) > 0.2f ? f.dark : f.coat == Coat::Tuxedo && u > 0.86f ? kWhite : furAt(f, Part::Tail, p, 0.8f); });
        const uint32_t first = b.vertexCount();
        catHead(b, f, {0, 0, 0}, 0.42f);
        b.place(first, {0.085f, 0.078f, 0.085f}, -0.9f);
    } else // the tail, straight back and up from where it begins
        loft(b, {{{0, 0, 0.010f}, 0.012f}, {{0, 0.004f, -0.020f}, 0.017f}, {{0, 0.045f, -0.085f}, 0.0165f}, {{0, 0.125f, -0.110f}, 0.0155f}, {{0, 0.200f, -0.095f}, 0.0140f}, {{0, 0.235f, -0.070f}, 0.0050f}}, 22, 9,
             [&](vec3 p, float u) { return f.coat == Coat::Tabby && std::sin(u * 38.0f) > 0.2f ? f.dark : f.coat == Coat::Tuxedo && u > 0.86f ? kWhite : furAt(f, Part::Tail, p, 0.8f); });
}

void dog(MeshBuilder& b, const Fur& f, int pose) {
    const auto body = [&](float bottom, float top) { return [&f, bottom, top](vec3 p, float) { return furAt(f, Part::Body, p, (p.y - bottom) / (top - bottom)); }; };
    if (pose == 0) {
        loft(b, {{{0, 0.350f, -0.285f}, 0.03f}, {{0, 0.345f, -0.250f}, 0.082f, 1.05f}, {{0, 0.330f, -0.130f}, 0.092f, 1.05f}, {{0, 0.315f, 0.020f}, 0.105f, 1.12f}, {{0, 0.325f, 0.140f}, 0.100f, 1.20f}, {{0, 0.375f, 0.215f}, 0.074f, 1.05f}, {{0, 0.440f, 0.250f}, 0.058f}, {{0, 0.470f, 0.262f}, 0.04f}}, 30, 18, body(0.20f, 0.45f));
        for (const float s : {-1.0f, 1.0f}) {
            limb(b, f, {{{s * 0.058f, 0.320f, 0.145f}, 0.048f}, {{s * 0.062f, 0.180f, 0.150f}, 0.028f}, {{s * 0.060f, 0.050f, 0.148f}, 0.023f}, {{s * 0.060f, 0.018f, 0.165f}, 0.031f, 0.62f}, {{s * 0.060f, 0.010f, 0.190f}, 0.012f, 0.6f}}, 0.32f, true, s);
            limb(b, f, {{{s * 0.062f, 0.325f, -0.200f}, 0.064f}, {{s * 0.068f, 0.200f, -0.185f}, 0.040f}, {{s * 0.064f, 0.100f, -0.245f}, 0.023f}, {{s * 0.062f, 0.018f, -0.215f}, 0.031f, 0.62f}, {{s * 0.062f, 0.010f, -0.185f}, 0.012f, 0.6f}}, 0.32f, true, -s);
        }
        collar(b, f, {0, 0.425f, 0.243f}, {0, 1.0f, 0.45f}, 0.064f);
        dogHead(b, f, {0, 0.530f, 0.290f}, 0.06f);
    } else if (pose == 1) {
        loft(b, {{{0, 0.075f, -0.235f}, 0.04f}, {{0, 0.100f, -0.195f}, 0.108f, 0.92f}, {{0, 0.150f, -0.115f}, 0.118f, 1.0f}, {{0, 0.250f, -0.030f}, 0.106f, 1.02f}, {{0, 0.350f, 0.030f}, 0.094f, 1.0f}, {{0, 0.430f, 0.055f}, 0.068f}, {{0, 0.490f, 0.070f}, 0.056f}, {{0, 0.520f, 0.076f}, 0.04f}}, 30, 18, body(0.0f, 0.60f));
        for (const float s : {-1.0f, 1.0f}) {
            limb(b, f, {{{s * 0.056f, 0.310f, 0.060f}, 0.046f}, {{s * 0.060f, 0.170f, 0.095f}, 0.029f}, {{s * 0.058f, 0.048f, 0.100f}, 0.024f}, {{s * 0.058f, 0.018f, 0.118f}, 0.032f, 0.62f}, {{s * 0.058f, 0.010f, 0.145f}, 0.012f, 0.6f}}, 0.34f, false);
            loft(b, {{{s * 0.080f, 0.115f, -0.185f}, 0.03f}, {{s * 0.092f, 0.125f, -0.120f}, 0.058f, 1.5f}, {{s * 0.096f, 0.085f, -0.015f}, 0.044f, 1.4f}, {{s * 0.090f, 0.028f, 0.045f}, 0.032f, 0.8f}, {{s * 0.088f, 0.016f, 0.085f}, 0.012f, 0.7f}}, 16, 11, [&](vec3 p, float u) { return furAt(f, Part::Leg, p, u > 0.72f ? 0.1f : 0.9f); });
        }
        collar(b, f, {0, 0.470f, 0.066f}, {0, 1.0f, 0.22f}, 0.064f);
        dogHead(b, f, {0, 0.578f, 0.105f}, 0.05f);
    } else if (pose == 2) { // flat out, the chin on its paws
        loft(b, {{{0, 0.090f, -0.290f}, 0.03f}, {{0, 0.092f, -0.250f}, 0.095f, 0.86f}, {{0, 0.095f, -0.140f}, 0.105f, 0.88f}, {{0, 0.095f, 0.010f}, 0.104f, 0.90f}, {{0, 0.105f, 0.120f}, 0.090f, 0.98f}, {{0, 0.125f, 0.200f}, 0.062f}, {{0, 0.130f, 0.240f}, 0.045f}}, 28, 18, body(0.0f, 0.20f));
        for (const float s : {-1.0f, 1.0f}) {
            limb(b, f, {{{s * 0.080f, 0.070f, 0.090f}, 0.042f}, {{s * 0.092f, 0.034f, 0.170f}, 0.028f}, {{s * 0.070f, 0.026f, 0.290f}, 0.024f}, {{s * 0.062f, 0.020f, 0.340f}, 0.030f, 0.65f}, {{s * 0.060f, 0.014f, 0.368f}, 0.012f, 0.6f}}, 0.40f, false);
            loft(b, {{{s * 0.085f, 0.080f, -0.235f}, 0.03f}, {{s * 0.108f, 0.080f, -0.180f}, 0.055f, 1.3f}, {{s * 0.128f, 0.045f, -0.085f}, 0.040f, 1.0f}, {{s * 0.132f, 0.020f, -0.020f}, 0.030f, 0.7f}, {{s * 0.130f, 0.012f, 0.015f}, 0.012f, 0.6f}}, 16, 10, [&](vec3 p, float u) { return furAt(f, Part::Leg, p, u > 0.7f ? 0.1f : 0.9f); });
        }
        collar(b, f, {0, 0.128f, 0.195f}, {0, 0.25f, 1.0f}, 0.066f);
        dogHead(b, f, {0, 0.128f, 0.285f}, 0.10f);
        loft(b, {{{0, 0.085f, -0.270f}, 0.020f}, {{0.04f, 0.040f, -0.350f}, 0.022f}, {{0.12f, 0.024f, -0.410f}, 0.022f}, {{0.20f, 0.020f, -0.415f}, 0.006f}}, 16, 9, [&](vec3 p, float) { return furAt(f, Part::Tail, p, 0.8f); });
    } else
        loft(b, {{{0, 0, 0.015f}, 0.016f}, {{0, 0.010f, -0.030f}, 0.024f}, {{0, 0.070f, -0.100f}, f.coat == Coat::Golden ? 0.034f : 0.022f}, {{0, 0.150f, -0.125f}, f.coat == Coat::Golden ? 0.036f : 0.018f}, {{0, 0.215f, -0.105f}, 0.006f}}, 18, 9, [&](vec3 p, float u) { return f.coat == Coat::Golden ? f.base * (1.0f + 0.2f * u) : f.coat == Coat::Spotted && u < 0.6f ? f.dark : furAt(f, Part::Tail, p, 0.8f); });
}
} // namespace

void meshPet(MeshBuilder& b, int which, int pose) {
    const Fur& f = kFurs[static_cast<size_t>(which)];
    which < 3 ? cat(b, f, pose) : dog(b, f, pose);
}

} // namespace ocean
