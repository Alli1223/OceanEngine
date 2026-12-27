#include "engine/characters/parts/Shapes.hpp"

#include <format>

// Heads and what is in them: eyes, brows, noses, mouths, and what is worn on a face.
namespace ocean {

using namespace parts;

namespace {

constexpr size_t kNoses = 6;

Sculpt makeHead(size_t nose) {
    Sculpt s(P::Skin, W::Skin);
    const Bind head = to(J::Head), neck = to(J::Neck);
    const Bind jaw = [](vec3 p) { return Weights::mix(Weights::to(J::Head), Weights::to(J::Mouth), 0.75f * glm::smoothstep(1.375f, 1.330f, p.y) * glm::smoothstep(0.02f, 0.09f, p.z)); };
    s.ball(body::kHeadCentre + vec3(0, 0.022f, -0.006f), {0.158f, 0.166f, 0.166f}, head, 0.0f);          // skull
    s.ball({0, 1.386f, 0.040f}, {0.112f, 0.094f, 0.116f}, jaw, 0.070f);                                   // jaw
    s.ball({0, 1.316f, 0.114f}, {0.040f, 0.030f, 0.034f}, jaw, 0.045f);                                   // chin
    for (const float x : {-1.0f, 1.0f}) s.ball({0.075f * x, 1.392f, 0.105f}, {0.047f, 0.042f, 0.040f}, head, 0.050f); // cheeks
    s.ball({0, 1.505f, 0.128f}, {0.105f, 0.026f, 0.032f}, head, 0.045f);                                  // brow
    for (const float x : {-1.0f, 1.0f}) s.cutBall({body::kEye.x * x, body::kEye.y, body::kEye.z + 0.028f}, {0.043f, 0.034f, 0.020f}, 0.030f); // sockets
    const vec3 n{0, 1.420f, 0.176f};
    switch (nose) {
    case 0: s.ball(n, vec3(0.0235f, 0.021f, 0.023f), head, 0.026f); break;
    case 1:
        s.cone({0, 1.468f, 0.158f}, {0, 1.420f, 0.190f}, 0.012f, 0.0165f, head, 0.020f);
        for (const float x : {-1.0f, 1.0f}) s.ball({0.013f * x, 1.411f, 0.178f}, vec3(0.012f, 0.010f, 0.013f), head, 0.012f);
        break;
    case 2:
        s.cone({0, 1.462f, 0.158f}, {0, 1.418f, 0.184f}, 0.014f, 0.021f, head, 0.022f);
        for (const float x : {-1.0f, 1.0f}) s.ball({0.023f * x, 1.411f, 0.175f}, vec3(0.017f, 0.014f, 0.016f), head, 0.012f);
        break;
    case 3:
        s.cone({0, 1.476f, 0.158f}, {0, 1.446f, 0.196f}, 0.012f, 0.015f, head, 0.018f);
        s.cone({0, 1.446f, 0.196f}, {0, 1.408f, 0.193f}, 0.015f, 0.015f, head, 0.012f);
        for (const float x : {-1.0f, 1.0f}) s.ball({0.014f * x, 1.411f, 0.178f}, vec3(0.012f, 0.011f, 0.014f), head, 0.012f);
        break;
    case 4:
        s.cone({0, 1.470f, 0.156f}, {0, 1.414f, 0.216f}, 0.012f, 0.018f, head, 0.020f);
        for (const float x : {-1.0f, 1.0f}) s.ball({0.013f * x, 1.409f, 0.184f}, vec3(0.012f, 0.011f, 0.015f), head, 0.012f);
        break;
    default:
        s.cone({0, 1.455f, 0.160f}, {0, 1.427f, 0.188f}, 0.010f, 0.0165f, head, 0.022f);
        for (const float x : {-1.0f, 1.0f}) s.ball({0.013f * x, 1.418f, 0.178f}, vec3(0.012f, 0.010f, 0.012f), head, 0.012f);
    }
    for (const float x : {-1.0f, 1.0f}) { // ears
        const glm::mat3 turned = glm::mat3(glm::normalize(vec3(0.92f, 0.0f, -0.38f * x)), vec3(0, 1, 0), glm::normalize(vec3(0.38f * x, 0.0f, 0.92f)));
        s.ball({0.163f * x, 1.432f, -0.004f}, {0.013f, 0.036f, 0.025f}, head, 0.012f, turned);
        s.cutBall({0.179f * x, 1.434f, 0.004f}, {0.010f, 0.021f, 0.013f}, 0.010f);
    }
    s.cone({0, 1.150f, -0.010f}, {0, 1.330f, -0.006f}, 0.056f, 0.052f, neck, 0.035f);
    s.loft({{1.085f, 0.105f, 0.070f, 0.004f}, {1.125f, 0.112f, 0.070f, 0.0f}, {1.160f, 0.085f, 0.058f, -0.005f}, {1.190f, 0.055f, 0.050f, -0.008f}}, to(J::Chest), 0.05f); // in the opening of a collar
    s.blush = [](vec3 p) { // cheeks, nose and ears have more colour
        auto spot = [&](vec3 c, float r) { return std::exp(-glm::dot(p - c, p - c) / (r * r)); };
        return std::min(1.0f, 0.75f * spot({0.088f, 1.398f, 0.128f}, 0.038f) + 0.75f * spot({-0.088f, 1.398f, 0.128f}, 0.038f) + 0.55f * spot({0, 1.418f, 0.196f}, 0.024f) + 0.4f * glm::smoothstep(0.155f, 0.178f, std::abs(p.x)));
    };
    return s;
}

Bind lid(BodySide s) { return to(sided(J::LidL, s)); }

// Eyelids: caps of a sphere a little larger than the eye. The upper one turns with its joint.
void lids(PartBuilder& b, float open, float lower, float lash, float slant) {
    for (const BodySide side : kBothSides) {
        const vec3 c = bindOf(sided(J::EyeL, side));
        const float x = sign(side);
        const vec3 r = vec3(body::kEyeRadius) + vec3(0.0028f, 0.0028f, 0.0030f);
        auto edge = [&](float u, float height) { // direction of a point on the rim: u from the nose to the temple
            const float a = glm::mix(-1.42f, 1.42f, u) * x;
            const float h = glm::radians(height) * std::cos(0.72f * a) + 0.16f * slant * a * x;
            return vec3(std::sin(a) * std::cos(h), std::sin(h), std::cos(a) * std::cos(h));
        };
        b.sheet(18, 8, [&](float u, float v) {
            const vec3 e = edge(u, open), over = glm::normalize(vec3(0.0f, 1.0f, -0.35f));
            return c + r * glm::normalize(glm::mix(e, over, std::pow(v, 0.9f)));
        }, lid(side), {P::Skin, W::Skin, 0.93f});
        b.sheet(18, 5, [&](float u, float v) { return c + r * glm::normalize(glm::mix(edge(u, lower), vec3(0, -1, -0.2f), v)); }, to(J::Head), {P::Skin, W::Skin, 0.95f});
        if (b.lod() == 2) continue;
        std::vector<vec3> line;
        std::vector<float> width;
        for (int i = 0; i <= 12; ++i) {
            const float u = static_cast<float>(i) / 12.0f;
            line.push_back(c + (r + 0.0006f) * edge(glm::mix(0.06f, 0.97f, u), open));
            width.push_back(glm::mix(0.0010f, 0.0026f, glm::smoothstep(0.0f, 0.8f, u)) * lash * glm::smoothstep(1.08f, 0.85f, u));
        }
        b.tube(line, width, lid(side), {P::Ink, W::Plain}, 6);
        if (lash > 1.4f)
            for (int i = 0; i < 4; ++i) {
                const float u = 0.62f + 0.11f * static_cast<float>(i);
                const vec3 e = edge(u, open), from = c + r * e, out = glm::normalize(e + vec3(0.55f * x, 0.55f, 0.1f));
                b.tube({from, from + 0.007f * out, from + 0.0135f * glm::normalize(out + vec3(0, 0.45f, 0))}, {0.0017f, 0.0012f, 0.0004f}, lid(side), {P::Ink, W::Plain}, 5);
            }
    }
}

void brows(PartBuilder& b, float thick, float arch, float slant, float length) {
    for (const BodySide side : kBothSides) {
        const float x = sign(side);
        std::vector<vec3> line;
        std::vector<float> width;
        for (int i = 0; i <= 8; ++i) {
            const float u = static_cast<float>(i) / 8.0f, at = glm::mix(0.026f, 0.026f + length, u);
            line.push_back(onFace(at * x, 1.505f + arch * std::sin(kPi * std::pow(u, 1.35f)) + slant * (u - 0.35f), 0.0035f));
            width.push_back(thick * (0.55f + 0.45f * std::sin(kPi * std::min(u * 0.75f + 0.22f, 1.0f))));
        }
        b.tube(line, width, to(sided(J::BrowL, side)), {P::Hair, W::Hair, 0.85f}, 8, 0.75f);
    }
}

void mouth(PartBuilder& b, float curve, float lift, float width, float lips) {
    const auto corner = [&](float u) { return 1.364f + curve * (2.0f * u - 1.0f) * (2.0f * u - 1.0f) + lift * (2.0f * u - 1.0f); };
    auto point = [&](float u, float down, float out) { return onFace(width * (2.0f * u - 1.0f), corner(u) - down, out); };
    // Behind the lips: dark, and teeth. The lower half goes down with the jaw
    const auto hangs = [=](vec3 p) {
        const float u = p.x / width;
        return std::max(1.0f - u * u, 0.0f);
    };
    b.sheet(14, 4, [&](float u, float v) { return point(u, 0.0045f * v * std::sqrt(std::max(4.0f * u * (1.0f - u), 0.0f)), 0.0012f); },
            [&](vec3 p) {
                const float u = 0.5f + 0.5f * p.x / width, v = (corner(u) - p.y) / 0.0045f;
                return Weights::mix(Weights::to(J::Head), Weights::to(J::Mouth), glm::clamp(v, 0.0f, 1.0f) * hangs(p));
            }, {P::Mouth, W::Plain, 0.75f});
    b.sheet(10, 1, [&](float u, float v) {
        const float w = glm::mix(0.17f, 0.83f, u);
        return point(w, 0.0004f + 0.0002f * v, 0.0008f); // seen when the mouth opens
    }, [&](vec3 p) {
        const float u = 0.5f + 0.5f * p.x / width, v = (corner(u) - p.y - 0.0004f) / 0.0002f;
        return Weights::mix(Weights::to(J::Head), Weights::to(J::Mouth), 0.24f * glm::clamp(v, 0.0f, 1.0f) * hangs(p));
    }, {P::White, W::Plain, 1.25f});
    for (const bool under : {false, true}) {
        std::vector<vec3> line;
        std::vector<float> thick;
        for (int i = 0; i <= 14; ++i) {
            const float u = static_cast<float>(i) / 14.0f, full = std::sqrt(std::max(4.0f * u * (1.0f - u), 0.0f));
            line.push_back(point(u, under ? 0.0050f * full : 0.0f, 0.0012f));
            thick.push_back((0.0016f + (under ? 0.0042f : 0.0030f) * lips * full) * (lips > 0.0f ? 1.0f : 0.9f));
        }
        b.tube(line, thick, [&](vec3 p) { return under ? Weights::mix(Weights::to(J::Head), Weights::to(J::Mouth), hangs(p)) : Weights::to(J::Head); }, {lips > 0.0f ? P::Mouth : P::Skin, W::Plain, lips > 0.0f ? 1.5f : 0.42f}, 7, 0.8f);
    }
}

void lens(PartBuilder& b, float x, float radius, Look rim) {
    const vec3 c{x, 1.450f, 0.190f - 0.010f * std::abs(x) / 0.062f};
    std::vector<vec3> ring;
    for (int i = 0; i < 22; ++i) {
        const float a = kTau * static_cast<float>(i) / 22.0f;
        ring.push_back(c + vec3(radius * std::cos(a), radius * std::sin(a), -0.5f * std::max(std::abs(c.x + radius * std::cos(a)) - 0.075f, 0.0f)));
    }
    b.tube(ring, {0.0030f}, to(J::Head), rim, 6, 1.0f, {0, 0, 1}, true);
}

} // namespace

namespace parts {
const Sculpt& bareHead(size_t nose) {
    static const std::array<Sculpt, kNoses> heads{makeHead(0), makeHead(1), makeHead(2), makeHead(3), makeHead(4), makeHead(5)};
    return heads[std::min(nose, kNoses - 1)];
}
vec3 onFace(float x, float y, float out) {
    static const Sculpt plain = [] { // without sockets and nose
        Sculpt s(P::Skin, W::Skin);
        const Bind head = to(J::Head);
        s.ball(body::kHeadCentre + vec3(0, 0.022f, -0.006f), {0.158f, 0.166f, 0.166f}, head, 0.0f);
        s.ball({0, 1.386f, 0.040f}, {0.112f, 0.094f, 0.116f}, head, 0.070f);
        s.ball({0, 1.316f, 0.114f}, {0.040f, 0.030f, 0.034f}, head, 0.045f);
        for (const float side : {-1.0f, 1.0f}) s.ball({0.075f * side, 1.392f, 0.105f}, {0.047f, 0.042f, 0.040f}, head, 0.050f);
        s.ball({0, 1.505f, 0.128f}, {0.105f, 0.026f, 0.032f}, head, 0.045f);
        return s;
    }();
    float inside = 0.0f, outside = 0.30f;
    for (int i = 0; i < 24; ++i) {
        const float z = 0.5f * (inside + outside);
        (plain.distance({x, y, z}) < out ? inside : outside) = z;
    }
    return {x, y, inside};
}
} // namespace parts

void addFaces(PartList& list) {
    for (size_t n = 0; n < kNoses; ++n) list.push_back({std::format("head/{}", n), [n](PartBuilder& b) { b.sculpt(bareHead(n), 0.0092f); }});
    list.push_back({"eyes", [](PartBuilder& b) {
        for (const BodySide s : kBothSides) b.ball(bindOf(sided(J::EyeL, s)), vec3(body::kEyeRadius), to(sided(J::EyeL, s)), {P::White, W::Eye}, 14);
    }});
    //                                          upper edge, lower edge, lashes, slant
    list.push_back({"lids/0", [](PartBuilder& b) { lids(b, 36.0f, -40.0f, 1.0f, 0.0f); }});
    list.push_back({"lids/1", [](PartBuilder& b) { lids(b, 26.0f, -30.0f, 1.1f, 0.9f); }});
    list.push_back({"lids/2", [](PartBuilder& b) { lids(b, 13.0f, -34.0f, 1.0f, -0.6f); }});
    list.push_back({"lids/3", [](PartBuilder& b) { lids(b, 50.0f, -50.0f, 0.9f, 0.0f); }});
    list.push_back({"lids/4", [](PartBuilder& b) { lids(b, 34.0f, -38.0f, 1.6f, 0.7f); }});
    //                                             thickness, arch, slant, length
    list.push_back({"brows/0", [](PartBuilder& b) { brows(b, 0.0062f, 0.007f, -0.004f, 0.070f); }});
    list.push_back({"brows/1", [](PartBuilder& b) { brows(b, 0.0092f, 0.006f, -0.004f, 0.074f); }});
    list.push_back({"brows/2", [](PartBuilder& b) { brows(b, 0.0040f, 0.009f, -0.003f, 0.068f); }});
    list.push_back({"brows/3", [](PartBuilder& b) { brows(b, 0.0055f, 0.016f, -0.006f, 0.072f); }});
    list.push_back({"brows/4", [](PartBuilder& b) { brows(b, 0.0125f, 0.004f, -0.008f, 0.080f); }});
    list.push_back({"brows/5", [](PartBuilder& b) { brows(b, 0.0080f, 0.004f, 0.018f, 0.072f); }});
    //                                             curve, one-sided, half width, lips
    list.push_back({"mouth/0", [](PartBuilder& b) { mouth(b, 0.0125f, 0.0f, 0.044f, 0.0f); }});
    list.push_back({"mouth/1", [](PartBuilder& b) { mouth(b, 0.0015f, 0.0f, 0.037f, 0.0f); }});
    list.push_back({"mouth/2", [](PartBuilder& b) { mouth(b, 0.0060f, 0.0065f, 0.040f, 0.0f); }});
    list.push_back({"mouth/3", [](PartBuilder& b) { mouth(b, -0.0075f, 0.0f, 0.038f, 0.0f); }});
    list.push_back({"mouth/4", [](PartBuilder& b) { mouth(b, 0.0075f, 0.0f, 0.036f, 1.0f); }});

    list.push_back({"eyewear/1", [](PartBuilder& b) {
        const Look wire{P::Metal, W::Metal, 0.8f};
        for (const float x : {-1.0f, 1.0f}) {
            lens(b, 0.062f * x, 0.041f, wire);
            b.tube({{0.103f * x, 1.456f, 0.165f}, {0.150f * x, 1.460f, 0.100f}, {0.169f * x, 1.458f, 0.020f}, {0.172f * x, 1.445f, -0.012f}}, {0.0024f}, to(J::Head), wire, 5);
        }
        b.tube({{-0.022f, 1.458f, 0.190f}, {0.0f, 1.466f, 0.195f}, {0.022f, 1.458f, 0.190f}}, {0.0026f}, to(J::Head), wire, 5);
    }});
    list.push_back({"eyewear/2", [](PartBuilder& b) {
        lens(b, 0.062f, 0.040f, {P::Metal, W::Metal});
        b.tube({{0.095f, 1.425f, 0.172f}, {0.115f, 1.36f, 0.150f}, {0.110f, 1.26f, 0.110f}, {0.085f, 1.17f, 0.100f}}, {0.0016f}, [](vec3 p) { return trunk(p); }, {P::Metal, W::Metal}, 4);
    }});
    list.push_back({"eyewear/3", [](PartBuilder& b) {
        const Look black{P::Ink, W::Leather, 1.4f};
        b.sheet(10, 10, [](float u, float v) {
            const vec2 q = 2.0f * vec2(u, v) - 1.0f, disc = q * glm::sqrt(1.0f - 0.5f * vec2(q.y * q.y, q.x * q.x));
            const float r = glm::length(disc);
            const vec3 p{-0.062f + 0.043f * disc.x, 1.450f + 0.040f * disc.y - 0.004f * std::abs(disc.x), 0.0f};
            return vec3(p.x, p.y, glm::mix(0.184f, onFace(p.x, p.y, 0.003f).z, r * r));
        }, to(J::Head), black);
        std::vector<vec3> band;
        for (int i = 0; i < 28; ++i) { // slanting round the head
            const float a = kTau * static_cast<float>(i) / 28.0f;
            band.push_back(body::kHeadCentre + vec3(0, 0.022f, -0.006f) + vec3(0.1605f * std::sin(a), 0.035f + 0.042f * std::sin(a + 0.35f), 0.1685f * std::cos(a)) * vec3(0.985f, 1.0f, 0.985f));
        }
        b.tube(band, {0.0060f}, to(J::Head), black, 6, 0.4f, {0, 1, 0}, true);
    }});
    auto rings = [](PartBuilder& b, bool both) {
        for (const float x : {-1.0f, 1.0f}) {
            if (!both && x < 0.0f) continue;
            std::vector<vec3> ring;
            for (int i = 0; i < 14; ++i) {
                const float a = kTau * static_cast<float>(i) / 14.0f;
                ring.push_back(vec3(0.172f * x, 1.382f, 0.0f) + 0.0155f * vec3(0.25f * x * std::cos(a), std::sin(a), std::cos(a)));
            }
            b.tube(ring, {0.0032f}, to(J::Head), {P::Metal, W::Metal, 1.2f}, 6, 1.0f, {1, 0, 0}, true);
        }
    };
    list.push_back({"earring/1", [=](PartBuilder& b) { rings(b, false); }});
    list.push_back({"earring/2", [=](PartBuilder& b) { rings(b, true); }});
}

} // namespace ocean
